#include "tips.h"

#include <stdio.h>
#include <string.h>
#include "city_card.h"
#include "settings.h"
#include "../rules/city.h"
#include "../rules/players.h"
#include "../rules/units.h"

#define BORDERS_TURN 5
#define WIN_TURN 15
#define GOLD_LOW 40

// A house that could go taller: until there is one, growing is no choice.
static bool could_go_up(const Game *g, int city)
{
    const City *c = &g->cities[city];
    for (int y = c->low.y; y <= c->high.y; y++)
        for (int x = c->low.x; x <= c->high.x; x++)
            if (g->tiles[y][x].density && city_can_build_at(g, city, (Point){x, y})) return true;
    return false;
}

static bool knows(const Game *g, bool war)
{
    for (int o = 0; o < g->player_count; o++)
        if (o != g->now && g->players[o].alive && g->players[g->now].relation[o] != UNMET && (!war || at_war(g, g->now, o))) return true;
    return false;
}

static bool full_city(const Game *g)
{
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == g->now && city_limit(g, &g->cities[i]) != LIMIT_NONE) return true;
    return false;
}

static bool cities_apart(const Game *g)
{
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == g->now && g->cities[i].links) return false;
    return player_cities(g, g->now) > 1;
}

static bool matters(const Player *p, const Game *g, Tip tip)
{
    const Player_State *me = &g->players[g->now];
    const Unit *u = p->selected >= 0 ? &g->units[p->selected] : NULL;
    bool map = p->screen == SCREEN_MAP, city = player_cities(g, g->now) > 0;
    switch (tip) {
    case TIP_FOUND: return map && u && u->type == U_SETTLER && !city;
    case TIP_MOVE: return map && u && u->moves && u->type != U_WORKER && city;
    case TIP_CITY: return p->screen == SCREEN_CITY;
    case TIP_GROW: return p->screen == SCREEN_CITY && could_go_up(g, p->city);
    case TIP_STUDY: return p->screen == SCREEN_RESEARCH;
    case TIP_WORK: return map && u && u->type == U_WORKER;
    case TIP_TURN: return player_asks(p);
    case TIP_BORDERS: return map && city && g->turn >= BORDERS_TURN;
    case TIP_FULL: return map && full_city(g);
    case TIP_JOIN: return map && cities_apart(g);
    case TIP_MET: return map && knows(g, false);
    case TIP_WAR: return map && knows(g, true);
    case TIP_GOLD: return map && me->gold_rate < 0 && me->gold < GOLD_LOW;
    case TIP_WIN: return map && g->turn >= WIN_TURN;
    case TIP_NONE: case TIPS: break;
    }
    return false;
}

Tip tip_due(const Player *p, const Game *g)
{
    if (!settings.hints || !g->players[g->now].human || !g->players[g->now].alive || g->win_kind != WIN_NONE) return TIP_NONE;
    for (Tip tip = TIP_NONE + 1; tip < TIPS; tip++) {
        if (tip >= TIP_BORDERS && p->taught == g->turn) break;
        if (!(settings.told[g->now] >> tip & 1) && matters(p, g, tip)) return tip;
    }
    return TIP_NONE;
}

void tip_told(Player *p, const Game *g, Tip tip)
{
    settings.told[g->now] |= 1u << tip;
    if (tip >= TIP_BORDERS) p->taught = g->turn;
}

void tips_start(void) { memset(settings.told, 0, sizeof settings.told); }

void tip_card(TipCard *card, Tip tip)
{
    static const struct { const char *title, *words; } SAYS[TIPS] = {
        [TIP_FOUND] = {"Your first city", "Settlers found cities, best by a river or the sea. Press A for their orders, then pick Found a city."},
        [TIP_MOVE] = {"On the move", "Push the stick where they should go. Each push adds a step.\nA goes, B takes a step back.\nZ waits, or digs soldiers in."},
        [TIP_CITY] = {"What a city makes", "Choose, then press A. The line it starts on is always a fair choice.\nWorkers build farms, and warriors keep the city safe."},
        [TIP_GROW] = {"Out or up?", "C picks where the next house goes.\nOut, at a plus: more land and trade. Best early on.\nUp, at an arrow: farms, rivers and resources beside it stay free."},
        [TIP_STUDY] = {"New ideas", "They bring units, buildings and wonders. Pick any, even far away: what it needs comes first."},
        [TIP_WORK] = {"Workers", "People work the land near their houses. Markers show where a farm or a mine would help. Stand on one and press A."},
        [TIP_TURN] = {"The next turn", "Nobody is left to ask, so R ends the turn. START ends it at any time."},
        [TIP_BORDERS] = {"Your borders", "They hold all the land your cities can reach. New cities and building out widen them. Enough land wins!"},
        [TIP_FULL] = {"A full city", "One of your cities has no room for more people. Open it: it says what would make some."},
        [TIP_JOIN] = {"Join your cities", "A road between two of them brings trade to both, and room for more people. Workers build roads."},
        [TIP_MET] = {"You have neighbors", "L opens the menu. Under Rivals you can make peace, give gifts or find allies. Settling too close sours them."},
        [TIP_WAR] = {"At war", "Point a soldier at an enemy to see the chances, then A attacks. Keep someone in each city: Z digs in."},
        [TIP_GOLD] = {"Gold runs low", "Soldiers and buildings cost gold. With none left, you lose some. L, Realm, Trade: turn more of it into gold."},
        [TIP_WIN] = {"How to win", "By land, by conquest, in space, by trade, or with the best score. Rivals can win too. More under L, Help."},
    };
    *card = (TipCard){0};
    snprintf(card->title, sizeof card->title, "%s", SAYS[tip].title);
    for (const char *rest = SAYS[tip].words; *rest;) {
        if (card->count == TIP_LINES) { card->cut = true; return; }
        int n = wrap_words(rest, TIP_WIDTH), end = strcspn(rest, "\n");
        if (end <= TIP_WIDTH) n = end;              // the line ends here anyway
        snprintf(card->lines[card->count++], sizeof card->lines[0], "%.*s", n, rest);
        rest += n + (rest[n] == ' ' || rest[n] == '\n');
    }
}
