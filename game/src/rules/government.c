#include "government.h"

#include "players.h"

const GovernmentInfo GOVERNMENT[GOVERNMENTS] = GOVERNMENT_TABLE;

bool government_unrest(const Game *g, int player) 
{
    return g->players[player].changing && wonder_holder(g, W_HALL) != player;
}

int government_unrest_turns(const Game *g, int player) { return government_unrest(g, player) ? g->players[player].changing : 0; }

int government_of(const Game *g, int player)
{
    return government_unrest(g, player) ? GOV_CHIEFDOM : g->players[player].government % GOVERNMENTS;
}

static bool no_bad_side(const Game *g, int player) { return wonder_holder(g, W_CHARTER) == player; }

int government_percent(const Game *g, int player, Effect e)
{
    int percent = GOVERNMENT[government_of(g, player)].percent[e];
    return percent < 0 && no_bad_side(g, player) ? 0 : percent;
}

int government_free_units(const Game *g, int player)
{
    int units = GOVERNMENT[government_of(g, player)].free_units;
    if (units < FREE_UNITS && no_bad_side(g, player)) units = FREE_UNITS;
    return units + (wonder_holder(g, W_ARMORY) == player ? ARMORY_UNITS : 0);
}

bool government_can_change(const Game *g, int player, int to)
{
    const Player_State *p = &g->players[player];
    return to > GOV_CHIEFDOM && to < GOVERNMENTS && !p->changing && to != p->government && tech_known(g, player, GOVERNMENT[to].tech);
}

bool government_change(Game *g, int player, int to)
{
    if (!government_can_change(g, player, to)) return false;
    g->players[player].becoming = to;
    g->players[player].changing = wonder_holder(g, W_HALL) == player ? 1 : UNREST_TURNS;      // never two in one turn
    return true;
}

void government_take_turn(Game *g, int player)
{
    Player_State *p = &g->players[player];
    if (!p->changing || --p->changing) return;
    p->government = p->becoming;
    event_add(g, (Event){.kind = EVENT_GOVERNMENT, .who = player, .other = NOBODY, .what = p->government});
}
