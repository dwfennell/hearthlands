#include "aim.h"

#include <string.h>
#include "ai.h"
#include "ai_parts.h"
#include "league.h"
#include "map.h"
#include "players.h"
#include "rules.h"
#include "space.h"

#define NEVER 300                   // turns, for what will not come

// What is left to learn before `player` knows this, itself included.
static int science_left(const Game *g, int player, const uint8_t *techs, int count)
{
    uint64_t needs = 0;
    int cost = 0;
    for (int i = 0; i < count; i++) if (!tech_known(g, player, techs[i])) needs |= 1ull << techs[i];
    for (uint64_t before = 0; before != needs;) {
        before = needs;
        for (int t = 0; t < TECHS; t++)
            for (int k = 0; k < 2 && needs >> t & 1; k++)
                if (TECHNOLOGIES[t].needs[k] != NO_TECH && !tech_known(g, player, TECHNOLOGIES[t].needs[k])) needs |= 1ull << TECHNOLOGIES[t].needs[k];
    }
    for (int t = 0; t < TECHS; t++) if (needs >> t & 1) cost += tech_cost(g, t);
    return cost;
}

static int turns_to(int left, int rate) { return !left ? 0 : rate <= 0 || left / rate > NEVER ? NEVER : left / rate; }

void aim_facts(const Game *g, int player, int16_t out[FACTS])
{
    static const uint8_t SHIP_TECHS[] = {K_ROCKETRY, K_COMPUTERS, K_MEDICINE}, TRADE_TECHS[] = {LEAGUE_TECH};
    int cities[MAX_PLAYERS] = {0}, made[MAX_PLAYERS] = {0};
    const Player_State *p = &g->players[player];
    memset(out, 0, FACTS * sizeof *out);
    for (int i = 0; i < g->city_count; i++) {
        int o = g->cities[i].owner;
        if (o < MAX_PLAYERS) cities[o]++, made[o] += g->cities[i].production;
    }
    int power = player_strength(g, player) + 10, techs = 0;
    for (int t = 0; t < TECHS; t++) techs += tech_known(g, player, t);
    out[FACT_TURN] = g->turn;
    out[FACT_WORLD] = g->world;
    out[FACT_LARGE] = g->size > MAP_SIZE;
    out[FACT_LAND] = p->land * 1000 / (g->land ? g->land : 1);
    out[FACT_CITIES] = cities[player];
    out[FACT_SCIENCE] = p->science_rate;
    out[FACT_GOLD] = p->gold_rate;
    out[FACT_MADE] = made[player];
    out[FACT_TECHS] = techs;
    out[FACT_SHIP_TURNS] = turns_to(science_left(g, player, SHIP_TECHS, 3), p->science_rate);
    out[FACT_LEAGUE_TURNS] = turns_to(science_left(g, player, TRADE_TECHS, 1), p->science_rate);
    out[FACT_OFFICES] = league_offices(g, player) * 100 / league_needed(g, player);
    out[FACT_CAPITALS] = player_capitals(g, player);
    out[FACT_PEOPLE] = p->nature % PEOPLES;
    out[FACT_POWER] = 1000;
    out[FACT_POWER_LEAST] = 1000;
    for (int o = 0; o < g->player_count; o++) {
        const Player_State *q = &g->players[o];
        if (o == player || !q->alive) continue;
        int land = q->land * 1000 / (g->land ? g->land : 1), ratio = power * 100 / (player_strength(g, o) + 10), known = 0;
        for (int t = 0; t < TECHS; t++) known += tech_known(g, o, t);
        if (ratio > 999) ratio = 999;
        out[FACT_ALIVE]++;
        out[FACT_WARS] += at_war(g, player, o);
        if (land > out[FACT_LAND_BEST]) out[FACT_LAND_BEST] = land;
        if (cities[o] > out[FACT_CITIES_BEST]) out[FACT_CITIES_BEST] = cities[o];
        if (made[o] > out[FACT_MADE_BEST]) out[FACT_MADE_BEST] = made[o];
        if (known > out[FACT_TECHS_BEST]) out[FACT_TECHS_BEST] = known;
        if (q->science_rate > out[FACT_SCIENCE_BEST]) out[FACT_SCIENCE_BEST] = q->science_rate;
        if (ratio < out[FACT_POWER]) out[FACT_POWER] = ratio;                   // against the strongest
        if (ratio > out[FACT_POWER_BEST]) out[FACT_POWER_BEST] = ratio;         // and the weakest
    }
}

// Turns each way would take from here, going on as now.
WinWay aim_pick(const Game *g, int player)
{
    int16_t f[FACTS];
    int turns[WAYS];
    aim_facts(g, player, f);
    int lead = PEOPLE[g->players[player].nature % PEOPLES].traits[0];
    int need = players_dominion(g) * 10 - f[FACT_LAND], pace = f[FACT_LAND] * 10 / (g->turn + 1) + 1;       // tenths of a thousandth each turn
    turns[WAY_NONE] = NEVER * 2;
    turns[WAY_LAND] = need <= 0 ? 0 : need * 10 / pace;
    turns[WAY_SPACE] = f[FACT_SHIP_TURNS] + (LAUNCH_COST + PART_COST) * 3 / (f[FACT_MADE] + 1) + SHIP_TURNS;
    turns[WAY_LEAGUE] = f[FACT_LEAGUE_TURNS] + (100 - (f[FACT_OFFICES] > 100 ? 100 : f[FACT_OFFICES])) * league_needed(g, player) * 3 / 100 + LEAGUE_TURNS + 10;
    turns[WAY_CONQUEST] = (g->player_count - f[FACT_CAPITALS]) * 1800 / (f[FACT_POWER] + 1);      // an army next to nothing gives 0
    // Practice matches: whoever sets its heart on these too early is eaten on the way.
    turns[WAY_SPACE] = turns[WAY_SPACE] * 3 / 2;
    turns[WAY_LEAGUE] = turns[WAY_LEAGUE] * 3 / 2;
    // What a people likes seems much nearer, so that they do not all want the same.
    static const uint8_t LIKES[] = {[FIERCE] = WAY_CONQUEST, [MERCHANT] = WAY_LEAGUE, [SCHOLARLY] = WAY_SPACE, [INDUSTRIOUS] = WAY_SPACE, [PIONEERING] = WAY_LAND, [STEADFAST] = WAY_LAND, [FERTILE] = WAY_LEAGUE, [DISCIPLINED] = WAY_CONQUEST};
    turns[LIKES[lead]] = turns[LIKES[lead]] / 3;
    int best = WAY_LAND;
    for (int a = WAY_LAND; a < WAYS; a++) if (turns[a] < turns[best]) best = a;
    return best;
}

void aim_think(Game *g, int player)
{
    Player_State *p = &g->players[player];
    p->aim %= WAYS;
    if (g->turn >= AIM_FROM && (!p->aim || (g->turn + player) % AIM_EVERY == 0)) p->aim = ai_forgets(g, player, SLIP_PLAN, 1) ? WAY_NONE : aim_pick(g, player);
}
