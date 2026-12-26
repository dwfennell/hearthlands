#include "great.h"

#include "city.h"
#include "players.h"
#include "rules.h"
#include "units.h"

int great_renown(const Game *g, int player)
{
    static const uint8_t CULTURE[] = {B_TEMPLE, B_MONUMENT, B_LIBRARY, B_UNIVERSITY};
    int total = 0;
    for (int i = 0; i < g->city_count; i++)
        for (unsigned b = 0; b < sizeof CULTURE && g->cities[i].owner == player; b++) total += city_has(&g->cities[i], CULTURE[b]);
    for (int w = 0; w < WONDERS; w++) if (wonder_holder(g, w) == player) total += WONDER_RENOWN;
    return total * (100 + (wonder_holder(g, W_THEATER) == player ? THEATER_PERCENT : 0)) / 100;
}

int great_needed(const Game *g, int player) { return GREAT_FIRST + GREAT_STEP * g->players[player].greats; }

// Later ones do more, as everything costs more.
int great_amount(const Game *g, GreatUse use)
{
    static const uint8_t TIMES[] = {[GREAT_STUDY] = GREAT_SCIENCE, [GREAT_BUILD] = 1, [GREAT_TRADE] = 1};
    return (GREAT_BASE + GREAT_GROWTH * g->turn) * TIMES[use];
}

bool great_can(const Game *g, int unit, GreatUse use)
{
    const Unit *u = &g->units[unit];
    const Tile *t = &g->tiles[u->at.y][u->at.x];
    if (!u->active || u->type != U_GREAT || !t->density || g->cities[t->city].owner != u->owner) return false;
    int item = g->cities[t->city].item;
    if (use == GREAT_STUDY) return g->players[u->owner].researching < TECHS;
    return use == GREAT_TRADE || (item != ITEM_NONE && item != ITEM_WEALTH && item != ITEM_BUILDING(B_EXHIBITION));       // nobody wins in one stroke
}

void great_use(Game *g, int unit, GreatUse use)
{
    if (!great_can(g, unit, use)) return;
    Unit *u = &g->units[unit];
    Player_State *p = &g->players[u->owner];
    City *c = &g->cities[g->tiles[u->at.y][u->at.x].city];
    if (use == GREAT_STUDY) p->science += great_amount(g, use);
    if (use == GREAT_BUILD) c->build_store += great_amount(g, use);
    if (use == GREAT_TRADE) p->gold += great_amount(g, use);
    u->active = false;
}

void great_take_turn(Game *g, int player)
{
    Player_State *p = &g->players[player];
    int city = -1, renown = p->renown + great_renown(g, player), needed = great_needed(g, player);
    p->renown = renown > 9999 ? 9999 : renown;
    if (renown < needed) return;
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == player && (city < 0 || g->cities[i].production > g->cities[city].production)) city = i;
    if (city < 0 || !city_send_out(g, city, U_GREAT)) return;       // next turn, then
    p->renown = renown - needed;
    p->greats++;
    event_add(g, (Event){.kind = EVENT_GREAT, .who = player, .other = NOBODY, .what = city, .at = g->cities[city].center});
}
