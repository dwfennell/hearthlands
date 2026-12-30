// Random maps. Whole numbers only, so a seed gives the same map on every machine.
#include <string.h>
#include "map.h"
#include "rules.h"

#define TILES (MAP_MAX * MAP_MAX)
#define USUAL(square) ((square) * (MAP_SIZE * MAP_SIZE) / (map_size * map_size))      // a squared distance, as if the map were the usual size
#define TOP 1023                    // highest value in a Field
#define FAR 0xFFFF
#define ATTEMPTS 100                // the tests need far fewer

typedef uint16_t Field[MAP_MAX][MAP_MAX];
typedef bool Mask[MAP_MAX][MAP_MAX];

#define EACH_TILE(x, y) for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++)

int map_size = MAP_SIZE;

void map_use(const Game *g) { map_size = map_across(g); }

static const Point SIDES[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

uint32_t rng_next(uint32_t *state)
{
    uint32_t z = *state += 0x9E3779B9;
    z = (z ^ (z >> 16)) * 0x85EBCA6B;
    z = (z ^ (z >> 13)) * 0xC2B2AE35;
    return z ^ (z >> 16);
}

static int rng_below(uint32_t *state, int n) { return rng_next(state) % n; }
static int rng_between(uint32_t *state, int lo, int hi) { return lo + rng_below(state, hi - lo + 1); }

static bool is_ocean(const Game *g, int x, int y)
{
    return !map_inside(x, y) || g->tiles[y][x].terrain == T_OCEAN;
}

// Smooth random noise from 0 to TOP: three layers, each finer and weaker.
static void make_noise(Field out, uint32_t *rng)
{
    static uint16_t grid[MAP_MAX / 4 + 2][MAP_MAX / 4 + 2];
    memset(out, 0, sizeof(Field));
    for (int step = 16, weight = 4; step >= 4; step /= 2, weight /= 2) {
        int cells = map_size / step + 2;
        for (int v = 0; v < cells; v++) for (int u = 0; u < cells; u++) grid[v][u] = rng_below(rng, TOP + 1);
        EACH_TILE(x, y) {
            int u = x / step, v = y / step;
            int fx = (x % step) * 64 / step, fy = (y % step) * 64 / step;
            fx = fx * fx * (192 - 2 * fx) / 4096;       // ease in and out
            fy = fy * fy * (192 - 2 * fy) / 4096;
            int top = grid[v][u] * (64 - fx) + grid[v][u + 1] * fx;
            int bottom = grid[v + 1][u] * (64 - fx) + grid[v + 1][u + 1] * fx;
            out[y][x] += (top * (64 - fy) + bottom * fy) / 4096 * weight / 7;
        }
    }
}

// The value that `percent` of the masked tiles are at or above.
static int cutoff(Field f, Mask mask, int percent)
{
    static uint16_t count[TOP + 1];
    int total = 0;
    memset(count, 0, sizeof count);
    EACH_TILE(x, y) if (mask[y][x]) { count[f[y][x]]++; total++; }
    int want = total * percent / 100, value = TOP + 1;
    while (value > 0 && want > 0) want -= count[--value];
    return value;
}

// Marks the connected land around a tile and lists it. Returns its size.
static int flood(const Game *g, Mask seen, Point from, Point list[TILES])
{
    if (seen[from.y][from.x] || is_ocean(g, from.x, from.y)) return 0;
    int n = 0;
    list[n++] = from;
    seen[from.y][from.x] = true;
    for (int i = 0; i < n; i++)
        for (int d = 0; d < 4; d++) {
            Point p = {list[i].x + SIDES[d].x, list[i].y + SIDES[d].y};
            if (is_ocean(g, p.x, p.y) || seen[p.y][p.x]) continue;
            seen[p.y][p.x] = true;
            list[n++] = p;
        }
    return n;
}

// Four homes around a small island, each inside its own part of the sea. False
// if one came out too small.
static bool make_islands(Game *g, Field height)
{
    enum { ISLANDS = 5 };
    static Mask mask;
    static Point list[TILES];
    uint32_t *rng = &g->rng;
    int mid = map_size / 2, turn = rng_between(rng, -3, 3);
    Point center[ISLANDS];
    static const Point CORNER[] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (int i = 0; i < 4; i++)                     // a square, leaning one way or the other
        center[i] = (Point){mid + CORNER[i].x * map_size / 4 - CORNER[i].y * turn + rng_between(rng, -1, 1),
                            mid + CORNER[i].y * map_size / 4 + CORNER[i].x * turn + rng_between(rng, -1, 1)};
    center[4] = (Point){mid, mid};

    make_noise(height, rng);
    EACH_TILE(x, y) {
        int near = TILES, next = TILES;
        for (int i = 0; i < ISLANDS; i++) {
            int dx = x - center[i].x, dy = y - center[i].y, d = dx * dx + dy * dy + (i == 4 ? 60 : 0);
            if (d < near) { next = near; near = d; }
            else if (d < next) next = d;
        }
        // Squares grow apart twice as fast as the distance does.
        int between = 0;
        while ((between + 1) * (between + 1) <= near) between++;
        bool channel = next - near < CHANNEL_WIDTH * (between + 1);
        int h = height[y][x] / 2 + TOP / 2 - USUAL(near) * 3;
        height[y][x] = channel || h < 1 ? 0 : h;
        mask[y][x] = true;
    }
    int sea = cutoff(height, mask, ISLAND_LAND_PERCENT);
    if (sea < 1) sea = 1;
    EACH_TILE(x, y) {
        bool edge = x < 2 || y < 2 || x >= map_size - 2 || y >= map_size - 2;
        g->tiles[y][x].terrain = !edge && height[y][x] >= sea ? T_GRASS : T_OCEAN;
    }
    memset(mask, 0, sizeof mask);
    int homes = 0;
    EACH_TILE(x, y) {
        int n = flood(g, mask, (Point){x, y}, list);
        homes += n >= ISLAND_HOME_MIN;
        if (n < ISLET_MIN)
            while (n > 0) { n--; g->tiles[list[n].y][list[n].x].terrain = T_OCEAN; }
    }
    return homes >= 4;
}

// Two lands with a winding strait between them. False if either came out too small.
static bool make_continents(Game *g, Field height)
{
    static Mask mask;
    static Point list[TILES];
    uint32_t *rng = &g->rng;
    int mid = map_size / 2, lean = rng_between(rng, -3, 3), off = map_size / 4 + 1;
    bool turned = rng_below(rng, 2);
    make_noise(height, rng);
    EACH_TILE(x, y) {
        int across = (turned ? y : x) - mid, along = (turned ? x : y) - mid;
        int strait = across + along * lean / 8 + (height[y][x] - TOP / 2) / 128;       // tiles from the middle of it
        int u = (strait < 0 ? -strait : strait) - off, v = along;
        int h = height[y][x] / 2 + TOP / 2 - USUAL(u * u * 2 + v * v) * 5 / 4;
        height[y][x] = u + off < STRAIT_WIDTH / 2 || h < 1 ? 0 : h;
        mask[y][x] = true;
    }
    int sea = cutoff(height, mask, CONTINENT_LAND_PERCENT);
    if (sea < 1) sea = 1;
    EACH_TILE(x, y) {
        bool edge = x < 2 || y < 2 || x >= map_size - 2 || y >= map_size - 2;
        g->tiles[y][x].terrain = !edge && height[y][x] >= sea ? T_GRASS : T_OCEAN;
    }
    memset(mask, 0, sizeof mask);
    int big = 0;
    EACH_TILE(x, y) {
        int n = flood(g, mask, (Point){x, y}, list);
        big += n >= CONTINENT_MIN;
        if (n < ISLET_MIN)
            while (n > 0) { n--; g->tiles[list[n].y][list[n].x].terrain = T_OCEAN; }
    }
    return big == 2;
}

// Land and sea. False if the land came out as the wrong number of islands.
static bool make_land(Game *g, Field height)
{
    static Mask mask;
    static Point list[TILES];
    uint32_t *rng = &g->rng;
    int islands = rng_between(rng, 1, g->player_count > 1 ? 1 : 2), mid = map_size / 2;
    Point center[2] = {{rng_between(rng, mid - 3, mid + 3), rng_between(rng, mid - 3, mid + 3)}};
    if (islands == 2) {
        int along = rng_between(rng, 10, 12) * map_size / MAP_SIZE, across = rng_between(rng, -7, 7);
        Point off = rng_below(rng, 2) ? (Point){along, across} : (Point){across, along};
        center[0] = (Point){mid - off.x, mid - off.y};
        center[1] = (Point){mid + off.x, mid + off.y};
    }

    make_noise(height, rng);
    EACH_TILE(x, y) {
        int nearest = TILES;
        for (int i = 0; i < islands; i++) {
            int dx = x - center[i].x, dy = y - center[i].y, d = dx * dx + dy * dy;
            if (d < nearest) nearest = d;
        }
        int h = height[y][x] / 2 + TOP / 2 - USUAL(nearest) * islands * 3 / 4;
        height[y][x] = h < 0 ? 0 : h;
        mask[y][x] = true;
    }
    int sea = cutoff(height, mask, LAND_PERCENT);
    EACH_TILE(x, y) {
        bool edge = x < 2 || y < 2 || x >= map_size - 2 || y >= map_size - 2;
        g->tiles[y][x].terrain = !edge && height[y][x] >= sea ? T_GRASS : T_OCEAN;
    }

    memset(mask, 0, sizeof mask);
    int big = 0, land = 0;
    EACH_TILE(x, y) {
        int n = flood(g, mask, (Point){x, y}, list);
        if (n >= LANDMASS_MIN) big++;
        if (n < ISLET_MIN)
            while (n > 0) { n--; g->tiles[list[n].y][list[n].x].terrain = T_OCEAN; }
        land += n;
    }
    int percent = land * 100 / (map_size * map_size);
    return big >= 1 && big <= 2 && percent >= 36 && percent <= 59;
}

static bool beside_ocean(const Game *g, int x, int y)
{
    for (int d = 0; d < 4; d++) if (is_ocean(g, x + SIDES[d].x, y + SIDES[d].y)) return true;
    return false;
}

static void make_terrain(Game *g, Field height)
{
    static Mask mask;
    static Field growth;
    EACH_TILE(x, y) mask[y][x] = !is_ocean(g, x, y);
    int mountain = cutoff(height, mask, MOUNTAIN_PERCENT);
    int hills = cutoff(height, mask, MOUNTAIN_PERCENT + HILLS_PERCENT);
    EACH_TILE(x, y) {
        if (!mask[y][x] || height[y][x] < hills) continue;
        g->tiles[y][x].terrain = height[y][x] >= mountain ? T_MOUNTAIN : T_HILLS;
        mask[y][x] = false;
    }

    make_noise(growth, &g->rng);
    int forest = cutoff(growth, mask, FOREST_PERCENT);
    int plains = cutoff(growth, mask, 100 - PLAINS_PERCENT);
    EACH_TILE(x, y) {
        if (!mask[y][x]) continue;
        Tile *t = &g->tiles[y][x];
        if (beside_ocean(g, x, y) && rng_below(&g->rng, 100) < COAST_PERCENT) t->terrain = T_COAST;
        else if (growth[y][x] >= forest) t->terrain = T_FOREST;
        else if (growth[y][x] < plains) t->terrain = T_PLAINS;
    }
}

// Follows `down` from a source to the sea or another river. Returns the length,
// or 0 if the river would cross a mountain, or run beside water
// it should have joined.
static int trace_river(Game *g, uint8_t down[MAP_MAX][MAP_MAX], Point p, Point path[TILES], bool *joined)
{
    static Mask mine;
    int n = 0;
    bool ok = true;
    *joined = false;
    memset(mine, 0, sizeof mine);
    while (ok && !is_ocean(g, p.x, p.y) && !*joined) {
        Point next = {p.x + SIDES[down[p.y][p.x]].x, p.y + SIDES[down[p.y][p.x]].y};
        int touching = 0;
        for (int d = 0; d < 4; d++) {
            Point q = {p.x + SIDES[d].x, p.y + SIDES[d].y};
            if (is_ocean(g, q.x, q.y)) continue;
            bool is_next = q.x == next.x && q.y == next.y;
            if (g->tiles[q.y][q.x].river && !is_next) ok = false;
            touching += mine[q.y][q.x];
        }
        ok &= touching <= 1 && n < TILES - 1 && g->tiles[p.y][p.x].terrain != T_MOUNTAIN && !g->tiles[p.y][p.x].river;
        mine[p.y][p.x] = true;
        path[n++] = p;
        *joined = !is_ocean(g, next.x, next.y) && g->tiles[next.y][next.x].river;
        p = next;
    }
    return ok ? n : 0;
}

// Rivers take the easiest way to the sea over uneven ground. That makes them
// wander and join up, and they always arrive. False if fewer than two did.
static bool make_rivers(Game *g, Field height)
{
    int shortest = g->world == WORLD_ISLANDS ? ISLAND_RIVER_MIN : RIVER_MIN_LENGTH;
    static Field effort, cost;
    static uint8_t down[MAP_MAX][MAP_MAX];
    static Point sources[TILES], path[TILES];
    int source_count = 0;
    EACH_TILE(x, y) {
        int bump = rng_below(&g->rng, 13);
        effort[y][x] = 4 + bump * bump + height[y][x] / 64;     // a few hard tiles make bends
        if (g->tiles[y][x].terrain == T_MOUNTAIN) effort[y][x] += 300;
        cost[y][x] = is_ocean(g, x, y) ? 0 : FAR;
        if (g->tiles[y][x].terrain == T_HILLS) sources[source_count++] = (Point){x, y};
    }
    for (bool changed = true; changed;) {
        changed = false;
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0, tiles = map_size * map_size; i < tiles; i++) {
                int at = pass ? tiles - 1 - i : i, x = at % map_size, y = at / map_size;
                if (is_ocean(g, x, y)) continue;
                for (int d = 0; d < 4; d++) {
                    int c = cost[y + SIDES[d].y][x + SIDES[d].x];
                    if (c == FAR || c + effort[y][x] >= cost[y][x]) continue;
                    cost[y][x] = c + effort[y][x];
                    down[y][x] = d;
                    changed = true;
                }
            }
    }

    int rivers = 0, reached_sea = 0;
    while (source_count > 0 && rivers < RIVERS_WANTED * map_size * map_size / (MAP_SIZE * MAP_SIZE)) {
        int pick = rng_below(&g->rng, source_count);
        bool joined;
        int n = trace_river(g, down, sources[pick], path, &joined);
        if (n < shortest) n = 0;
        sources[pick] = sources[--source_count];
        if (!n) continue;
        for (int i = 0; i < n; i++) g->tiles[path[i].y][path[i].x].river = 1;
        rivers++;
        reached_sea += !joined;
    }
    return reached_sea >= 2;
}

// How good a first city site is, or -1 if it breaks a rule.
int map_site_score(const Game *g, int x, int y)
{
    if (!map_buildable(g, x, y)) return -1;
    int room = 0, wide_room = 0, river = 0, near_river = 0, sea = 0;
    for (int v = -5; v <= 5; v++)
        for (int u = -5; u <= 5; u++) {
            if (!map_inside(x + u, y + v)) continue;
            const Tile *t = &g->tiles[y + v][x + u];
            int range = u * u > v * v ? u * u : v * v;
            bool ok = map_buildable(g, x + u, y + v);
            wide_room += ok;
            if (range > START_ROOM_RANGE * START_ROOM_RANGE) continue;
            room += ok;
            river += t->river;
            near_river += t->river && range <= 1;
            sea |= t->terrain == T_OCEAN;
        }
    if (room < START_ROOM_MIN || (!near_river && g->world == WORLD_LAND)) return -1;
    return wide_room + 3 * river + START_SEA_BONUS * sea;
}

static bool find_start(const Game *g, Point *start)
{
    int best = -1;
    EACH_TILE(x, y) {
        int score = map_site_score(g, x, y);
        if (score > best) { best = score; *start = (Point){x, y}; }
    }
    return best >= 0;
}

Point map_start(const Game *g)
{
    Point start = {map_size / 2, map_size / 2};
    find_start(g, &start);
    return start;
}

static bool every_terrain_present(const Game *g)
{
    int count[T_MOUNTAIN + 1] = {0};
    EACH_TILE(x, y) count[g->tiles[y][x].terrain]++;
    for (int t = 0; t <= T_MOUNTAIN; t++) if (count[t] * 100 < map_size * map_size) return false;
    return true;
}

// Numbers everything joined to a tile, among the tiles `allows` lets through.
static void spread(const Game *g, uint8_t out[MAP_MAX][MAP_MAX], Point from, int number, bool (*allows)(const Game *, int, int), bool corners)
{
    static Point list[TILES];
    int n = 0;
    list[n++] = from;
    out[from.y][from.x] = number;
    for (int i = 0; i < n; i++)
        for (int v = -1; v <= 1; v++)
            for (int u = -1; u <= 1; u++) {
                int x = list[i].x + u, y = list[i].y + v;
                if ((u && v && !corners) || !map_inside(x, y) || out[y][x] || !allows(g, x, y)) continue;
                out[y][x] = number;
                list[n++] = (Point){x, y};
            }
}

static bool is_land(const Game *g, int x, int y) { return !is_ocean(g, x, y); }

// The sea is whatever joins the edge of the map. The rest are lakes.
void map_mark_sea(Game *g)
{
    static uint8_t found[MAP_MAX][MAP_MAX];
    memset(found, 0, sizeof found);
    if (is_ocean(g, 0, 0)) spread(g, found, (Point){0, 0}, 1, is_ocean, true);
    EACH_TILE(x, y) g->tiles[y][x].sea = found[y][x];
}

void map_regions(const Game *g, bool walkable, uint8_t out[MAP_MAX][MAP_MAX])
{
    enum { WIDE = MAP_MAX + 2 };                    // closed all around
    static const int8_t AROUND[8] = {-WIDE, -1, 1, WIDE, -WIDE - 1, -WIDE + 1, WIDE - 1, WIDE + 1};
    static bool open[WIDE * WIDE];                  // far smaller than the tiles, and asked eight times for each
    static uint16_t list[MAP_MAX * MAP_MAX];
    int count = 0;
    memset(open, 0, sizeof open);
    memset(out, 0, MAP_MAX * MAP_MAX);
    EACH_TILE(x, y) open[(y + 1) * WIDE + x + 1] = walkable ? map_buildable(g, x, y) : is_land(g, x, y);
    EACH_TILE(x, y) {
        int from = (y + 1) * WIDE + x + 1, n = 0;
        if (!open[from]) continue;
        if (count == 255) return;
        count++;
        open[from] = false;
        list[n++] = from;
        for (int i = 0; i < n; i++) {
            int at = list[i];
            out[at / WIDE - 1][at % WIDE - 1] = count;
            for (int d = 0; d < (walkable ? 8 : 4); d++) {
                int next = at + AROUND[d];
                if (!open[next]) continue;
                open[next] = false;
                list[n++] = next;
            }
        }
    }
}

static bool good_suits(int good, int terrain)
{
    if (good == GOOD_SALTPETER) return terrain == T_PLAINS || terrain == T_HILLS;
    return good == GOOD_IRON || good == GOOD_COAL ? terrain == T_HILLS || terrain == T_FOREST : terrain == T_GRASS || terrain == T_PLAINS;
}

// Has its own random numbers, so that each map number still gives the land it always did.
static void place(Game *g, uint32_t rng, int first, int end)
{
    for (int good = first; good < end; good++)
        for (int top = 0; top < map_size; top += GOOD_CELL)
            for (int left = 0; left < map_size; left += GOOD_CELL) {
                Point fit[GOOD_CELL * GOOD_CELL];
                int count = 0;
                bool any = rng_below(&rng, 100) < GOOD_PERCENT;
                for (int y = top; y < top + GOOD_CELL && y < map_size; y++)
                    for (int x = left; x < left + GOOD_CELL && x < map_size; x++)
                    {
                        const Tile *t = &g->tiles[y][x];
                        if (good_suits(good, t->terrain) && !t->good && !t->late && !t->density && !t->hut && !t->camp) fit[count++] = (Point){x, y};
                    }
                int pick = rng_below(&rng, GOOD_CELL * GOOD_CELL);
                if (!any || count < 3) continue;
                Point at = fit[pick % count];
                if (good < GOOD_LATE) g->tiles[at.y][at.x].good = good;
                else g->tiles[at.y][at.x].late = good - GOOD_LATE + 1;
            }
}

void map_place_goods(Game *g) { place(g, g->seed ^ 0x600D5, GOOD_WHEAT, GOOD_LATE); }
void map_place_late(Game *g) { place(g, g->seed ^ 0x1A7E5, GOOD_LATE, GOODS); }

void map_generate(Game *g, uint32_t seed)
{
    static Field height;
    map_use(g);
    g->seed = g->rng = seed;
    for (int attempt = 0; attempt < ATTEMPTS; attempt++) {
        memset(g->tiles, 0, sizeof g->tiles);
        EACH_TILE(x, y) g->tiles[y][x].city = NO_CITY;
        if (!(g->world == WORLD_ISLANDS ? make_islands(g, height) : g->world == WORLD_CONTINENTS ? make_continents(g, height) : make_land(g, height))) continue;
        make_terrain(g, height);
        Point start;
        if (every_terrain_present(g) && make_rivers(g, height) && find_start(g, &start)) break;
    }
    map_mark_sea(g);
    map_place_goods(g);
    map_place_late(g);
}
