#include "world.h"

static void road(int x0, int x1, int y) { for (int x = x0; x <= x1; x++) g.tiles[y][x].road = 1; }

// How far east a unit gets in one turn.
static int run_east(int unit)
{
    int from = g.units[unit].at.x;
    for (int i = 0; i < 20 && unit_move(&g, unit, 1, 0); i++) {}
    return g.units[unit].at.x - from;
}

static void roads_double_the_way(void)
{
    world();
    int slow = put(U_WARRIOR, 0, 10, 10), quick = put(U_WARRIOR, 0, 10, 20), rider = put(U_HORSEMAN, 0, 10, 30);
    road(10, 30, 20);
    road(10, 30, 30);
    CHECK(run_east(slow) == 2 && run_east(quick) == 4 && run_east(rider) == 8);
    CHECK(!g.units[quick].moves);
    units_refresh(&g);
    CHECK(run_east(quick) == 4);                    // and again: nothing is carried over
}

static void one_road_tile_is_no_road(void)
{
    world();
    int u = put(U_WARRIOR, 0, 10, 10);
    road(11, 11, 10);
    CHECK(run_east(u) == 2);
    world();
    u = put(U_WARRIOR, 0, 10, 10);
    for (int x = 11; x < 20; x++) g.tiles[10][x].terrain = T_FOREST;
    road(10, 14, 10);
    CHECK(run_east(u) == 4);                        // even through a forest
}

static void rivers_carry_like_roads_once_one_sails(void)
{
    world();
    for (int x = 10; x <= 30; x++) g.tiles[10][x].river = 1, g.tiles[10][x].terrain = T_FOREST;
    int early = put(U_WARRIOR, 0, 10, 10);
    CHECK(run_east(early) == 1);                    // wading through a forest
    static PathField before;
    path_field(&g, 0, &(Point){20, 10}, 1, 40, before);
    CHECK_MSG(before[10][10] == 22, "%d", before[10][10]);       // better over the grass beside it
    world();
    tech_learn(&g, 0, RIVER_TECH);
    for (int x = 10; x <= 30; x++) g.tiles[10][x].river = 1, g.tiles[10][x].terrain = T_FOREST;
    int u = put(U_WARRIOR, 0, 10, 10);
    CHECK(run_east(u) == 4);                        // even through a forest
    static PathField field;                         // whoever looks for a way knows it too
    path_field(&g, 0, &(Point){20, 10}, 1, 40, field);
    CHECK_MSG(field[10][10] == 10, "%d", field[10][10]);
    road(15, 15, 10);
    g.tiles[10][15].river = 0;
    unit_remove(&g, u);
    CHECK(run_east(put(U_HORSEMAN, 0, 12, 10)) == 8);       // from the water to a road and back
}

static void river(int x0, int x1, int y) { for (int x = x0; x <= x1; x++) g.tiles[y][x].river = 1; }

static void a_river_joins_cities(void)
{
    world();
    int a = settle_at(0, 10, 20), b = settle_at(0, 16, 20), other = settle_at(1, 22, 20);
    river(11, 14, 21);
    roads_update(&g);
    CHECK(g.cities[a].links == 0);                  // it ends too early
    river(15, 21, 21);
    roads_update(&g);
    CHECK(g.cities[a].links == 0 && g.cities[b].links == 0);        // nobody sails it yet
    tech_learn(&g, 1, RIVER_TECH);
    roads_update(&g);
    CHECK(g.cities[a].links == 0);                  // what others know does not help
    tech_learn(&g, 0, RIVER_TECH);
    roads_update(&g);
    CHECK(g.cities[a].links == 1 && g.cities[b].links == 1 && g.cities[other].links == 0);
}

// The first half of the way is a river, so only the rest needs a road.
static void a_worker_lays_only_what_the_river_leaves(void)
{
    for (int by_itself = 0; by_itself < 2; by_itself++) {
        world();
        int a = settle_at(0, 20, 20), b = settle_at(0, 26, 20), w = put(U_WORKER, 0, 20, 20), turns = 0;
        river(21, 23, 20);
        tech_learn(&g, 0, RIVER_TECH);
        g.units[w].goal = g.cities[b].center;
        unit_order(&g, w, by_itself ? ORDER_AUTO : ORDER_ROUTE);
        if (!by_itself) unit_route(&g, w);
        while (g.cities[a].links == 0 && turns++ < 40) game_end_turn(&g);
        CHECK_MSG(g.cities[a].links == 1 && g.cities[b].links == 1, "%d turns", turns);
        int wet = 0, dry = 0;
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (g.tiles[y][x].road) g.tiles[y][x].river ? wet++ : dry++;
        CHECK_MSG(!wet && dry <= 3, "%d roads on water, %d on land", wet, dry);
    }
}

static void nobody_paves_a_river_they_sail(void)
{
    world();
    int w = put(U_WORKER, 0, 20, 20);
    CHECK(unit_can_road(&g, w));
    river(20, 20, 20);
    CHECK(unit_can_road(&g, w));                    // a road goes on through the water
    tech_learn(&g, 0, RIVER_TECH);
    CHECK(!unit_can_road(&g, w));
}

static void streets_are_roads_for_their_owner(void)
{
    world();
    settle_at(0, 20, 20);
    for (int x = 21; x < 25; x++) g.tiles[20][x] = (Tile){.terrain = T_GRASS, .density = 1, .city = 0};
    int mine = put(U_WARRIOR, 0, 20, 20);
    CHECK(run_east(mine) == 4);
    unit_remove(&g, mine);
    int theirs = put(U_WARRIOR, 1, 21, 20);
    CHECK(run_east(theirs) == 2);
}

static void a_won_fight_still_ends_the_turn(void)
{
    world();
    road(10, 20, 10);
    int a = put(U_CAVALRY, 0, 10, 10);
    put(U_WORKER, 1, 30, 30);
    put(U_WARRIOR, 1, 11, 10);
    units_see(&g);
    for (int i = 0; i < 9 && g.units[a].at.x == 10; i++) { g.units[a].moves = 4; g.units[a].damage = 0; combat_attack(&g, a, (Point){11, 10}); }
    CHECK(g.units[a].at.x == 11 && !g.units[a].moves);
}

// Whoever follows the field takes the road around when that is quicker.
static void the_way_uses_roads(void)
{
    world();
    int u = put(U_WARRIOR, 0, 10, 10);
    road(11, 29, 12);
    static PathField field;
    Point goal = {30, 10}, step;
    path_for(&g, u, &goal, 1, 120, field);
    int turns = 0, on_road = 0;
    while (g.units[u].at.x != 30 && turns++ < 30) {
        while (g.units[u].moves && path_next(&g, u, field, &step)) {
            CHECK(unit_move(&g, u, step.x - g.units[u].at.x, step.y - g.units[u].at.y));
            on_road += g.tiles[g.units[u].at.y][g.units[u].at.x].road;
        }
        units_refresh(&g);
    }
    CHECK_MSG(turns <= 7 && on_road > 10, "%d turns, %d on the road", turns, on_road);     // 10 straight across
}

static int count_roads(void)
{
    int n = 0;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) n += g.tiles[y][x].road;
    return n;
}

static void cities_lay_no_roads(void)
{
    world();
    settle_at(0, 20, 20);
    settle_at(0, 25, 20);
    for (int i = 0; i < 5; i++) game_end_turn(&g);
    CHECK(!count_roads() && !g.cities[0].links);
}

static void a_worker_joins_two_cities(void)
{
    world();
    int a = settle_at(0, 20, 20), b = settle_at(0, 26, 20), w = put(U_WORKER, 0, 20, 20), turns = 0;
    g.units[w].goal = g.cities[b].center;
    unit_order(&g, w, ORDER_ROUTE);
    unit_route(&g, w);
    while (g.units[w].order == ORDER_ROUTE && turns++ < 20) game_end_turn(&g);
    CHECK_MSG(turns <= 8 && g.cities[a].links == 1 && g.cities[b].links == 1, "%d turns, %d links", turns, g.cities[a].links);
}

static void no_road_to_an_island(void)
{
    world();
    for (int y = 0; y < MAP_SIZE; y++) g.tiles[y][22] = (Tile){.terrain = T_OCEAN, .sea = 1, .city = NO_CITY};
    settle_at(0, 20, 20);
    settle_at(0, 24, 20);
    int w = put(U_WORKER, 0, 20, 20);
    unit_order(&g, w, ORDER_AUTO);
    for (int i = 0; i < 10; i++) game_end_turn(&g);
    CHECK(!g.cities[0].links);
}

static void a_road_across_enemies_is_given_up(void)
{
    world();
    int a = settle_at(0, 20, 20), b = settle_at(0, 26, 20), w = put(U_WORKER, 0, 20, 20);
    (void)a;
    g.units[w].goal = g.cities[b].center;
    unit_order(&g, w, ORDER_ROUTE);
    for (int y = 0; y < MAP_SIZE; y++) g.tiles[y][23] = (Tile){.terrain = T_OCEAN, .sea = 1, .city = NO_CITY};
    for (int i = 0; i < 6; i++) game_end_turn(&g);
    CHECK(g.units[w].order == ORDER_NONE);
}

static void automatic_workers_build_roads(void)
{
    world();
    settle_at(0, 20, 20);
    settle_at(0, 26, 20);
    int w = put(U_WORKER, 0, 20, 20);
    unit_order(&g, w, ORDER_AUTO);
    for (int i = 0; i < 40; i++) game_end_turn(&g);
    CHECK_MSG(g.cities[0].links == 1, "%d roads", count_roads());
}

static void rivals_build_roads(void)
{
    int linked = 0, cities = 0;
    for (int seed = 1; seed <= 6; seed++) {
        game_setup(&g, seed, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 100 && !g.win_kind) game_end_turn(&g);
        for (int i = 0; i < g.city_count; i++) linked += g.cities[i].links > 0;
        cities += g.city_count;
    }
    CHECK_MSG(linked * 2 > cities, "%d of %d cities joined", linked, cities);
}

static void rail(int x0, int x1, int y, int city) { for (int x = x0; x <= x1; x++) g.tiles[y][x].road = g.tiles[y][x].rail = 1, g.tiles[y][x].claimed = 1 + city; }

static void railroads_go_four_times_as_far(void)
{
    world();
    int city = settle_at(0, 5, 5), u = put(U_WARRIOR, 0, 10, 10);
    rail(10, 40, 10, city);
    CHECK(run_east(u) == 2 * RAIL_TIMES && !g.units[u].moves);
    units_refresh(&g);
    CHECK(run_east(u) == 2 * RAIL_TIMES);
}

static void every_other_track_is_only_a_road(void)
{
    world();
    int city = settle_at(0, 5, 5), u = put(U_WARRIOR, 0, 10, 10);
    road(10, 40, 10);
    for (int x = 10; x <= 40; x += 2) rail(x, x, 10, city);
    CHECK(run_east(u) == 4);
}

static void enemies_only_find_a_road(void)
{
    world();
    int city = settle_at(0, 5, 5);
    rail(10, 40, 10, city);
    int u = put(U_WARRIOR, 1, 10, 10);
    CHECK(run_east(u) == 4);
    g.cities[city].owner = 1;                       // tracks change hands with their city
    units_refresh(&g);
    CHECK(run_east(u) == 2 * RAIL_TIMES);
}

static int lay(int w)
{
    int turns = 0;
    unit_order(&g, w, ORDER_RAIL);
    while (g.units[w].order == ORDER_RAIL && turns < 20) { units_refresh(&g); turns++; }
    return turns;
}

static void tracks_take_steam_and_time(void)
{
    world();
    int city = settle_at(0, 5, 5), w = put(U_WORKER, 0, 10, 10);
    CHECK(!unit_can_rail(&g, w));
    g.players[0].techs |= 1u << RAIL_TECH;
    CHECK(unit_can_rail(&g, w));
    int bare = lay(w);
    const Tile *t = &g.tiles[10][10];
    CHECK_MSG(bare == RAIL_BARE_TURNS && t->rail && t->road && t->claimed == 1 + city, "%d", bare);
    CHECK(!unit_can_rail(&g, w) && !unit_can_road(&g, w));
    unit_place(&g, w, (Point){12, 10});
    road(12, 12, 10);
    CHECK(lay(w) == RAIL_TURNS && g.tiles[10][12].rail);
    unit_place(&g, w, (Point){14, 10});
    river(14, 14, 10);
    CHECK(lay(w) == RAIL_BARE_TURNS && g.tiles[10][14].rail && g.tiles[10][14].road);
    unit_place(&g, w, (Point){16, 10});             // ruins do not take the tracks with them when they are gone
    g.tiles[10][16].ruins = 1;
    g.tiles[10][16].claimed = 1;
    lay(w);
    CHECK(g.tiles[10][16].rail && !g.tiles[10][16].ruins && path_rail(&g, 0, 16, 10));
}

static void a_plan_counts_the_same_steps(void)
{
    world();
    int city = settle_at(0, 5, 5), u = put(U_WARRIOR, 0, 10, 10), steps = 0;
    rail(10, 13, 10, city);
    road(14, 40, 10);
    Unit ahead = g.units[u];
    for (int left = ahead.moves; left > 0; steps++) { Point to = {ahead.at.x + 1, 10}; left -= unit_ride(&g, &ahead, to, 1); ahead.at = to; }
    CHECK_MSG(run_east(u) == steps, "%d", steps);
}

static void workers_lay_tracks_between_cities_last(void)
{
    world();
    int a = settle_at(0, 20, 20), b = settle_at(0, 26, 20), turns = 0;
    int w = put(U_WORKER, 0, 20, 20);
    road(21, 25, 20);
    roads_plan(&g, 0);
    CHECK(!roads_want_rail() && !road_wanted(22, 20));
    g.players[0].techs |= 1u << RAIL_TECH;
    roads_plan(&g, 0);
    CHECK(roads_want_rail() && road_wanted(22, 20));
    unit_order(&g, w, ORDER_AUTO);
    while (turns++ < 80) { roads_plan(&g, 0); if (!roads_want_rail()) break; game_end_turn(&g); }
    int tracks = 0;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) tracks += g.tiles[y][x].rail;
    CHECK_MSG(turns < 80 && tracks >= 1 && tracks <= 5 && g.cities[a].links == 1 && g.cities[b].links == 1, "%d turns, %d tracks", turns, tracks);
}

static void rivals_build_railroads(void)
{
    int tracks = 0;
    for (int map = 1; map <= 4; map++) {
        game_setup(&g, map, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 140 && !g.win_kind) game_end_turn(&g);
        for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) { tracks += g.tiles[y][x].rail; CHECK(!g.tiles[y][x].rail || g.tiles[y][x].road); }
    }
    CHECK_MSG(tracks > 20 && tracks < 1200, "%d", tracks);
}

static void units_pass_through_their_own(void)
{
    world();
    int a = put(U_HORSEMAN, 0, 20, 20), b = put(U_WARRIOR, 0, 21, 20);
    Point over[] = {{21, 20}, {22, 20}};
    CHECK(!unit_can_step(&g, a, over[0]) && unit_can_pass(&g, a, over[0]) && !unit_move(&g, a, 1, 0));
    CHECK(!unit_cross(&g, a, over, 1) && g.units[a].at.x == 20);        // never to stay there
    int moves = g.units[a].moves;
    CHECK(unit_cross(&g, a, over, 2) && g.units[a].at.x == 22 && g.units[a].moves == moves - 2 && g.units[b].at.x == 21);
    CHECK(unit_soldier_at(&g, over[0]) == b);
    // Not without the moves to come out on the other side.
    g.units[a].moves = 1;
    CHECK(!unit_cross(&g, a, (Point[]){{21, 20}, {20, 20}}, 2) && g.units[a].at.x == 22 && g.units[a].moves == 1);
    // Nor through anybody else, or onto a tile that is taken.
    g.units[a].moves = 4;
    put(U_WARRIOR, 0, 20, 20);
    CHECK(!unit_cross(&g, a, (Point[]){{21, 20}, {20, 20}}, 2) && unit_cross(&g, a, (Point[]){{21, 20}, {20, 20}, {19, 20}}, 3));
    g.units[a].moves = 4;
    int foe = put(U_WARRIOR, 1, 19, 19);
    CHECK(!unit_can_pass(&g, a, g.units[foe].at));
}

static void a_long_walk_goes_past_its_own(void)
{
    world();
    int a = put(U_HORSEMAN, 0, 20, 20);
    for (int y = 0; y < MAP_SIZE; y++) if (y != 20) g.tiles[y][21].terrain = g.tiles[y][22].terrain = T_MOUNTAIN;        // a pass, with soldiers in it
    put(U_WARRIOR, 0, 21, 20); put(U_WARRIOR, 0, 22, 20);
    unit_go(&g, a, (Point){25, 20});
    CHECK_MSG(g.units[a].at.x == 24, "at %d", g.units[a].at.x);
}

static void workers_pass_workers(void)
{
    world();
    int a = put(U_WORKER, 0, 20, 20);
    put(U_WORKER, 0, 21, 20);
    CHECK(unit_can_pass(&g, a, (Point){21, 20}) && unit_cross(&g, a, (Point[]){{21, 20}, {22, 20}}, 2));
}

int main(void)
{
    RUN(railroads_go_four_times_as_far); RUN(every_other_track_is_only_a_road); RUN(enemies_only_find_a_road); RUN(tracks_take_steam_and_time);
    RUN(a_plan_counts_the_same_steps); RUN(workers_lay_tracks_between_cities_last); RUN(rivals_build_railroads);
    RUN(roads_double_the_way); RUN(one_road_tile_is_no_road); RUN(rivers_carry_like_roads_once_one_sails); RUN(a_river_joins_cities); RUN(a_worker_lays_only_what_the_river_leaves); RUN(nobody_paves_a_river_they_sail); RUN(streets_are_roads_for_their_owner); RUN(a_won_fight_still_ends_the_turn);
    RUN(the_way_uses_roads); RUN(cities_lay_no_roads); RUN(a_worker_joins_two_cities); RUN(no_road_to_an_island);
    RUN(a_road_across_enemies_is_given_up); RUN(automatic_workers_build_roads); RUN(rivals_build_roads);
    RUN(units_pass_through_their_own); RUN(a_long_walk_goes_past_its_own); RUN(workers_pass_workers);
    return FINISH();
}
