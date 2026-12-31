// Several soldiers against one place, see battle.h.
#include "world.h"
#include "../src/rules/battle.h"

static Game start;

// How often player 1 holds the first city after one turn, in so many tries with different luck.
static int takes(int tries)
{
    int taken = 0;
    start = g;
    for (int i = 0; i < tries; i++) {
        g = start;
        g.rng = 1000 + i * 77;
        ai_start(&g, 1);
        while (ai_step(&g)) { }
        taken += g.cities[0].owner == 1;
    }
    g = start;
    return taken;
}

// What battle_next hopes for is what comes of it on average, when real fights follow its advice.
static void hopes_come_true(void)
{
    world();
    settle_at(0, 20, 20);
    settle_at(1, 32, 32);                   // or it would be out of the game with its first loss
    crowd(0, 6);
    int guard = put(U_SPEARMAN, 0, 20, 20), who[4];
    g.units[guard].order = ORDER_FORTIFY;
    who[0] = put(U_CATAPULT, 1, 18, 20);
    who[1] = put(U_SWORDSMAN, 1, 19, 19);
    who[2] = put(U_HORSEMAN, 1, 21, 21);
    who[3] = put(U_SWORDSMAN, 1, 19, 21);
    g.units[who[3]].damage = 3;
    units_see(&g);
    const int prize = 200, tries = 4000;
    start = g;
    int hoped = 0;
    double sum = 0;
    for (int i = 0; i < tries; i++) {
        g = start;
        g.rng = 5 + i * 131;
        battle_begin(&g, (Point){20, 20}, prize, 100);
        for (int n = 0; n < 4; n++) CHECK(battle_join(&g, who[n]));
        for (int unit, first = 1; (unit = battle_next(&g)) >= 0; first = 0) {
            if (first) hoped = battle_worth();
            CHECK(combat_attack(&g, unit, (Point){20, 20}) != FIGHT_NONE);
        }
        bool fell = !g.units[guard].active;
        int cost = UNITS[U_SPEARMAN].cost;
        sum += fell ? cost : (double)cost * g.units[guard].damage * HURT_WORTH / (100 * HEALTH);
        if (g.cities[0].owner == 1) sum += prize;
        else if (fell) sum += (double)prize * g.cities[0].damage * TOWN_WORTH / (100 * HEALTH);
        for (int n = 0; n < 4; n++) {
            const Unit *u = &g.units[who[n]];
            double loss = UNITS[start.units[who[n]].type].cost;
            sum -= !u->active ? loss : loss * (u->damage - start.units[who[n]].damage) * HURT_WORTH / (100 * HEALTH);
        }
    }
    CHECK_MSG(hoped > 0 && sum / tries > hoped * 0.94 - 2 && sum / tries < hoped * 1.06 + 2, "hoped for %d, got %.1f", hoped, sum / tries);
}

static void thinking_changes_nothing(void)
{
    world();
    settle_at(0, 20, 20);
    put(U_SPEARMAN, 0, 20, 20);
    int one = put(U_CATAPULT, 1, 18, 20), two = put(U_SWORDSMAN, 1, 19, 19);
    units_see(&g);
    start = g;
    battle_begin(&g, (Point){20, 20}, 100, 60);
    battle_join(&g, two);
    battle_join(&g, one);
    CHECK(battle_next(&g) == one);          // the engine first
    CHECK(!memcmp(&g, &start, sizeof g));
}

// Whoever cannot get there is left out, so the asking always comes to an end.
static void nobody_is_asked_twice(void)
{
    world();
    settle_at(0, 20, 20);
    settle_at(1, 32, 32);
    put(U_WARRIOR, 0, 20, 20);
    for (int i = 0; i < FIGHTERS + 2; i++) put(U_KNIGHT, 1, 10 + i, 10);
    units_see(&g);
    battle_begin(&g, (Point){20, 20}, 100, 60);
    int joined = 0, asked = 0;
    for (int i = 0; i < g.unit_count; i++) if (g.units[i].type == U_KNIGHT) joined += battle_join(&g, i);
    CHECK(joined == FIGHTERS && battle_size() == FIGHTERS);
    for (int unit; (unit = battle_next(&g)) >= 0 && asked <= FIGHTERS; asked++) battle_leave(unit);
    CHECK_MSG(asked == FIGHTERS, "asked %d times", asked);
}

// One is enough to finish the guard. The strong one should be kept for the city behind it.
static void the_strong_one_is_kept_for_the_city(void)
{
    world();
    settle_at(0, 20, 20);
    settle_at(1, 32, 32);
    crowd(0, 12);
    g.players[0].techs |= 1u << K_BRONZE | 1u << K_FEUDALISM;       // whose people are well armed
    int guard = put(U_SPEARMAN, 0, 20, 20);
    g.units[guard].damage = 8;
    put(U_SWORDSMAN, 1, 19, 19);
    put(U_WARRIOR, 1, 21, 21);
    units_see(&g);
    int taken = takes(100);
    CHECK_MSG(taken >= 45, "took it %d times in 100", taken);
}

// Two riders within reach of an enemy go for it, though neither stands beside it yet.
static void they_step_up_to_an_enemy_together(void)
{
    world();
    settle_at(1, 20, 20);
    put(U_SPEARMAN, 1, 20, 20);
    put(U_SPEARMAN, 1, 21, 21);             // the guards
    int foe = put(U_ARCHER, 0, 20, 17);
    put(U_HORSEMAN, 1, 20, 19);
    put(U_HORSEMAN, 1, 21, 19);
    units_see(&g);
    int beaten = 0;
    start = g;
    for (int i = 0; i < 20; i++) {
        g = start;
        g.rng = 1000 + i * 77;
        ai_start(&g, 1);
        while (ai_step(&g)) { }
        beaten += !g.units[foe].active;
    }
    CHECK_MSG(beaten >= 15, "beat it %d times in 20", beaten);
}

int main(void)
{
    RUN(hopes_come_true);
    RUN(thinking_changes_nothing);
    RUN(nobody_is_asked_twice);
    RUN(the_strong_one_is_kept_for_the_city);
    RUN(they_step_up_to_an_enemy_together);
    return FINISH();
}
