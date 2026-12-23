#include <string.h>
#include "../src/rules/map.h"
#include "check.h"

#define SEEDS 500
#define EACH_TILE(x, y) for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)

static Game maps[SEEDS + 1];    // generated once; index is the seed

static bool ocean(const Game *g, int x, int y) { return !map_inside(x, y) || g->tiles[y][x].terrain == T_OCEAN; }

// Size of the 4-way connected area of tiles matching `want`, marking them seen.
static int area(const Game *g, bool seen[MAP_SIZE][MAP_SIZE], bool river, int x, int y, bool *at_sea)
{
    static Point stack[MAP_SIZE * MAP_SIZE * 4];
    int top = 0, n = 0;
    stack[top++] = (Point){x, y};
    while (top) {
        Point p = stack[--top];
        if (!map_inside(p.x, p.y) || seen[p.y][p.x]) continue;
        if (river ? !g->tiles[p.y][p.x].river : ocean(g, p.x, p.y)) continue;
        seen[p.y][p.x] = true;
        n++;
        static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int i = 0; i < 4; i++) {
            if (at_sea && ocean(g, p.x + D[i][0], p.y + D[i][1])) *at_sea = true;
            stack[top++] = (Point){p.x + D[i][0], p.y + D[i][1]};
        }
    }
    return n;
}

static void same_seed_same_map(void)
{
    static Game again;
    for (int s = 1; s <= SEEDS; s += 50) {
        map_generate(&again, s);
        CHECK(!memcmp(again.tiles, maps[s].tiles, sizeof again.tiles));
    }
    CHECK(memcmp(maps[1].tiles, maps[2].tiles, sizeof again.tiles));
}

static void edges_are_ocean(void)
{
    for (int s = 1; s <= SEEDS; s++)
        for (int i = 0; i < MAP_SIZE; i++)
            CHECK_MSG(ocean(&maps[s], i, 0) && ocean(&maps[s], 0, i) && ocean(&maps[s], i, MAP_SIZE - 1) &&
                      ocean(&maps[s], MAP_SIZE - 1, i), "seed %d", s);
}

static void land_share(void)
{
    for (int s = 1; s <= SEEDS; s++) {
        int land = 0;
        EACH_TILE(x, y) land += !ocean(&maps[s], x, y);
        int percent = land * 100 / (MAP_SIZE * MAP_SIZE);
        CHECK_MSG(percent >= 35 && percent <= 60, "seed %d: %d%% land", s, percent);
    }
}

static void one_or_two_landmasses(void)
{
    for (int s = 1; s <= SEEDS; s++) {
        bool seen[MAP_SIZE][MAP_SIZE] = {{0}};
        int big = 0, tiny = 0;
        EACH_TILE(x, y) {
            int n = area(&maps[s], seen, false, x, y, NULL);
            big += n >= 60;
            tiny += n > 0 && n < 6;
        }
        CHECK_MSG(big >= 1 && big <= 2 && !tiny, "seed %d: %d big, %d tiny", s, big, tiny);
    }
}

static void every_terrain_appears(void)
{
    for (int s = 1; s <= SEEDS; s++) {
        int count[T_MOUNTAIN + 1] = {0};
        EACH_TILE(x, y) count[maps[s].tiles[y][x].terrain]++;
        for (int t = 0; t <= T_MOUNTAIN; t++)
            CHECK_MSG(count[t] * 100 >= MAP_SIZE * MAP_SIZE, "seed %d: terrain %d has %d", s, t, count[t]);
    }
}

static void coast_touches_ocean(void)
{
    for (int s = 1; s <= SEEDS; s++)
        EACH_TILE(x, y) {
            if (maps[s].tiles[y][x].terrain != T_COAST) continue;
            bool touches = false;
            for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) touches |= ocean(&maps[s], x + u, y + v);
            CHECK_MSG(touches, "seed %d at %d,%d", s, x, y);
        }
}

static void rivers_reach_the_sea(void)
{
    for (int s = 1; s <= SEEDS; s++) {
        bool seen[MAP_SIZE][MAP_SIZE] = {{0}};
        int rivers = 0;
        EACH_TILE(x, y) {
            bool at_sea = false;
            if (!area(&maps[s], seen, true, x, y, &at_sea)) continue;
            rivers++;
            CHECK_MSG(at_sea, "seed %d: river at %d,%d ends inland", s, x, y);
        }
        CHECK_MSG(rivers >= 2, "seed %d: %d rivers", s, rivers);
    }
}

static void start_is_good(void)
{
    for (int s = 1; s <= SEEDS; s++) {
        Point p = map_start(&maps[s]);
        int room = 0;
        bool water = false;
        for (int v = -2; v <= 2; v++)
            for (int u = -2; u <= 2; u++) {
                room += map_buildable(&maps[s], p.x + u, p.y + v);
                if (u * u <= 1 && v * v <= 1 && map_inside(p.x + u, p.y + v))
                    water |= maps[s].tiles[p.y + v][p.x + u].river;
            }
        CHECK_MSG(map_buildable(&maps[s], p.x, p.y) && room >= 8 && water, "seed %d at %d,%d", s, p.x, p.y);
    }
}

int main(void)
{
    for (int s = 1; s <= SEEDS; s++) map_generate(&maps[s], s);
    RUN(same_seed_same_map); RUN(edges_are_ocean); RUN(land_share); RUN(one_or_two_landmasses);
    RUN(every_terrain_appears); RUN(coast_touches_ocean); RUN(rivers_reach_the_sea); RUN(start_is_good);
    return FINISH();
}
