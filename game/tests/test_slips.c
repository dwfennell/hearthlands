// What makes rivals easier: they judge worse on Gentle and Fair, and never get less.
#include "world.h"
#include "../src/rules/aim.h"
#include "../src/rules/ai_parts.h"

static void ready(void)
{
    world();
    settle_at(0, 6, 6);
    settle_at(1, 30, 30);
    g.players[0].human = 1;
    g.seed = 7;
}

static void a_rival_earns_what_a_person_would(void)
{
    ready();
    int city = settle_at(1, 20, 20);
    g.cities[city].production = 10;
    for (int w = 0; w < WORLDS; w++) for (int d = 0; d < 3; d++) {
        g.world = w, g.difficulty = d;
        int made[2], gold[2], science[2];
        for (int human = 0; human < 2; human++) {
            g.players[1].human = human;
            player_count_income(&g, 1);
            made[human] = city_production(&g, &g.cities[city]), gold[human] = g.players[1].gold_rate, science[human] = g.players[1].science_rate;
        }
        CHECK(made[0] == 10 && made[1] == 10 && gold[0] == gold[1] && science[0] == science[1]);
    }
}

static void slips(int player, int *off, int *forgot)
{
    *off = *forgot = 0;
    for (int i = 0; i < 1000; i++) {
        g.turn = i;
        *off += abs(ai_misjudges(&g, player, SLIP_ITEM, i % 9));
        *forgot += ai_forgets(&g, player, SLIP_GOLD, 0);
    }
}

static void easier_rivals_slip_more_and_hard_ones_never(void)
{
    int off[3], forgot[3], person, lapses;
    ready();
    for (int d = 0; d < 3; d++) {
        g.difficulty = d;
        slips(1, &off[d], &forgot[d]);
        slips(0, &person, &lapses);
        CHECK(!person && !lapses);              // automatic cities and workers of people do their best
    }
    CHECK_MSG(off[0] > off[1] && off[1] > 0 && !off[2], "%d %d %d", off[0], off[1], off[2]);
    CHECK_MSG(forgot[0] > forgot[1] && forgot[1] > 0 && !forgot[2], "%d %d %d", forgot[0], forgot[1], forgot[2]);
}

// The same game always goes the same way, but a slip in one thing says nothing of the others.
static void slips_can_be_repeated(void)
{
    ready();
    g.difficulty = 0, g.turn = 5;
    CHECK(ai_misjudges(&g, 1, SLIP_ITEM, 3) == ai_misjudges(&g, 1, SLIP_ITEM, 3));
    int same = 0;
    for (int i = 0; i < 100; i++) same += ai_misjudges(&g, 1, SLIP_ITEM, i) == ai_misjudges(&g, 1, SLIP_ITEM, i + 1);
    CHECK_MSG(same < 10, "%d", same);
}

// Nobody without cunning goes for a win of its own on Gentle.
static void gentle_rivals_have_no_plan_to_win(void)
{
    for (int d = 0; d < 3; d++) {
        ready();
        g.difficulty = d;
        int planned = 0;
        for (g.turn = 60; g.turn < 100; g.turn++) { aim_think(&g, 1); planned += g.players[1].aim != WAY_NONE; }
        CHECK_MSG(!d ? !planned : d == 1 ? planned > 0 && planned < 40 : planned == 40, "%d: %d turns", d, planned);
    }
}

int main(void)
{
    RUN(a_rival_earns_what_a_person_would); RUN(easier_rivals_slip_more_and_hard_ones_never); RUN(slips_can_be_repeated); RUN(gentle_rivals_have_no_plan_to_win);
    return FINISH();
}
