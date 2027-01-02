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

int main(void)
{
    RUN(each_people_uses_its_land_in_its_own_way);
    return FINISH();
}
