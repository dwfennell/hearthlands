// What tells one people from another when rivals play them: their land, their armies and how they treat others.
#include "world.h"

// What the workers of these people have made of a meadow with a city in it.
static void till(int people, bool human, int *farms, int *posts)
{
    world();
    g.players[0].human = human, g.players[0].nature = people;
    int city = settle_at(0, 20, 20), team = put(U_WORKER, 0, 20, 20);
    crowd(city, 16);
    g.cities[city].buildings |= 1 << B_TEMPLE | 1 << B_WALLS | 1 << B_MONUMENT;       // with room for more
    g.cities[city].food = 4;
    *farms = *posts = 0;
    for (int i = 0; i < 60; i++) {
        g.units[team].moves = 2;
        ai_worker(&g, team);
        Unit *u = &g.units[team];
        if (u->order != ORDER_IMPROVE && u->order != ORDER_POST) continue;
        Tile *t = &g.tiles[u->at.y][u->at.x];
        t->improved = 1, t->post = u->order == ORDER_POST;
        *farms += !t->post, *posts += t->post;
        u->order = ORDER_NONE;
    }
}

static void each_people_uses_its_land_in_its_own_way(void)
{
    int farms[2], posts[2];
    till(REEDFOLK, false, &farms[0], &posts[0]);
    till(LAMPWRIGHTS, false, &farms[1], &posts[1]);             // traders by their second trait
    CHECK_MSG(farms[0] > posts[0] && posts[1] > farms[1], "growers %d farms and %d posts, traders %d and %d", farms[0], posts[0], farms[1], posts[1]);
    till(REEDFOLK, true, &farms[0], &posts[0]);
    till(LAMPWRIGHTS, true, &farms[1], &posts[1]);
    CHECK_MSG(farms[0] == farms[1] && posts[0] == posts[1], "the workers of people have no such habits: %d and %d", farms[0], farms[1]);
}

// Strangers far off are enough for them, and the fields can wait.
static void the_steadfast_build_forts_first(void)
{
    for (int kind = 0; kind < 2; kind++) {
        world();
        g.turn = 40;
        g.players[1].nature = kind ? BRASSHAVEN : DUSKMARCH;        // steadfast by their second trait
        g.players[1].techs = 1u << FORT_TECH;
        g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
        settle_at(0, 20, 38);
        int city = settle_at(1, 20, 18), forts = 0;
        put(U_WORKER, 1, 20, 18);
        crowd(city, 6);
        unit_reveal(&g, 1, (Point){20, 28}, 20);
        for (int i = 0; i < 30; i++) game_end_turn(&g);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) forts += g.tiles[y][x].fort;
        CHECK_MSG(kind ? forts : !forts, "people %d: %d forts", kind, forts);
    }
}

int main(void)
{
    RUN(the_steadfast_build_forts_first);
    RUN(each_people_uses_its_land_in_its_own_way);
    return FINISH();
}
