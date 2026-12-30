#include "city_card.h"

#include <stdio.h>
#include <string.h>
#include "names.h"
#include "../rules/city.h"
#include "../rules/players.h"
#include "../rules/rules.h"

#define SAY(out, ...) snprintf(out, sizeof (out), __VA_ARGS__)

int city_held(const Game *g, int city, int after)
{
    for (int i = after + 1; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        const Tile *t = &g->tiles[u->at.y][u->at.x];
        if (u->active && u->owner == g->cities[city].owner && u->type != U_WORKER && (u->order == ORDER_FORTIFY || u->order == ORDER_SLEEP) && t->density && t->city == city) return i;
    }
    return -1;
}

void city_card(const Game *g, int city, CityCard *out)
{
    const City *c = &g->cities[city];
    int town = city_crafts(g, city), turns = city_turns_to_grow(c), buy = city_buy_cost(g, city), need = city_store_size(c->population);
    Point spot = city_spot(c);
    bool room = city_can_build_at(g, city, spot);
    CityLimit limit = city_limit(g, c);
    *out = (CityCard){.food = c->food, .production = city_production(g, c), .trade = c->trade, .stuck = true};
    out->grown = c->food_store >= need ? 100 : c->food_store * 100 / need;
    SAY(out->name, "%s%s", player_capital(g, c->owner) == city ? "*" : "", city_name(g, city));
    SAY(out->size, "Size %d", c->population);
    SAY(out->people, "Size %d of %d: %d on the land, %d in town", c->population, city_content_limit(g, c), c->population - town, town);
    if (c->food < 0) SAY(out->growth, "Starving: it needs more food");
    else if (limit == LIMIT_WATER) SAY(out->growth, "Full: it needs an aqueduct");
    else if (limit == LIMIT_CONTENT) SAY(out->growth, "Unrest: a temple or more trade helps");
    else if (!room) SAY(out->growth, "No room to build");
    else if (turns < 0) SAY(out->growth, "Not growing: no food to spare");
    else {
        out->stuck = false;
        SAY(out->growth, "Next: %s in %d turn%s. %s", g->tiles[spot.y][spot.x].density ? "taller houses" : "new houses", turns ? turns : 1, turns > 1 ? "s" : "",
            c->tall ? "Building up" : "Spreading out");
    }
    const char *mode = c->automatic ? "on" : "off";
    if (city_held(g, city, -1) >= 0) {
        if (buy) SAY(out->buttons, "A:make  R:buy (%d)  Z:auto %s  L:wake units", buy, mode);
        else SAY(out->buttons, "A:make  Z:auto %s  L:wake units  B:back", mode);
    }
    else if (buy) SAY(out->buttons, "A:make  R:buy (%d gold)  Z:auto %s  B:back", buy, mode);
    else SAY(out->buttons, "A:make  Z:auto %s  B:back", mode);
}

bool city_work(const Game *g, int city, char *out, int size)
{
    const City *c = &g->cities[city];
    if (c->owner != g->now || g->players[g->now].hide_work) return false;
    if (c->item == ITEM_NONE) snprintf(out, size, "Idle");
    else if (c->item == ITEM_WEALTH) snprintf(out, size, "%s", item_name(c->item));
    else if (c->item == ITEM_UNIT(U_SETTLER) && c->population < SETTLER_CITY_MIN && city_turns_to_make(g, city, c->item) == 1) snprintf(out, size, "%s (size %d)", item_name(c->item), SETTLER_CITY_MIN);
    else snprintf(out, size, "%s (%d)", item_name(c->item), city_turns_to_make(g, city, c->item));
    return true;
}

int wrap_words(const char *words, int width)
{
    int length = strlen(words);
    if (length <= width) return length;
    int at = width;
    while (at > 0 && words[at] != ' ') at--;
    return at ? at : width;
}
