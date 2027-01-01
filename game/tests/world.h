// A flat meadow with two players at war, for tests.
#ifndef WORLD_H
#define WORLD_H

#include <stdlib.h>
#include <string.h>
#include "../src/rules/ai.h"
#include "../src/rules/city.h"
#include "../src/rules/combat.h"
#include "../src/rules/game.h"
#include "../src/rules/known.h"
#include "../src/rules/map.h"
#include "../src/rules/path.h"
#include "../src/rules/players.h"
#include "../src/rules/roads.h"
#include "../src/rules/rules.h"
#include "../src/rules/ties.h"
#include "../src/rules/units.h"
#include "check.h"

static Game g;

static inline void world(void)
{
    memset(&g, 0, sizeof g);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x] = (Tile){.terrain = T_GRASS, .city = NO_CITY};
    g.turn = 1;
    g.rng = 7;
    g.land = MAP_SIZE * MAP_SIZE;
    g.player_count = 2;
    g.difficulty = 2;                       // where rivals make no mistakes
    for (int p = 0; p < 2; p++)
        g.players[p] = (Player_State){.alive = 1, .human = p == 0, .researching = NO_TECH, .target_city = NO_CITY, .gold = 100};
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
}

static inline int put(int type, int player, int x, int y) { return unit_add(&g, type, player, (Point){x, y}); }
static inline int settle_at(int player, int x, int y) { return unit_found(&g, put(U_SETTLER, player, x, y)); }
static inline void crowd(int city, int people)
{
    g.cities[city].trade = 1000;
    int buildings = g.cities[city].buildings | 1 << B_AQUEDUCT, links = g.cities[city].links;
    for (int i = 0; i < 1000 && g.cities[city].population < people; i++) {
        g.cities[city].food = 1000, g.cities[city].links = LINKS_MAX;       // room for them all, while they come
        g.cities[city].buildings = buildings | 1 << B_TEMPLE | 1 << B_WALLS | 1 << B_MONUMENT;
        city_take_turn(&g, city);
    }
    g.cities[city].buildings = buildings, g.cities[city].links = links;
    city_assign_workers(&g);
}

#endif
