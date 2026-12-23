#include "scene.h"

#include <math.h>
#include <string.h>

#define CITY_X 8
#define CITY_Y 7
#define TARGET_TILES 40
#define FIELD_RANGE 2
#define NEVER 255

// ~ ocean  c coast (shore land)  . grass  , plains  f forest  h hills  M mountain
static const char MAP[SCENE_SIZE][SCENE_SIZE + 1] = {
    "MMMhhff...,,..ff",
    "MMhhff...,,,...f",
    "Mhhf....,,,....f",
    "hhf......,......",
    "hf.....,,.......",
    "f......,,...h...",
    ".......,...hhh..",
    "............hh..",
    ",,.............f",
    ",,,....,,.....ff",
    ",,.....,,,...fff",
    "cc......,,....ff",
    "~~cc.......ccccc",
    "~~~~cc...cc~~~~~",
    "~~~~~cccc~~~~~~~",
    "~~~~~~~~~~~~~~~~",
};

// From the hills down to the sea.
static const uint8_t RIVER[][2] = {
    {4, 3}, {5, 3}, {5, 4}, {6, 4}, {6, 5}, {6, 6}, {6, 7}, {7, 7},
    {7, 8}, {7, 9}, {7, 10}, {7, 11}, {7, 12}, {7, 13}, {7, 14},
};

static const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};

static bool on_map(int x, int y)
{
    return x >= 0 && y >= 0 && x < SCENE_SIZE && y < SCENE_SIZE;
}

static Terrain terrain_at(int x, int y)
{
    if (!on_map(x, y)) return T_OCEAN;
    switch (MAP[y][x]) {
        case 'c': return T_COAST;
        case '.': return T_GRASS;
        case ',': return T_PLAINS;
        case 'f': return T_FOREST;
        case 'h': return T_HILLS;
        case 'M': return T_MOUNTAIN;
        default:  return T_OCEAN;
    }
}

static bool river_at(int x, int y)
{
    for (unsigned i = 0; i < sizeof RIVER / sizeof RIVER[0]; i++)
        if (RIVER[i][0] == x && RIVER[i][1] == y) return true;
    return false;
}

static bool buildable(int x, int y)
{
    Terrain t = terrain_at(x, y);
    return t != T_OCEAN && t != T_MOUNTAIN;
}

// Working state while the growth sequence is computed.
typedef struct {
    uint8_t density[SCENE_SIZE][SCENE_SIZE];
    uint8_t order[SCENE_SIZE * SCENE_SIZE][2];  // city tiles, oldest first
    int tiles, population;
    uint32_t seed;
} Growth;

static bool in_city(const Growth *g, int x, int y)
{
    return on_map(x, y) && g->density[y][x] > 0;
}

static int city_neighbors(const Growth *g, int x, int y)
{
    int n = 0;
    for (int i = 0; i < 4; i++) n += in_city(g, x + DX[i], y + DY[i]);
    return n;
}

// The design's tile scores: rivers and coasts attract, hills repel.
static int claim_score(Growth *g, int x, int y)
{
    static const int TERRAIN_SCORE[] = {
        [T_COAST] = 2, [T_GRASS] = 2, [T_PLAINS] = 2, [T_FOREST] = 0, [T_HILLS] = -1,
    };
    g->seed = g->seed * 1664525u + 1013904223u;
    int jitter = (g->seed >> 24) % 3;
    return TERRAIN_SCORE[terrain_at(x, y)] + (river_at(x, y) ? 3 : 0) + city_neighbors(g, x, y) + jitter;
}

static bool pick_claim(Growth *g, int *out_x, int *out_y)
{
    int best = -100;
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++) {
            if (g->density[y][x] || !buildable(x, y) || !city_neighbors(g, x, y)) continue;
            int score = claim_score(g, x, y);
            if (score > best) { best = score; *out_x = x; *out_y = y; }
        }
    return best > -100;
}

static bool pick_densify(const Growth *g, int *out_x, int *out_y)
{
    for (int i = 0; i < g->tiles; i++) {
        int x = g->order[i][0], y = g->order[i][1], enclosed = 0;
        if (g->density[y][x] >= 3) continue;
        for (int d = 0; d < 4; d++) {
            int u = x + DX[d], v = y + DY[d];
            enclosed += in_city(g, u, v) || !buildable(u, v);
        }
        if (enclosed >= 3) { *out_x = x; *out_y = y; return true; }
    }
    return false;
}

// Squared distance to the closest city tile within field range, or -1 if none.
static int city_distance(const Growth *g, int x, int y)
{
    int best = -1;
    for (int v = -FIELD_RANGE; v <= FIELD_RANGE; v++)
        for (int u = -FIELD_RANGE; u <= FIELD_RANGE; u++)
            if (in_city(g, x + u, y + v) && (best < 0 || u * u + v * v < best))
                best = u * u + v * v;
    return best;
}

// One field per citizen, nearest to the city first, then nearest to its center.
static void place_fields(const Growth *g, uint16_t rows[SCENE_SIZE])
{
    memset(rows, 0, SCENE_SIZE * sizeof rows[0]);
    for (int n = 0; n < g->population; n++) {
        int best = 1 << 20, bx = -1, by = -1;
        for (int y = 0; y < SCENE_SIZE; y++)
            for (int x = 0; x < SCENE_SIZE; x++) {
                Terrain t = terrain_at(x, y);
                if (t != T_GRASS && t != T_PLAINS) continue;
                if (g->density[y][x] || (rows[y] >> x & 1)) continue;
                int edge = city_distance(g, x, y);
                if (edge < 0) continue;
                int dist = edge * 1000 + (x - CITY_X) * (x - CITY_X) + (y - CITY_Y) * (y - CITY_Y);
                if (dist < best) { best = dist; bx = x; by = y; }
            }
        if (bx < 0) return;
        rows[by] |= 1u << bx;
    }
}

static void grow(Scene *s, Growth *g, int x, int y)
{
    if (g->density[y][x] == 0) {
        g->order[g->tiles][0] = x;
        g->order[g->tiles][1] = y;
        g->tiles++;
    }
    g->density[y][x]++;
    g->population++;
    s->reached[y][x][g->density[y][x]] = s->event_count;
    place_fields(g, s->fields[s->event_count]);
    s->event_count++;
}

void scene_init(Scene *s)
{
    memset(s, 0, sizeof *s);
    memset(s->reached, NEVER, sizeof s->reached);
    s->cam_x = CITY_X;
    s->cam_y = CITY_Y;

    Growth g = { .seed = 7 };
    grow(s, &g, CITY_X, CITY_Y);
    while (g.tiles < TARGET_TILES && s->event_count < SCENE_MAX_EVENTS) {
        int x, y;
        bool densify_turn = s->event_count % 3 == 0;
        bool found = densify_turn ? pick_densify(&g, &x, &y) || pick_claim(&g, &x, &y)
                                  : pick_claim(&g, &x, &y) || pick_densify(&g, &x, &y);
        if (!found) break;
        grow(s, &g, x, y);
    }
}

void scene_update(Scene *s, float dt)
{
    if (s->paused || s->stress) return;
    float cycle = (s->event_count - 1) * STEP_SECONDS + BUILD_SECONDS + HOLD_SECONDS;
    s->time = fmodf(s->time + dt, cycle);
}

static float clamp(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

void scene_scroll(Scene *s, float dx, float dy)
{
    s->cam_x = clamp(s->cam_x + dx, 0, SCENE_SIZE - 1);
    s->cam_y = clamp(s->cam_y + dy, 0, SCENE_SIZE - 1);
}

static int current_event(const Scene *s)
{
    int e = (int)(s->time / STEP_SECONDS);
    return e < s->event_count ? e : s->event_count - 1;
}

TileView scene_tile(const Scene *s, int x, int y)
{
    TileView t = { .terrain = terrain_at(x, y), .build = 1.0f,
                   .variant = ((unsigned)x * 7 + (unsigned)y * 13 + ((unsigned)(x * y) >> 1)) & 3 };
    if (s->stress) {
        t.terrain = T_GRASS;
        t.density = 3;
        return t;
    }
    if (!on_map(x, y)) return t;

    int now = current_event(s);
    t.river = river_at(x, y);
    t.field = s->fields[now][y] >> x & 1;
    for (int d = 1; d <= 3; d++) {
        int event = s->reached[y][x][d];
        if (event == NEVER || event > now) break;
        t.density = d;
        // The first hut is already standing when the sequence starts.
        t.build = event == 0 ? 1.0f : clamp((s->time - event * STEP_SECONDS) / BUILD_SECONDS, 0, 1);
    }
    return t;
}

int scene_city_tiles(const Scene *s)
{
    int n = 0;
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++) n += scene_tile(s, x, y).density > 0;
    return n;
}
