#include "path.h"

#include <string.h>
#include "map.h"
#include "players.h"
#include "units.h"

#define BUCKETS 8                   // more than the highest cost of one step
#define QUEUE (MAP_MAX * MAP_MAX)

bool path_open(const Game *g, int player, int x, int y)
{
    if (!map_buildable(g, x, y)) return false;
    const Tile *t = &g->tiles[y][x];
    if (!t->density) { int holder = land_holder(g, x, y); return holder == player || !border_closed(g, holder, player); }
    int owner = g->cities[t->city].owner;
    return owner == player || at_war(g, player, owner);
}

bool path_rivers(const Game *g, int player) { return player < MAX_PLAYERS && tech_known(g, player, RIVER_TECH); }

bool path_fast(const Game *g, int player, int x, int y)
{
    const Tile *t = &g->tiles[y][x];
    return t->density ? g->cities[t->city].owner == player : t->road || (t->river && path_rivers(g, player));
}

// It runs for whoever holds the city it was laid for, so tracks change hands with their city.
bool path_rail(const Game *g, int player, int x, int y)
{
    const Tile *t = &g->tiles[y][x];
    if (!t->rail) return false;
    int city = t->density ? t->city : t->claimed - 1;
    return city >= 0 && city < g->city_count && g->cities[city].owner == player;
}

// What it costs to enter each tile in half moves, or 0 where these units cannot go. There is a
// closed border all around (a railroad counts as a road here, so ways along one are never longer than they say; past a smaller map everything is ocean that is not sea), so the search never has to ask where the map ends.
#define WIDE (MAP_MAX + 2)
#define AT(x, y) (((y) + 1) * WIDE + (x) + 1)
#define FAST 8                      // added to that on roads, rivers and streets
#define UNKNOWN 0xFF                // not asked yet: most searches end long before they see the whole map
static uint8_t enter[WIDE * WIDE];
static int walker;                  // who is on the way
static bool boating;                // whether rivers are as good as roads to them
static unsigned shut;                // whose land is closed to them, as bits
static uint8_t street[MAX_CITIES];  // what it costs to enter each city's houses

static void forget_costs(const Game *g, int player, bool trade)
{
    shut = 0;
    walker = player;
    boating = path_rivers(g, player);
    for (int o = 0; o < g->player_count && !trade; o++) shut |= (unsigned)border_closed(g, o, player) << o;
    memset(enter, UNKNOWN, sizeof enter);
    memset(enter, 0, WIDE);
    memset(&enter[WIDE * (WIDE - 1)], 0, WIDE);
    for (int y = 1; y < WIDE - 1; y++) enter[y * WIDE] = enter[y * WIDE + WIDE - 1] = 0;
    for (int i = 0; i < g->city_count; i++) {
        int owner = g->cities[i].owner;
        street[i] = owner == player ? PATH_MOVE + FAST : at_war(g, player, owner) ? PATH_MOVE : 0;
    }
}

static int look_up(const Game *g, bool sea, int n)
{
    static const uint8_t COST[] = {[T_COAST] = 1, [T_GRASS] = 1, [T_PLAINS] = 1, [T_FOREST] = 2, [T_HILLS] = 2, [T_MOUNTAIN] = 0};
    const Tile *t = &g->tiles[n / WIDE - 1][n % WIDE - 1];
    if (shut) {
        int holder = land_holder(g, n % WIDE - 1, n / WIDE - 1);
        if (holder < MAX_PLAYERS && shut >> holder & 1) return enter[n] = 0;
    }
    return enter[n] = sea ? t->sea * PATH_MOVE : t->density ? street[t->city]
                    : (t->road || (t->river && boating)) && COST[t->terrain] ? PATH_MOVE + FAST : COST[t->terrain] * PATH_MOVE;
}

// A goal may be somewhere closed, such as a town at peace.
static int goal_cost(const Game *g, bool sea, int n)
{
    int cost = sea ? 1 : unit_move_cost(g, walker, (Point){n % WIDE - 1, n / WIDE - 1});
    return (cost ? cost : 1) * PATH_MOVE;
}

// Dial's algorithm: steps cost 1 to 4 halves, so a ring of short lists replaces a heap.
static uint8_t moves[WIDE * WIDE];
// A tile can be listed twice if it got cheaper, so links live with entries.
static uint16_t entry_tile[QUEUE * 3], entry_next[QUEUE * 3];
static struct {
    const Game *g;
    bool sea;
    int limit, last, entries;                       // last: stop once the way from here is known, or -1
    unsigned d;                                     // half moves from the goals so far
    int empty;                                      // lists in a row with nothing in them
    uint16_t head[BUCKETS];
} search;

static void begin(const Game *g, int player, bool sea, bool trade, const Point *goals, int goal_count, int limit, const Point *until)
{
    search.g = g;
    search.sea = sea;
    search.limit = limit * PATH_MOVE < PATH_FAR ? limit * PATH_MOVE : PATH_FAR - 1;
    search.last = until ? AT(until->x, until->y) : -1;
    search.entries = search.empty = search.d = 0;
    memset(moves, PATH_FAR, sizeof moves);
    memset(search.head, 0xFF, sizeof search.head);
    forget_costs(g, player, trade);
    for (int i = 0; i < goal_count; i++) {
        int n = AT(goals[i].x, goals[i].y);
        if (moves[n] == 0) continue;
        moves[n] = 0;
        entry_tile[search.entries] = n;
        entry_next[search.entries] = search.head[0];
        search.head[0] = search.entries++;
    }
}

// Goes on for about this many tiles. True when done.
static bool carry_on(int tiles, int limit)
{
    static const int8_t AROUND[8] = {-WIDE - 1, -WIDE, -WIDE + 1, -1, 1, WIDE - 1, WIDE, WIDE + 1};
    uint16_t *head = search.head;
    int entries = search.entries, last = search.last;
    unsigned d = search.d;
    bool done = true;
    for (; search.empty < BUCKETS && (int)d < limit; d++) {
        unsigned b = d % BUCKETS;
        if (head[b] == 0xFFFF) { search.empty++; continue; }
        if (tiles <= 0) { done = false; break; }
        search.empty = 0;
        while (head[b] != 0xFFFF) {
            int e = head[b], n = entry_tile[e];
            head[b] = entry_next[e];
            if (moves[n] != d) continue;                // listed again since, for less
            if (n == last) return true;                 // everything nearer the goal is settled
            tiles--;
            // Walking toward the goal means entering this tile, so its cost counts.
            unsigned cost = enter[n] == UNKNOWN ? look_up(search.g, search.sea, n) : enter[n], fast = cost & FAST;
            unsigned full = d + (cost ? cost % FAST : (unsigned)goal_cost(search.g, search.sea, n));
            for (int i = 0; i < 8; i++) {
                int next = n + AROUND[i];
                unsigned open = enter[next];
                if (!open || moves[next] <= d) continue;
                if (open == UNKNOWN && !(open = look_up(search.g, search.sea, next))) continue;
                unsigned there = fast & open ? d + 1 : full;
                if (moves[next] <= there) continue;
                if (entries == QUEUE * 3) return true;
                moves[next] = there;
                entry_tile[entries] = next;
                entry_next[entries] = head[there % BUCKETS];
                head[there % BUCKETS] = entries++;
            }
        }
    }
    search.d = d;
    search.entries = entries;
    return done;
}

static void read_out(PathField out) { for (int y = 0; y < map_size; y++) memcpy(out[y], &moves[AT(0, y)], MAP_MAX); }

static void fill(const Game *g, int player, bool sea, bool trade, const Point *goals, int goal_count, int limit, const Point *until, PathField out)
{
    begin(g, player, sea, trade, goals, goal_count, limit, until);
    carry_on(QUEUE * 3, search.limit);
    read_out(out);
}

void path_begin(const Game *g, int player, bool sea, const Point *goals, int goal_count, int limit)
{
    begin(g, player, sea, false, goals, goal_count, limit, NULL);
}

#define CROWDED 6                   // half moves: less than BUCKETS, and less than FAST
void path_crowded(Point at)
{
    int n = AT(at.x, at.y);
    if (enter[n] == UNKNOWN) look_up(search.g, search.sea, n);
    if (enter[n]) enter[n] = CROWDED;
}

bool path_continue(int tiles, PathField out)
{
    if (!carry_on(tiles, search.limit)) return false;
    read_out(out);
    return true;
}

void path_reach(int moves)
{
    int limit = moves * PATH_MOVE + 1;              // the last of them settled too
    carry_on(QUEUE * 3, limit < search.limit ? limit : search.limit);
}

int path_away(Point at) { return moves[AT(at.x, at.y)]; }

void path_field(const Game *g, int player, const Point *goals, int goal_count, int limit, PathField out)
{
    fill(g, player, false, false, goals, goal_count, limit, NULL, out);
}

void path_trade(const Game *g, int player, const Point *goals, int goal_count, int limit, PathField out)
{
    fill(g, player, false, true, goals, goal_count, limit, NULL, out);
}

void path_sea(const Game *g, int player, const Point *goals, int goal_count, int limit, PathField out)
{
    fill(g, player, true, false, goals, goal_count, limit, NULL, out);
}

void path_for(const Game *g, int unit, const Point *goals, int goal_count, int limit, PathField out)
{
    const Unit *u = &g->units[unit];
    fill(g, u->owner, unit_is_boat(u->type), u->type == U_CARAVAN, goals, goal_count, limit, &u->at, out);
}

bool path_next(const Game *g, int unit, PathField field, Point *step)
{
    const Unit *u = &g->units[unit];
    int best = field[u->at.y][u->at.x];
    bool found = false, rail = false;
    for (int v = -1; v <= 1; v++)
        for (int w = -1; w <= 1; w++) {
            Point to = {u->at.x + w, u->at.y + v};
            if ((!w && !v) || !map_inside(to.x, to.y) || field[to.y][to.x] > best || (field[to.y][to.x] == best && (!found || rail || !path_rail(g, u->owner, to.x, to.y))) || !unit_can_step(g, unit, to)) continue;
            best = field[to.y][to.x];
            rail = path_rail(g, u->owner, to.x, to.y);        // of two ways as long, the one with tracks
            *step = to;
            found = true;
        }
    return found;
}

// Gives every tile of this kind that hangs together with those listed from `first` on their number.
static uint8_t piece[WIDE * WIDE];                  // its number, or a PIECE_ without one yet, or 0: nobody walks there
static uint16_t numbered[MAP_MAX * MAP_MAX];
enum { PIECE_CLOSED = 254, PIECE_OPEN = 255 };
static int spread(int kind, int first, int count)
{
    static const int8_t AROUND[8] = {-WIDE - 1, -WIDE, -WIDE + 1, -1, 1, WIDE - 1, WIDE, WIDE + 1};
    for (int i = first; i < count; i++)
        for (int d = 0; d < 8; d++) {
            int next = numbered[i] + AROUND[d];
            if (piece[next] != kind) continue;
            piece[next] = piece[numbered[i]];
            numbered[count++] = next;
        }
    return count;
}

void path_regions(const Game *g, int player, uint8_t out[MAP_MAX][MAP_MAX])
{
    int count = 0, pieces = 0;
    forget_costs(g, player, false);
    memset(piece, 0, sizeof piece);
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++)
            if (map_buildable(g, x, y)) piece[AT(x, y)] = look_up(g, false, AT(x, y)) ? PIECE_OPEN : PIECE_CLOSED;
    for (int kind = PIECE_OPEN; kind >= PIECE_CLOSED; kind--) {
        if (kind == PIECE_CLOSED) count = spread(kind, 0, count);
        for (int y = 0; y < map_size; y++)
            for (int x = 0; x < map_size; x++) {
                int n = AT(x, y);
                if (piece[n] != kind) continue;
                piece[n] = pieces < PIECE_CLOSED - 1 ? ++pieces : 0;
                if (!piece[n]) continue;
                numbered[count] = n;
                count = spread(kind, count, count + 1);
            }
    }
    for (int y = 0; y < map_size; y++) memcpy(out[y], &piece[AT(0, y)], MAP_MAX);
}
