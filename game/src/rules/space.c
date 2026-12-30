#include "space.h"

#include "city.h"
#include "players.h"

#define ALL_PARTS ((1 << SHIP_PARTS) - 1)

int space_city(const Game *g, int player)
{
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == player && city_has(&g->cities[i], B_LAUNCH)) return i;
    return -1;
}

Point space_spot(const Game *g, int city)
{
    int before = 0;
    for (int w = 0; w < WONDERS; w++) before += wonder_here(g, city, w);
    return city_street(g, city, before);
}

bool space_has(const Game *g, int player, int part) { return g->players[player].ship >> part & 1; }
int  space_count(const Game *g, int player) { return __builtin_popcount(g->players[player].ship); }
bool space_flying(const Game *g, int player) { return g->players[player].flight; }
int  space_turns(const Game *g, int player) { return g->players[player].flight ? g->players[player].flight - 1 : 0; }
bool space_arrived(const Game *g, int player) { return g->players[player].flight == 1; }

void space_built(Game *g, int player, int city)
{
    Point at = g->cities[city].center;
    for (int p = 0; p < g->player_count; p++) if (g->players[player].relation[p] != UNMET) g->tiles[at.y][at.x].seen |= 1 << p;
}

void space_add(Game *g, int player, int part)
{
    Player_State *p = &g->players[player];
    p->ship |= 1 << part;
    if (p->ship != ALL_PARTS || p->flight) return;
    p->flight = 1 + SHIP_TURNS;
    event_add(g, (Event){.kind = EVENT_LAUNCH, .who = player, .other = NOBODY});
}

void space_take_turn(Game *g, int player) { if (g->players[player].flight > 1) g->players[player].flight--; }

void space_lost(Game *g, int player)
{
    Player_State *p = &g->players[player];
    if (p->ship) event_add(g, (Event){.kind = EVENT_SHIP_LOST, .who = player, .other = NOBODY, .extra = p->flight > 0});
    p->ship = p->flight = 0;
}

bool space_made_elsewhere(const Game *g, int city, int item)
{
    for (int i = 0; i < g->city_count; i++) if (i != city && g->cities[i].owner == g->cities[city].owner && g->cities[i].item == item) return true;
    return false;
}
