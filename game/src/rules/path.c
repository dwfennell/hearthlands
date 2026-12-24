#include "path.h"

#include <string.h>
#include "map.h"
#include "players.h"
#include "units.h"

#define BUCKETS 8                   // more than the highest cost of one step
#define QUEUE (MAP_SIZE * MAP_SIZE)

bool path_open(const Game *g, int player, int x, int y)
{
    if (!map_buildable(g, x, y)) return false;
    const Tile *t = &g->tiles[y][x];
    if (!t->density) return true;
    int owner = g->cities[t->city].owner;
    return owner == player || at_war(g, player, owner);
}

bool path_fast(const Game *g, int player, int x, int y)
{
    const Tile *t = &g->tiles[y][x];
    return t->density ? g->cities[t->city].owner == player : t->road;
}

// What it costs to enter each tile in half moves, or 0 where these units cannot go. There is a
// closed border all around, so the search never has to ask where the map ends.
#define WIDE (MAP_SIZE + 2)
#define AT(x, y) (((y) + 1) * WIDE + (x) + 1)
#define FAST 8                      // added to that on roads and streets
static uint8_t enter[WIDE * WIDE];

static void look_up(const Game *g, int player, bool sea)
{
    bool open[MAX_CITIES];
    for (int i = 0; i < g->city_count; i++) open[i] = g->cities[i].owner == player || at_war(g, player, g->cities[i].owner);
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) {
            const Tile *t = &g->tiles[y][x];
            int cost = sea ? t->sea : t->density && !open[t->city] ? 0 : unit_move_cost(g, (Point){x, y});
            enter[AT(x, y)] = cost * PATH_MOVE + (cost && !sea && path_fast(g, player, x, y) ? FAST : 0);
        }
}

// A goal may be somewhere closed, such as a town at peace.
static int goal_cost(const Game *g, bool sea, int n)
{
    int cost = sea ? 1 : unit_move_cost(g, (Point){n % WIDE - 1, n / WIDE - 1});
    return (cost ? cost : 1) * PATH_MOVE;
}

// Dial's algorithm: steps cost 1 to 4 halves, so a ring of short lists replaces a heap.
// Stops once it knows the way from `until`, if that is not NULL.
static void fill(const Game *g, int player, bool sea, const Point *goals, int goal_count, int limit, const Point *until, PathField out)
{
    static const int8_t AROUND[8] = {-WIDE - 1, -WIDE, -WIDE + 1, -1, 1, WIDE - 1, WIDE, WIDE + 1};
    static uint8_t moves[WIDE * WIDE];
    static bool done[WIDE * WIDE];
    uint16_t head[BUCKETS];
    memset(moves, PATH_FAR, sizeof moves);
    memset(done, 0, sizeof done);
    memset(head, 0xFF, sizeof head);
    look_up(g, player, sea);
    // A tile can be listed twice if it got cheaper, so links live with entries.
    static uint16_t entry_tile[QUEUE * 3];
    static uint16_t entry_next[QUEUE * 3];
    limit = limit * PATH_MOVE < PATH_FAR ? limit * PATH_MOVE : PATH_FAR - 1;
    int entries = 0, last = until ? AT(until->x, until->y) : -1;
    for (int i = 0; i < goal_count; i++) {
        int n = AT(goals[i].x, goals[i].y);
        if (moves[n] == 0) continue;
        moves[n] = 0;
        entry_tile[entries] = n;
        entry_next[entries] = head[0];
        head[0] = entries++;
    }
    int empty = 0;
    for (int d = 0; empty < BUCKETS && d < limit; d++) {
        int b = d % BUCKETS;
        if (head[b] == 0xFFFF) { empty++; continue; }
        empty = 0;
        while (head[b] != 0xFFFF) {
            int e = head[b], n = entry_tile[e];
            head[b] = entry_next[e];
            if (done[n] || moves[n] != d) continue;
            if (n == last) goto known;                  // everything nearer the goal is settled
            done[n] = true;
            // Walking toward the goal means entering this tile, so its cost counts.
            int full = d + (enter[n] ? enter[n] % FAST : goal_cost(g, sea, n)), fast = enter[n] & FAST;
            for (int i = 0; i < 8; i++) {
                int next = n + AROUND[i];
                int there = fast & enter[next] ? d + 1 : full, to = there % BUCKETS;
                if (!enter[next] || moves[next] <= there) continue;
                if (entries == QUEUE * 3) goto known;
                moves[next] = there;
                entry_tile[entries] = next;
                entry_next[entries] = head[to];
                head[to] = entries++;
            }
        }
    }
known:
    for (int y = 0; y < MAP_SIZE; y++) memcpy(out[y], &moves[AT(0, y)], MAP_SIZE);
}

void path_field(const Game *g, int player, const Point *goals, int goal_count, int limit, PathField out)
{
    fill(g, player, false, goals, goal_count, limit, NULL, out);
}

void path_sea(const Game *g, const Point *goals, int goal_count, int limit, PathField out)
{
    fill(g, 0, true, goals, goal_count, limit, NULL, out);
}

void path_for(const Game *g, int unit, const Point *goals, int goal_count, int limit, PathField out)
{
    const Unit *u = &g->units[unit];
    fill(g, u->owner, unit_is_boat(u->type), goals, goal_count, limit, &u->at, out);
}

bool path_next(const Game *g, int unit, PathField field, Point *step)
{
    const Unit *u = &g->units[unit];
    int best = field[u->at.y][u->at.x];
    bool found = false;
    for (int v = -1; v <= 1; v++)
        for (int w = -1; w <= 1; w++) {
            Point to = {u->at.x + w, u->at.y + v};
            if ((!w && !v) || !map_inside(to.x, to.y) || field[to.y][to.x] >= best || !unit_can_step(g, unit, to)) continue;
            best = field[to.y][to.x];
            *step = to;
            found = true;
        }
    return found;
}
