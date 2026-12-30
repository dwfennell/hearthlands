#include "../src/rules/game.h"
#include "../src/rules/rules.h"
#include "check.h"

static Game g;

// Over many games the peoples go about it in ways that can be told apart.
static void peoples_have_their_own_ways(void)
{
    int first[PEOPLES] = {0}, wars[PEOPLES] = {0};
    for (int seed = 1; seed <= 36; seed++) {
        game_setup_with(&g, &(GameSetup){.seed = seed, .players = 4, .difficulty = 1, .people = {ASHFOLK, TIDEWARDENS, OAKHOLDERS, FROSTMERE}});
        g.players[0].human = 0;
        bool fought[4] = {false};
        while (g.turn < 90 && !g.win_kind) {
            game_end_turn(&g);
            for (int i = 0; i < g.event_count; i++) {
                const Event *e = &g.events[i];
                if (e->kind != EVENT_WAR || e->who > 3 || e->extra) continue;       // extra: only standing by an ally
                wars[g.players[e->who].nature]++;
                if (!fought[e->who]) first[g.players[e->who].nature] += 90 - g.turn;
                fought[e->who] = true;
            }
        }
    }
    CHECK_MSG(wars[ASHFOLK] > wars[TIDEWARDENS] && wars[ASHFOLK] > wars[FROSTMERE], "wars: Ashfolk %d, Tidewardens %d, Frostmere %d", wars[ASHFOLK], wars[TIDEWARDENS], wars[FROSTMERE]);
    CHECK_MSG(first[ASHFOLK] * 2 > first[TIDEWARDENS] * 3, "raids come early: %d, %d", first[ASHFOLK], first[TIDEWARDENS]);
}

int main(void)
{
    RUN(peoples_have_their_own_ways);
    return FINISH();
}
