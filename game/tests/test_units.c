#include <stdlib.h>
#include "../src/rules/game.h"
#include <string.h>
#include "../src/rules/game.h"
#include "../src/rules/map.h"
#include "../src/rules/rules.h"
#include "../src/rules/units.h"
#include "check.h"

static Game g, before;

// All grass, unseen, with one settler in the middle.
static void meadow(void)
{
    memset(&g, 0, sizeof g);
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x] = (Tile){.terrain = T_GRASS, .city = NO_CITY};
    g.turn = 1;
    g.unit_count = 1;
    g.units[0] = (Unit){{20, 20}, SETTLER_MOVES, true};
}

static void refused(int dx, int dy)
{
    before = g;
    CHECK(!unit_move(&g, 0, dx, dy));
    CHECK(!memcmp(&g, &before, sizeof g));
}

static void starts_with_two_settlers(void)
{
    for (uint32_t seed = 1; seed <= 200; seed++) {
        game_new(&g, seed);
        const Unit *a = &g.units[0], *b = &g.units[1];
        CHECK(g.turn == 1 && g.unit_count == 2 && g.city_count == 0);
        CHECK(a->active && b->active && a->moves == 2 && b->moves == 2);
        CHECK(a->at.x != b->at.x || a->at.y != b->at.y);
        CHECK(map_buildable(&g, a->at.x, a->at.y) && map_buildable(&g, b->at.x, b->at.y));
        CHECK(g.tiles[a->at.y][a->at.x].seen && g.tiles[b->at.y][b->at.x].seen);
    }
}

static void open_land_costs_one(void)
{
    meadow();
    CHECK(unit_move(&g, 0, 1, 0) && g.units[0].moves == 1 && g.units[0].at.x == 21);
    CHECK(unit_move(&g, 0, 1, 1) && g.units[0].moves == 0);
    refused(1, 0);
}

static void forest_and_hills_cost_two(void)
{
    meadow();
    g.tiles[20][21].terrain = T_FOREST;
    g.tiles[21][20].terrain = T_HILLS;
    CHECK(unit_move_cost(&g, 0, (Point){21, 20}) == 2 && unit_move_cost(&g, 0, (Point){20, 21}) == 2);
    CHECK(unit_move(&g, 0, 1, 0) && g.units[0].moves == 0);
    meadow();
    g.tiles[20][21].terrain = T_FOREST;
    g.units[0].moves = 1;
    refused(1, 0);
}

static void cannot_enter_ocean_or_mountains(void)
{
    meadow();
    g.tiles[20][21].terrain = T_OCEAN;
    g.tiles[20][19].terrain = T_MOUNTAIN;
    refused(1, 0);
    refused(-1, 0);
}

static void cannot_leave_the_map(void)
{
    meadow();
    g.units[0].at = (Point){0, 0};
    refused(-1, 0);
    refused(0, -1);
}

static void settlers_do_not_share_a_tile(void)
{
    meadow();
    g.unit_count = 2;
    g.units[1] = (Unit){{21, 20}, SETTLER_MOVES, true};
    refused(1, 0);
}

static void exploring_reveals(void)
{
    meadow();
    unit_move(&g, 0, 1, 0);
    for (int v = -3; v <= 3; v++)
        for (int u = -3; u <= 3; u++) {
            bool near = u >= -2 && u <= 2 && v >= -2 && v <= 2;
            CHECK(g.tiles[20 + v][21 + u].seen == near);
        }
    unit_move(&g, 0, 1, 0);
    CHECK(g.tiles[20][19].seen);
}

static void founding_makes_a_hut(void)
{
    meadow();
    CHECK(unit_can_found(&g, 0));
    CHECK(unit_found(&g, 0) == 0);
    const City *c = &g.cities[0];
    const Tile *t = &g.tiles[20][20];
    CHECK(g.city_count == 1 && c->population == 1 && c->tiles == 1 && c->center.x == 20 && c->center.y == 20);
    CHECK(t->density == 1 && t->city == 0 && t->claimed > 0 && !t->worked);
    CHECK(!g.units[0].active && unit_next_waiting(&g, -1) == -1 && unit_at(&g, (Point){20, 20}) == -1);
    CHECK(unit_found(&g, 0) == -1);
}

static void cities_keep_apart(void)
{
    static const int DISTANCE[] = {1, 2, 3};
    for (int i = 0; i < 3; i++) {
        meadow();
        unit_found(&g, 0);
        g.unit_count = 2;
        g.units[1] = (Unit){{20 + DISTANCE[i], 21}, SETTLER_MOVES, true};
        CHECK(unit_can_found(&g, 1) == (DISTANCE[i] >= 3));
        CHECK((unit_found(&g, 1) >= 0) == (DISTANCE[i] >= 3));
    }
}

static void next_waiting_goes_around(void)
{
    meadow();
    g.unit_count = 3;
    g.units[1] = (Unit){{25, 20}, 0, true};
    g.units[2] = (Unit){{30, 20}, 1, true};
    CHECK(unit_next_waiting(&g, -1) == 0);
    CHECK(unit_next_waiting(&g, 0) == 2);
    CHECK(unit_next_waiting(&g, 2) == 0);
}

static void ending_a_turn_restores_moves(void)
{
    meadow();
    unit_move(&g, 0, 1, 0);
    game_end_turn(&g);
    CHECK(g.turn == 2 && g.units[0].moves == SETTLER_MOVES);
}

static void boxed_in_settler_is_harmless(void)
{
    meadow();
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) if (u || v) g.tiles[20 + v][20 + u].terrain = T_OCEAN;
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) if (u || v) refused(u, v);
    game_end_turn(&g);
    CHECK(g.turn == 2);
}

static void settlers_start_apart(void)
{
    static Game real;
    int apart = 0, all = 0;
    for (int seed = 1; seed <= 50; seed++) {
        game_setup(&real, seed, 4, 0);
        for (int i = 0; i + 1 < real.unit_count; i++) {
            if (real.units[i].type != U_SETTLER || real.units[i + 1].type != U_SETTLER) continue;
            all++;
            CHECK(unit_soldier_at(&real, real.units[i].at) < 0);           // nobody stands in the way
            Point a = real.units[i].at, b = real.units[i + 1].at;
            apart += abs(a.x - b.x) == 2 || abs(a.y - b.y) == 2;
        }
    }
    CHECK_MSG(apart * 10 >= all * 9, "%d of %d", apart, all);
}

int main(void)
{
    RUN(settlers_start_apart);
    RUN(starts_with_two_settlers); RUN(open_land_costs_one); RUN(forest_and_hills_cost_two);
    RUN(cannot_enter_ocean_or_mountains); RUN(cannot_leave_the_map); RUN(settlers_do_not_share_a_tile);
    RUN(exploring_reveals); RUN(founding_makes_a_hut); RUN(cities_keep_apart); RUN(next_waiting_goes_around);
    RUN(ending_a_turn_restores_moves); RUN(boxed_in_settler_is_harmless);
    return FINISH();
}
