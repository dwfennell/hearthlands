// The bars for winning, where they are and who is over them.
#include "world.h"
#include "../src/rules/ties.h"

static void every_world_has_its_own_land_bar(void)
{
    static const uint8_t PERCENT[WORLDS][2] = DOMINION_TABLE;
    world();
    for (int w = 0; w < WORLDS; w++)
        for (int large = 0; large < 2; large++) {
            g.world = w, g.size = large ? MAP_LARGE : 0;
            CHECK(players_dominion(&g) == PERCENT[w][large]);
            g.land = 1000;
            g.players[0].land = PERCENT[w][large] * 10 - 1;
            CHECK(!dominion_holds(&g, 0));
            g.players[0].land++;
            CHECK(dominion_holds(&g, 0));
        }
    CHECK(PERCENT[0][0] != PERCENT[0][1]);          // or the test above says nothing about size
}

static void the_last_turn_goes_to_the_highest_score(void)
{
    for (int best = 0; best < 2; best++) {
        world();
        settle_at(0, 10, 10), settle_at(1, 30, 30);
        g.players[best].score = 200, g.players[!best].score = 100;
        g.turn = LAST_TURN - 1;
        players_check_win(&g);
        CHECK(g.win_kind == WIN_NONE);
        g.turn = LAST_TURN;
        players_check_win(&g);
        CHECK(g.win_kind == WIN_SCORE && g.winner == best);
    }
}

// Rivals worry before the bar is reached, not only once it is.
static void a_people_near_the_land_bar_is_feared(void)
{
    world();
    settle_at(0, 10, 10), settle_at(1, 30, 30);
    g.land = 1000;
    int near = players_dominion(&g) * 4 / 5 * 10;
    g.players[0].land = near - 1;
    int before = ties_feeling(&g, 1, 0);
    g.players[0].land = near;
    CHECK_MSG(ties_feeling(&g, 1, 0) < before, "%d, before %d", ties_feeling(&g, 1, 0), before);
}

// A gap in the houses counts with three sides taken, not with two.
static void three_sides_close_a_gap(void)
{
    world();
    int c = settle_at(0, 10, 10);
    const int at[4][2] = {{31, 30}, {29, 30}, {30, 31}, {30, 29}};
    for (int sides = 1; sides <= 4; sides++) {
        g.tiles[at[sides - 1][1]][at[sides - 1][0]].city = c;
        CHECK_MSG(land_holder(&g, 30, 30) == (sides >= 3 ? 0 : NOBODY), "%d sides", sides);
    }
}

int main(void)
{
    RUN(every_world_has_its_own_land_bar); RUN(the_last_turn_goes_to_the_highest_score);
    RUN(a_people_near_the_land_bar_is_feared); RUN(three_sides_close_a_gap);
    return FINISH();
}
