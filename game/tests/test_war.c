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

// Player 1 with an army of four at `x`, before a city of player 0 at 30,20 held by one of that kind.
static int army_before(int x, int guard)
{
    world();
    settle_at(1, 14, 20);
    int foe = settle_at(0, 30, 20);
    crowd(foe, 6);
    unit_order(&g, put(guard, 0, 30, 20), ORDER_FORTIFY);
    for (int i = 0; i < 2; i++) put(U_SWORDSMAN, 1, x, 19 + i);
    for (int i = 0; i < 2; i++) put(U_CATAPULT, 1, x, 21 + i);
    unit_reveal(&g, 1, (Point){30, 20}, 4);
    units_see(&g);
    unit_reveal(&g, 1, (Point){30, 20}, 4);
    ai.player = 1;
    ai_look_at_lands(&g);
    memset(ai.post, NO_CITY, sizeof ai.post);
    return foe;
}

static void the_look_ahead_makes_sense(void)
{
    int here = ai_ahead(&g, army_before(28, U_WARRIOR)), far = ai_ahead(&g, army_before(20, U_WARRIOR));
    CHECK_MSG(here == 1, "from beside it: %d", here);
    CHECK_MSG(far > 3, "from afar: %d", far);
    int foe = army_before(28, U_RIFLEMAN), hard = ai_ahead(&g, foe);
    CHECK_MSG(hard > here, "against rifles: %d", hard);
    for (int i = 0; i < 2; i++) g.units[g.unit_count - 1 - i].active = false;           // without the engines
    CHECK(!ai_ahead(&g, foe));
    // Others who come to its help make it take longer, or fail.
    foe = army_before(28, U_PIKEMAN);
    int alone = ai_ahead(&g, foe);
    for (int i = 0; i < 4; i++) put(U_SPEARMAN, 0, 32, 18 + i);
    int helped = ai_ahead(&g, foe);
    CHECK_MSG(alone && (!helped || helped > alone), "alone %d, helped %d", alone, helped);
    // Nobody sees those.
    for (int y = 0; y < map_size; y++) for (int x = 32; x < map_size; x++) g.tiles[y][x].visible = 0;
    CHECK(ai_ahead(&g, foe) == alone);
    // Nor what has become of a city out of sight.
    foe = army_before(28, U_WARRIOR);
    for (int i = 0; i < g.unit_count; i++) if (g.units[i].type == U_SWORDSMAN) g.units[i].type = U_WARRIOR;
    g.cities[foe].buildings |= 1ull << B_WALLS;
    Point c = g.cities[foe].center;
    g.tiles[c.y][c.x].visible = 0;
    int whole = ai_ahead(&g, foe);
    g.cities[foe].damage = HEALTH - 1;
    int hurt = ai_ahead(&g, foe);
    CHECK_MSG(hurt == whole, "%d, and %d when it is damaged", whole, hurt);
}

// Soldiers who are nearer the city than the place where they gather go at once, when it would fall to them.
static void it_marches_when_that_is_enough(void)
{
    for (int strong = 0; strong < 2; strong++) {
        int foe = army_before(24, strong ? U_RIFLEMAN : U_SPEARMAN);
        if (strong) for (int i = 0; i < 2; i++) g.units[g.unit_count - 1 - i].active = false;       // and no engines
        one_turn(g.cities[foe].center);
        CHECK_MSG((g.players[1].marching == 0) == strong, "strong %d, marching %d", strong, g.players[1].marching);
    }
}

int main(void)
{
    RUN(quiet_cities_send_their_guards);
    RUN(somebody_walks_into_an_open_city);
    RUN(an_army_finishes_what_is_before_it);
    RUN(the_look_ahead_makes_sense);
    RUN(it_marches_when_that_is_enough);
    return FINISH();
}
