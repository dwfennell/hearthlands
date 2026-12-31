// How rivals fight a war over several turns: who marches, who stays, and where to.
#include "world.h"
#include "../src/rules/ai_parts.h"

// A turn of player 1, who sees what is going on around that place.
static void one_turn(Point watched)
{
    units_see(&g);
    unit_reveal(&g, 1, watched, 3);
    for (ai_start(&g, 1); ai_step(&g);) {}
    units_refresh(&g);
}

// A city that no stranger is near needs nobody in it during a war, but the one at the border does.
static void quiet_cities_send_their_guards(void)
{
    for (int war = 0; war < 2; war++) {
        world();
        settle_at(1, 24, 20);
        settle_at(1, 8, 20);
        int foe = settle_at(0, 34, 20);
        unit_order(&g, put(U_PIKEMAN, 0, 34, 20), ORDER_FORTIFY);
        int front = put(U_SWORDSMAN, 1, 24, 20), rear = put(U_SWORDSMAN, 1, 8, 20);
        g.players[0].relation[1] = g.players[1].relation[0] = war ? WAR : PEACE;
        for (int turn = 0; turn < 4; turn++) one_turn(g.cities[foe].center);
        CHECK_MSG(g.units[front].at.x == 24, "the guard at the border is at %d", g.units[front].at.x);
        CHECK_MSG((g.units[rear].at.x > 12) == war, "war %d: the guard at home is at %d", war, g.units[rear].at.x);
    }
}

// Engines can empty a city but not take it, so whoever is near goes in, even from guard at home.
static void somebody_walks_into_an_open_city(void)
{
    world();
    settle_at(1, 14, 20);
    int foe = settle_at(0, 20, 20);
    settle_at(0, 34, 34);
    crowd(foe, 6);
    g.cities[foe].damage = HEALTH - 1;
    put(U_SWORDSMAN, 1, 14, 20);
    put(U_CATAPULT, 1, 18, 20);
    for (int turn = 0; turn < 4 && g.cities[foe].owner == 0; turn++) one_turn(g.cities[foe].center);
    CHECK(g.cities[foe].owner == 1);
}

// Of two cities that are alike, it goes on with the one where its army stands, though the other is a little nearer home.
static void an_army_finishes_what_is_before_it(void)
{
    world();
    settle_at(1, 20, 20);
    settle_at(0, 42, 42);                   // their capital, which would count for more
    int near = settle_at(0, 20, 30), before = settle_at(0, 32, 20);
    for (int i = 0; i < 5; i++) put(U_SWORDSMAN, 1, 29, 18 + i);
    unit_reveal(&g, 1, g.cities[near].center, 2);
    one_turn(g.cities[before].center);
    CHECK_MSG(g.cities[before].owner == 1 || g.players[1].target_city == before, "it wants %d", g.players[1].target_city);
}

int main(void)
{
    RUN(quiet_cities_send_their_guards);
    RUN(somebody_walks_into_an_open_city);
    RUN(an_army_finishes_what_is_before_it);
    return FINISH();
}
