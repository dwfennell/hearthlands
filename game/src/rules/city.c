#include "city.h"

#include <string.h>
#include "map.h"
#include "rules.h"
#include "units.h"

#define EACH_TILE(x, y) for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)

typedef struct { int8_t food, production, trade; } Yield;

static const Point SIDES[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
static const Yield TERRAIN_YIELD[] = YIELD_TABLE, CENTER_YIELD = YIELD_CENTER, RIVER_YIELD = YIELD_RIVER;

int city_store_size(int population) { return STORE_BASE + population * STORE_PERCENT / 100; }

static bool in_city(const Game *g, int city, int x, int y)
{
    return map_inside(x, y) && g->tiles[y][x].density && g->tiles[y][x].city == city;
}

static Yield tile_yield(const Tile *t)
{
    Yield y = TERRAIN_YIELD[t->terrain];
    if (t->river) {
        y.food += RIVER_YIELD.food;
        y.production += RIVER_YIELD.production;
        y.trade += RIVER_YIELD.trade;
    }
    return y;
}

// If the list is full the map is still right; only the animation is missed.
static void record(Game *g, ChangeKind kind, Point at, int city)
{
    if (g->change_count < MAX_CHANGES) g->changes[g->change_count++] = (Change){kind, at, city};
}

// --- Working the land ---

// For every open tile a citizen could work: the nearest city, older first.
static void find_owners(const Game *g, uint8_t owner[MAP_SIZE][MAP_SIZE])
{
    static uint8_t distance[MAP_SIZE][MAP_SIZE];
    memset(owner, NO_CITY, MAP_SIZE * MAP_SIZE);
    memset(distance, 0xFF, sizeof distance);
    EACH_TILE(x, y) {
        if (!g->tiles[y][x].density) continue;
        int city = g->tiles[y][x].city;
        for (int v = -FIELD_RANGE; v <= FIELD_RANGE; v++)
            for (int u = -FIELD_RANGE; u <= FIELD_RANGE; u++) {
                int tx = x + u, ty = y + v, d = u * u + v * v;
                if (!map_buildable(g, tx, ty) || g->tiles[ty][tx].density) continue;
                if (d > distance[ty][tx] || (d == distance[ty][tx] && city >= owner[ty][tx])) continue;
                distance[ty][tx] = d;
                owner[ty][tx] = city;
            }
    }
}

static int touching_cities(const Game *g, int city)
{
    static bool touching[MAX_CITIES];
    memset(touching, 0, sizeof touching);
    EACH_TILE(x, y) {
        if (!in_city(g, city, x, y)) continue;
        for (int d = 0; d < 4; d++) {
            int u = x + SIDES[d].x, v = y + SIDES[d].y;
            if (map_inside(u, v) && g->tiles[v][u].density) touching[g->tiles[v][u].city] = true;
        }
    }
    int n = 0;
    for (int i = 0; i < g->city_count; i++) n += touching[i] && i != city;
    return n;
}

static void assign_city(Game *g, int city, uint8_t owner[MAP_SIZE][MAP_SIZE])
{
    typedef struct { Point at; Yield yield; int16_t distance; } Choice;
    static Choice choices[MAP_SIZE * MAP_SIZE];
    City *c = &g->cities[city];
    int count = 0;
    EACH_TILE(x, y) {
        if (owner[y][x] != city) continue;
        int dx = x - c->center.x, dy = y - c->center.y;
        choices[count++] = (Choice){{x, y}, tile_yield(&g->tiles[y][x]), dx * dx + dy * dy};
    }

    int food = CENTER_YIELD.food - c->population, production = CENTER_YIELD.production;
    int trade = CENTER_YIELD.trade + TOUCHING_TRADE * touching_cities(g, city);
    for (int citizen = 0; citizen < c->population && count > 0; citizen++) {
        int best = 0, best_score = -1;
        for (int i = 0; i < count; i++) {
            Yield y = choices[i].yield;
            int total = y.food + y.production + y.trade;
            int score = food < SURPLUS_WANTED ? y.food * 16 + total : total * 16 + y.food;
            if (score < best_score || (score == best_score && choices[i].distance >= choices[best].distance)) continue;
            best = i;
            best_score = score;
        }
        Tile *t = &g->tiles[choices[best].at.y][choices[best].at.x];
        t->worked = 1;
        t->city = city;
        food += choices[best].yield.food;
        production += choices[best].yield.production;
        trade += choices[best].yield.trade;
        choices[best] = choices[--count];
    }
    c->food = food;
    c->production = production;
    c->trade = trade;
}

void city_assign_workers(Game *g)
{
    static uint8_t owner[MAP_SIZE][MAP_SIZE];
    EACH_TILE(x, y) {
        Tile *t = &g->tiles[y][x];
        if (t->density) continue;
        t->worked = 0;
        t->city = NO_CITY;
    }
    find_owners(g, owner);
    for (int i = 0; i < g->city_count; i++) assign_city(g, i, owner);
}

// --- Growing and shrinking ---

static void build_up(Game *g, int city, Point at)
{
    Tile *t = &g->tiles[at.y][at.x];
    if (!t->density) {
        t->claimed = ++g->claims;
        t->city = city;
        t->worked = t->ruins = 0;
        g->cities[city].tiles++;
        unit_reveal(g, at, SIGHT);
    }
    t->density++;
    g->cities[city].population++;
    g->cities[city].growths++;
    record(g, CHANGE_BUILD, at, city);
}

static bool pick_claim(Game *g, int city, Point *out)
{
    static const int8_t TERRAIN_SCORE[] = SCORE_TABLE;
    int best = -100;
    EACH_TILE(x, y) {
        const Tile *t = &g->tiles[y][x];
        if (t->density || !map_buildable(g, x, y) || unit_at(g, (Point){x, y}) >= 0) continue;
        int neighbors = 0;
        bool road = false;
        for (int d = 0; d < 4; d++) {
            int u = x + SIDES[d].x, v = y + SIDES[d].y;
            neighbors += in_city(g, city, u, v);
            road |= map_inside(u, v) && g->tiles[v][u].road;
        }
        if (!neighbors) continue;
        int score = TERRAIN_SCORE[t->terrain] + (t->river ? SCORE_RIVER : 0) + (road ? SCORE_ROAD : 0) +
                    neighbors + rng_next(&g->rng) % SCORE_JITTER;
        if (score > best) { best = score; *out = (Point){x, y}; }
    }
    return best > -100;
}

// The oldest tile that is closed in enough to build upward. A tile turns dense
// only among houses, so a city thins out toward its edge.
static bool pick_denser(const Game *g, int city, Point *out)
{
    int oldest = -1;
    EACH_TILE(x, y) {
        const Tile *t = &g->tiles[y][x];
        if (!in_city(g, city, x, y) || t->density >= DENSITY_MAX) continue;
        int closed = 0;
        for (int d = 0; d < 4; d++) {
            int u = x + SIDES[d].x, v = y + SIDES[d].y;
            closed += !map_buildable(g, u, v) || g->tiles[v][u].density >= t->density;
        }
        if (closed < ENCLOSED_SIDES || (oldest >= 0 && t->claimed > oldest)) continue;
        oldest = t->claimed;
        *out = (Point){x, y};
    }
    return oldest >= 0;
}

static bool grow(Game *g, int city)
{
    Point at;
    bool up_first = g->cities[city].growths % 3 == 2;
    bool found = up_first ? pick_denser(g, city, &at) || pick_claim(g, city, &at)
                          : pick_claim(g, city, &at) || pick_denser(g, city, &at);
    if (found) build_up(g, city, at);
    return found;
}

static void shrink(Game *g, int city)
{
    if (g->cities[city].population <= 1) return;
    Point at = g->cities[city].center;
    EACH_TILE(x, y)
        if (in_city(g, city, x, y) && g->tiles[y][x].claimed > g->tiles[at.y][at.x].claimed) at = (Point){x, y};
    Tile *t = &g->tiles[at.y][at.x];
    g->cities[city].population--;
    record(g, CHANGE_SHRINK, at, city);
    if (--t->density) return;
    t->ruins = 1;
    t->city = NO_CITY;
    t->claimed = g->turn;
    g->cities[city].tiles--;
}

void city_take_turn(Game *g, int city)
{
    City *c = &g->cities[city];
    int store = c->food_store + c->food, need = city_store_size(c->population);
    if (store < 0) {
        shrink(g, city);
        store = 0;
    } else if (store >= need) {
        store = grow(g, city) ? store - need : need;        // nowhere to grow: stay full
        int most = city_store_size(c->population);
        if (store > most) store = most;
    }
    c->food_store = store;
}

// --- Roads ---

static bool cities_near(const Game *g, int a, int b)
{
    EACH_TILE(x, y) {
        if (!in_city(g, a, x, y)) continue;
        for (int v = -ROAD_RANGE; v <= ROAD_RANGE; v++)
            for (int u = -ROAD_RANGE; u <= ROAD_RANGE; u++)
                if (in_city(g, b, x + u, y + v)) return true;
    }
    return false;
}

static int road_effort(const Tile *t)
{
    if (t->density || t->road) return 1;
    return t->terrain == T_FOREST || t->terrain == T_HILLS ? 6 : t->river ? 5 : 3;
}

// Lays the easiest road between two centers, if land joins them.
static void lay_road(Game *g, int a, int b)
{
    static uint16_t cost[MAP_SIZE][MAP_SIZE];
    static uint8_t back[MAP_SIZE][MAP_SIZE];
    Point from = g->cities[a].center, at = g->cities[b].center;
    memset(cost, 0xFF, sizeof cost);
    cost[from.y][from.x] = 0;
    for (bool changed = true; changed;) {
        changed = false;
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < MAP_SIZE * MAP_SIZE; i++) {
                int n = pass ? MAP_SIZE * MAP_SIZE - 1 - i : i, x = n % MAP_SIZE, y = n / MAP_SIZE;
                if (!map_buildable(g, x, y)) continue;
                int effort = road_effort(&g->tiles[y][x]);
                for (int d = 0; d < 4; d++) {
                    int u = x + SIDES[d].x, v = y + SIDES[d].y;
                    if (!map_inside(u, v) || cost[v][u] == 0xFFFF || cost[v][u] + effort >= cost[y][x]) continue;
                    cost[y][x] = cost[v][u] + effort;
                    back[y][x] = d;
                    changed = true;
                }
            }
    }
    if (cost[at.y][at.x] == 0xFFFF) return;
    for (;;) {
        Tile *t = &g->tiles[at.y][at.x];
        if (!t->road) record(g, CHANGE_ROAD, at, b);
        t->road = 1;
        if (at.x == from.x && at.y == from.y) return;
        Point side = SIDES[back[at.y][at.x]];
        at = (Point){at.x + side.x, at.y + side.y};
    }
}

// True if roads and city streets already join two centers.
static bool joined(const Game *g, int a, int b)
{
    static Point list[MAP_SIZE * MAP_SIZE];
    static bool seen[MAP_SIZE][MAP_SIZE];
    Point from = g->cities[a].center, to = g->cities[b].center;
    memset(seen, 0, sizeof seen);
    int n = 0;
    list[n++] = from;
    seen[from.y][from.x] = true;
    for (int i = 0; i < n && !seen[to.y][to.x]; i++)
        for (int d = 0; d < 4; d++) {
            int x = list[i].x + SIDES[d].x, y = list[i].y + SIDES[d].y;
            if (!map_inside(x, y) || seen[y][x] || !(g->tiles[y][x].road || g->tiles[y][x].density)) continue;
            seen[y][x] = true;
            list[n++] = (Point){x, y};
        }
    return seen[to.y][to.x];
}

void roads_update(Game *g)
{
    for (int b = 1; b < g->city_count; b++)
        for (int a = 0; a < b; a++)
            if (!joined(g, a, b) && cities_near(g, a, b)) lay_road(g, a, b);
}

int city_turns_to_grow(const City *c)
{
    int missing = city_store_size(c->population) - c->food_store;
    if (c->food <= 0) return -1;
    return missing <= 0 ? 0 : (missing + c->food - 1) / c->food;
}
