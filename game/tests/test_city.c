#include <stdlib.h>
#include <string.h>
#include "../src/rules/city.h"
#include "../src/rules/game.h"
#include "../src/rules/map.h"
#include "../src/rules/rules.h"
#include "../src/rules/units.h"
#include "check.h"

#define EACH_TILE(x, y) for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)

static Game g, before;

static void land(Terrain t)
{
    memset(&g, 0, sizeof g);
    EACH_TILE(x, y) g.tiles[y][x] = (Tile){.terrain = t, .city = NO_CITY};
    g.turn = 1;
    g.rng = 5;
}

static void terrain(int x0, int y0, int x1, int y1, Terrain t)
{
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) g.tiles[y][x].terrain = t;
}

static int found(int x, int y)
{
    g.units[0] = (Unit){{x, y}, 2, true};
    g.unit_count = 1;
    return unit_found(&g, 0);
}

// Adds a built tile by hand.
static void build(int city, int x, int y, int density)
{
    Tile *t = &g.tiles[y][x];
    if (!t->density) { g.cities[city].tiles++; t->claimed = ++g.claims; }
    g.cities[city].population += density - t->density;
    t->density = density;
    t->city = city;
    City *c = &g.cities[city];
    if (x < c->low.x) c->low.x = x;
    if (y < c->low.y) c->low.y = y;
    if (x > c->high.x) c->high.x = x;
    if (y > c->high.y) c->high.y = y;
}

static void grow(int city, int times)
{
    g.cities[city].trade = 1000;                // no limits on size here
    g.cities[city].buildings = 1 << B_AQUEDUCT;
    while (times--) { g.cities[city].food = 1000; g.cities[city].food_store = 0; city_take_turn(&g, city); }
}

static int count_worked(int city)
{
    int n = 0;
    EACH_TILE(x, y) n += g.tiles[y][x].worked && g.tiles[y][x].city == city;
    return n;
}

static void check_sums(void)
{
    int people[MAX_CITIES] = {0}, tiles[MAX_CITIES] = {0};
    EACH_TILE(x, y) {
        const Tile *t = &g.tiles[y][x];
        if (t->density) {
            CHECK(t->city < g.city_count && map_buildable(&g, x, y) && !t->worked && !t->ruins && t->claimed);
            people[t->city] += t->density;
            tiles[t->city]++;
        } else {
            CHECK(t->worked ? t->city < g.city_count : t->city == NO_CITY);
        }
    }
    for (int i = 0; i < g.city_count; i++) {
        const City *c = &g.cities[i];
        CHECK_MSG(people[i] == c->population && tiles[i] == c->tiles, "city %d: %d/%d people, %d/%d tiles",
                  i, c->population, people[i], c->tiles, tiles[i]);
        CHECK(c->population >= 1 && g.tiles[c->center.y][c->center.x].city == i);
    }
}

// Built tiles reachable from the center without leaving the city.
static int connected(int city)
{
    static Point list[MAP_SIZE * MAP_SIZE];
    bool seen[MAP_SIZE][MAP_SIZE] = {{0}};
    static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    Point c = g.cities[city].center;
    int n = 0;
    list[n++] = c;
    seen[c.y][c.x] = true;
    for (int i = 0; i < n; i++)
        for (int d = 0; d < 4; d++) {
            int x = list[i].x + D[d][0], y = list[i].y + D[d][1];
            if (!map_inside(x, y) || seen[y][x] || !g.tiles[y][x].density || g.tiles[y][x].city != city) continue;
            seen[y][x] = true;
            list[n++] = (Point){x, y};
        }
    return n;
}

static void one_tile_per_citizen(void)
{
    land(T_GRASS);
    int c = found(20, 20);
    build(c, 21, 20, 3);
    build(c, 20, 21, 2);
    city_assign_workers(&g);
    CHECK(count_worked(c) == 6);
    EACH_TILE(x, y) {
        if (!g.tiles[y][x].worked) continue;
        CHECK(!g.tiles[y][x].density && x >= 18 && x <= 23 && y >= 18 && y <= 23);
    }
    terrain(0, 0, MAP_SIZE - 1, MAP_SIZE - 1, T_OCEAN);     // almost nowhere to work
    terrain(20, 20, 21, 21, T_GRASS);
    city_assign_workers(&g);
    CHECK(count_worked(c) == 1 && g.tiles[21][21].worked);
}

static void food_first(void)
{
    land(T_HILLS);
    int c = found(20, 20);
    g.tiles[20][22].terrain = T_GRASS;
    city_assign_workers(&g);                    // center 2, grass 2, eats 1: surplus 3
    CHECK(g.tiles[20][22].worked && g.cities[c].food == 3);
    build(c, 20, 21, 1);
    g.tiles[20][19].terrain = T_FOREST;         // total 3 beats plains, total 2
    g.tiles[19][20].terrain = T_PLAINS;
    city_assign_workers(&g);
    CHECK(g.tiles[20][19].worked && !g.tiles[19][20].worked);
}

static void yields_add_up(void)
{
    land(T_HILLS);
    int c = found(20, 20);
    g.tiles[20][21].terrain = T_GRASS;
    g.tiles[20][21].river = 1;                  // 3/0/1, plus the center's 2/1/1
    city_assign_workers(&g);
    CHECK(g.cities[c].food == 3 + 2 - 1 && g.cities[c].production == 3 && g.cities[c].trade == 2);
}

static void nearest_city_gets_the_tile(void)
{
    land(T_OCEAN);
    terrain(20, 20, 24, 20, T_GRASS);
    found(20, 20);
    found(23, 20);
    city_assign_workers(&g);
    g.cities[0].population = g.cities[1].population = 5;    // enough to take all they can
    city_assign_workers(&g);
    CHECK(g.tiles[20][21].city == 0 && g.tiles[20][22].city == 1 && g.tiles[20][24].city == 1);
}

static void ties_go_to_the_older_city(void)
{
    land(T_OCEAN);
    terrain(20, 20, 24, 20, T_GRASS);
    found(24, 20);
    found(20, 20);
    g.cities[0].population = g.cities[1].population = 5;
    city_assign_workers(&g);
    CHECK(g.tiles[20][22].city == 0);
}

static void store_fills_then_grows(void)
{
    land(T_GRASS);
    int c = found(20, 20), need = city_store_size(1);
    g.cities[c].food = need - 1;
    city_take_turn(&g, c);
    CHECK(g.cities[c].population == 1 && g.cities[c].food_store == need - 1);
    g.cities[c].food = 3;
    city_take_turn(&g, c);
    CHECK(g.cities[c].population == 2 && g.cities[c].food_store == 2);
    check_sums();
}

static void two_out_then_one_up(void)
{
    land(T_GRASS);
    int c = found(20, 20);
    build(c, 21, 20, 1);
    build(c, 19, 20, 1);
    build(c, 20, 19, 1);        // the center now has 3 built sides
    grow(c, 2);
    CHECK(g.cities[c].tiles == 6 && g.tiles[20][20].density == 1);
    grow(c, 1);
    CHECK(g.cities[c].tiles == 6 && g.tiles[20][20].density == 2);
    CHECK(g.change_count == 3 && g.changes[2].kind == CHANGE_BUILD && g.changes[2].at.x == 20);
    land(T_GRASS);
    c = found(20, 20);          // nothing is enclosed, so the third goes out too
    grow(c, 3);
    CHECK(g.cities[c].tiles == 4);
    check_sums();
}

static void houses_ring_the_dense_center(void)
{
    land(T_GRASS);
    int c = found(20, 20), of[4] = {0};
    grow(c, 60);
    EACH_TILE(x, y) {
        of[g.tiles[y][x].density]++;
        if (g.tiles[y][x].density < 3) continue;
        int built_up = (g.tiles[y][x + 1].density > 1) + (g.tiles[y][x - 1].density > 1) +
                       (g.tiles[y + 1][x].density > 1) + (g.tiles[y - 1][x].density > 1);
        CHECK(built_up >= 3);
    }
    CHECK_MSG(of[1] > of[2] && of[2] >= 5 && of[3] >= 1, "%d huts, %d houses, %d dense", of[1], of[2], of[3]);
}

static void follows_a_river(void)
{
    for (int seed = 1; seed <= 50; seed++) {
        land(T_GRASS);
        g.rng = seed;
        for (int x = 0; x < MAP_SIZE; x++) g.tiles[20][x].river = 1;
        int c = found(20, 20), on_river = 0;
        while (g.cities[c].tiles < 10) grow(c, 1);
        EACH_TILE(x, y) on_river += g.tiles[y][x].density && g.tiles[y][x].river;
        CHECK_MSG(on_river >= 6, "seed %d: %d of 10", seed, on_river);
    }
}

static void real_maps_stay_sound(void)
{
    for (int seed = 1; seed <= 20; seed++) {
        game_new(&g, seed);
        unit_found(&g, 0);
        for (int turn = 0; turn < 200; turn++) game_end_turn(&g);
        check_sums();                           // includes: never on water or mountains
        CHECK_MSG(connected(0) == g.cities[0].tiles, "seed %d", seed);
    }
}

static void leaves_a_waiting_settler_alone(void)
{
    land(T_GRASS);
    int c = found(20, 20);
    g.units[1] = (Unit){{21, 20}, 2, true};
    g.unit_count = 2;
    grow(c, 40);
    CHECK(!g.tiles[20][21].density);
    g.units[1].active = false;
    grow(c, 40);                                // once it leaves, the gap fills in
    CHECK(g.tiles[20][21].density);
}

static void starving_shrinks(void)
{
    land(T_GRASS);
    int c = found(20, 20);
    build(c, 21, 20, 2);
    build(c, 22, 20, 2);
    g.cities[c].food = -1;
    g.cities[c].food_store = 1;
    city_take_turn(&g, c);
    CHECK(g.cities[c].population == 5 && g.cities[c].food_store == 0);
    city_take_turn(&g, c);
    CHECK(g.cities[c].population == 4 && g.tiles[20][22].density == 1);
    city_take_turn(&g, c);
    const Tile *t = &g.tiles[20][22];
    CHECK(g.cities[c].population == 3 && !t->density && t->ruins && g.cities[c].tiles == 2);
    CHECK(g.changes[g.change_count - 1].kind == CHANGE_SHRINK);
    g.city_count = 0;                           // leave the ruins alone
    for (int i = 0; i < RUINS_TURNS - 1; i++) game_end_turn(&g);
    CHECK(t->ruins);
    game_end_turn(&g);
    CHECK(!t->ruins && !t->claimed);
}

static void a_city_never_dies(void)
{
    land(T_GRASS);
    int c = found(20, 20);
    build(c, 21, 20, 1);
    for (int i = 0; i < 10; i++) { g.cities[c].food = -5; city_take_turn(&g, c); }
    CHECK(g.cities[c].population == 1 && g.tiles[20][20].density == 1);
    check_sums();
}

static void boxed_in_city(void)
{
    land(T_OCEAN);
    terrain(20, 20, 21, 20, T_GRASS);
    int c = found(20, 20);
    grow(c, 40);
    CHECK(g.cities[c].tiles == 2 && g.cities[c].population == 6);
    CHECK(g.cities[c].food_store <= city_store_size(6));
    check_sums();
}

static void says_when_it_will_grow(void)
{
    City c = {.population = 5, .food = 2};
    int need = city_store_size(5);
    c.food_store = need - 5;
    CHECK(city_turns_to_grow(&c) == 3);
    c.food_store = need;
    CHECK(city_turns_to_grow(&c) == 0);
    c = (City){.population = 5, .food = 0};
    CHECK(city_turns_to_grow(&c) == -1);
    c.food = -2;
    CHECK(city_turns_to_grow(&c) == -1);
}

static void roads_join_close_cities(void)
{
    static const int DISTANCE[] = {ROAD_RANGE, ROAD_RANGE + 1};
    for (int i = 0; i < 2; i++) {
        land(T_GRASS);
        found(20, 20);
        found(20 + DISTANCE[i], 20);
        roads_update(&g);
        int roads = 0;
        EACH_TILE(x, y) roads += g.tiles[y][x].road;
        CHECK(roads == (i ? 0 : ROAD_RANGE + 1));
        int listed = g.change_count;
        roads_update(&g);
        CHECK(g.change_count == listed);        // built once
    }
}

static void no_road_across_water(void)
{
    land(T_GRASS);
    terrain(22, 0, 22, MAP_SIZE - 1, T_OCEAN);
    found(20, 20);
    found(24, 20);
    roads_update(&g);
    EACH_TILE(x, y) CHECK(!g.tiles[y][x].road);
}

static void touching_cities_trade(void)
{
    land(T_HILLS);
    found(20, 20);
    found(23, 20);
    city_assign_workers(&g);
    int alone = g.cities[0].trade;
    build(0, 21, 20, 1);
    build(1, 22, 20, 1);
    city_assign_workers(&g);
    CHECK(g.cities[0].trade == alone + TOUCHING_TRADE && g.cities[1].trade == alone + TOUCHING_TRADE);
}

static void every_change_is_listed(void)
{
    int kinds[3] = {0};
    for (int seed = 1; seed <= 10; seed++) {
        game_new(&g, seed);
        unit_found(&g, 0);
        for (int i = 0; i < 6; i++) unit_move(&g, 1, i & 1, 1), g.units[1].moves = 2;
        unit_found(&g, 1);
        for (int turn = 0; turn < 200; turn++) {
            before = g;
            game_end_turn(&g);
            for (int i = 0; i < g.change_count; i++) {
                Tile *t = &before.tiles[g.changes[i].at.y][g.changes[i].at.x];
                kinds[g.changes[i].kind]++;
                if (g.changes[i].kind == CHANGE_ROAD) t->road = 1;
                else t->density += g.changes[i].kind == CHANGE_BUILD ? 1 : -1;
            }
            EACH_TILE(x, y)
                CHECK(before.tiles[y][x].density == g.tiles[y][x].density && before.tiles[y][x].road == g.tiles[y][x].road);
        }
    }
    CHECK(kinds[CHANGE_BUILD] && kinds[CHANGE_ROAD]);
}

static void long_game_is_safe(void)
{
    game_new(&g, 9);
    EACH_TILE(x, y) if (x % 5 == 0 && y % 5 == 0 && map_buildable(&g, x, y)) found(x, y);
    for (int i = 0; g.city_count < MAX_CITIES && i < MAP_SIZE * MAP_SIZE; i++)
        if (map_buildable(&g, i % MAP_SIZE, i / MAP_SIZE)) found(i % MAP_SIZE, i / MAP_SIZE);
    CHECK_MSG(g.city_count == MAX_CITIES, "%d cities", g.city_count);
    for (int turn = 0; turn < 1000; turn++) {
        game_end_turn(&g);
        if (turn % 50 == 0) check_sums();
    }
    check_sums();
}

int main(void)
{
    RUN(one_tile_per_citizen); RUN(food_first); RUN(yields_add_up); RUN(nearest_city_gets_the_tile);
    RUN(ties_go_to_the_older_city); RUN(store_fills_then_grows); RUN(two_out_then_one_up); RUN(houses_ring_the_dense_center); RUN(follows_a_river);
    RUN(real_maps_stay_sound); RUN(leaves_a_waiting_settler_alone); RUN(starving_shrinks); RUN(a_city_never_dies); RUN(boxed_in_city);
    RUN(says_when_it_will_grow); RUN(roads_join_close_cities); RUN(no_road_across_water); RUN(touching_cities_trade);
    RUN(every_change_is_listed); RUN(long_game_is_safe);
    return FINISH();
}
