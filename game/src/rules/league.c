#include "league.h"

#include "players.h"

bool league_office(const Game *g, int player, int city) { return g->cities[city].offices >> player & 1; }

bool league_open(const Game *g, int player, int city)
{
    int host = g->cities[city].owner;
    return league_office(g, player, city) && host != player && host < g->player_count && g->players[player].relation[host] == PEACE;
}

int league_offices(const Game *g, int player)
{
    int n = 0;
    for (int i = 0; i < g->city_count; i++) n += league_open(g, player, i);
    return n;
}

int league_needed(const Game *g, int player)
{
    int foreign = 0;
    for (int i = 0; i < g->city_count; i++) foreign += g->cities[i].owner != player;
    int need = (foreign * LEAGUE_PERCENT + 99) / 100;
    return need > LEAGUE_LEAST ? need : LEAGUE_LEAST;
}

bool league_leads(const Game *g, int player)
{
    return g->players[player].alive && tech_known(g, player, LEAGUE_TECH) && league_offices(g, player) >= league_needed(g, player);
}

#define NEAR_OFFICES 60             // percent of the offices it needs, open or shut
bool league_near(const Game *g, int player)
{
    int offices = 0;
    if (!g->players[player].alive || g->players[player].league < LEAGUE_NEAR) return false;
    for (int i = 0; i < g->city_count; i++) offices += g->cities[i].owner != player && league_office(g, player, i);
    return offices * 100 >= league_needed(g, player) * NEAR_OFFICES;
}

int league_turns(const Game *g, int player) { return LEAGUE_TURNS - g->players[player].league; }

int league_income(const Game *g, int player)
{
    int gold = 0;
    for (int i = 0; i < g->city_count; i++) {
        if (!g->cities[i].offices) continue;
        if (g->cities[i].owner != player) gold += league_open(g, player, i) ? OFFICE_GOLD : 0;
        else for (int o = 0; o < g->player_count; o++) gold += league_open(g, o, i) ? OFFICE_HOST_GOLD : 0;
    }
    return gold;
}

bool league_welcome(Game *g, int player, int city)
{
    if (g->cities[city].owner == player || league_office(g, player, city)) return false;
    g->cities[city].offices |= 1 << player;
    return true;
}

static bool shut_by_war(const Game *g, int player)
{
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner != player && league_office(g, player, i) && !league_open(g, player, i)) return true;
    return false;
}

void league_take_turn(Game *g, int player)
{
    Player_State *p = &g->players[player];
    bool leads = league_leads(g, player);
    if (!leads && p->league && g->turn % LEAGUE_FADES == 0 && shut_by_war(g, player)) p->league--;
    if (!leads || p->league >= LEAGUE_TURNS) return;
    if (!p->league++) event_add(g, (Event){.kind = EVENT_LEAGUE, .who = player, .other = NOBODY});
}
