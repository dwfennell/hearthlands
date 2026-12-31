#include "../src/rules/ai_parts.h"
#include "../src/rules/aim.h"
#include "../src/rules/game.h"
#include "../src/rules/players.h"
#include "../src/rules/rules.h"
#include "check.h"

static Game g;

// Over many games the peoples go about it in ways that can be told apart.
static void peoples_have_their_own_ways(void)
{
    int first[PEOPLES] = {0}, wars[PEOPLES] = {0};
    for (int seed = 1; seed <= 72; seed++) {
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
    CHECK_MSG(first[ASHFOLK] * 5 > first[TIDEWARDENS] * 7, "raids come early: %d, %d", first[ASHFOLK], first[TIDEWARDENS]);
}

static void played_to(int turn)
{
    game_setup_with(&g, &(GameSetup){.seed = 5, .players = 4, .difficulty = 1, .people = {TIDEWARDENS, OAKHOLDERS, FROSTMERE, STONEKIN}});
    g.players[0].human = 0;
    while (g.turn < turn && !g.win_kind) game_end_turn(&g);
}

static void learn(int player, int tech)
{
    if (tech == NO_TECH || tech_known(&g, player, tech)) return;
    for (int i = 0; i < 2; i++) learn(player, TECHNOLOGIES[tech].needs[i]);
    if (tech < 32) g.players[player].techs |= 1u << tech; else g.players[player].late_techs |= 1u << (tech - 32);
}

// A rival goes for the win that is nearest.
static void a_plan_suits_the_position(void)
{
    played_to(AIM_FROM - 1);
    for (int p = 0; p < 4; p++) CHECK(!g.players[p].aim);
    played_to(AIM_FROM + 5);
    for (int p = 0; p < 4; p++) CHECK(g.players[p].aim > WAY_NONE && g.players[p].aim < WAYS);

    learn(1, K_ROCKETRY); learn(1, K_COMPUTERS); learn(1, K_MEDICINE);
    for (int i = 0; i < g.city_count; i++) if (g.cities[i].owner == 1) g.cities[i].production = 60;
    CHECK_MSG(aim_pick(&g, 1) == WAY_SPACE, "%d", aim_pick(&g, 1));

    played_to(AIM_FROM + 5);
    g.players[2].land = g.land * (players_dominion(&g) - 1) / 100;
    CHECK_MSG(aim_pick(&g, 2) == WAY_LAND, "%d", aim_pick(&g, 2));
}

// The others do not wait until someone has enough land.
static void alarm_grows_with_the_land(void)
{
    played_to(AIM_FROM + 5);
    int bar = g.land * players_dominion(&g) / 100, last = 0;
    g.players[2].land = bar * 80 / 100;
    CHECK(!ai_race_alarm(&g, 2));
    for (int part = 88; part <= 100; part += 4) {
        g.players[2].land = bar * part / 100 + (part == 100);
        CHECK_MSG(ai_race_alarm(&g, 2) > last, "%d%%: %d", part, ai_race_alarm(&g, 2));
        last = ai_race_alarm(&g, 2);
    }
    CHECK(last == SHIP_ALARM);
}

// It does not change its mind every turn, and nothing left to count is no trouble.
static void a_plan_lasts_and_survives_ruin(void)
{
    int changes = 0;
    played_to(AIM_FROM + 1);
    for (int t = 0; t < 40 && !g.win_kind; t++) {
        uint8_t was[4];
        for (int p = 0; p < 4; p++) was[p] = g.players[p].aim;
        game_end_turn(&g);
        for (int p = 0; p < 4; p++) changes += was[p] != g.players[p].aim;
    }
    CHECK_MSG(changes <= 4 * (40 / AIM_EVERY), "%d changes", changes);
    for (int i = 0; i < g.unit_count; i++) if (g.units[i].owner == 3) g.units[i].active = 0;
    g.players[3].science_rate = g.players[3].gold_rate = 0;
    g.players[3].land = 0;
    int way = aim_pick(&g, 3);
    CHECK(way > WAY_NONE && way < WAYS);
    int16_t facts[FACTS];
    aim_facts(&g, 3, facts);
    for (int i = 0; i < FACTS; i++) CHECK(facts[i] >= 0);
}

int main(void)
{
    RUN(a_plan_suits_the_position); RUN(alarm_grows_with_the_land); RUN(a_plan_lasts_and_survives_ruin);
    RUN(peoples_have_their_own_ways);
    return FINISH();
}
