#include "city_card.h"

#include <stdio.h>
#include <string.h>
#include "names.h"
#include "../rules/city.h"
#include "../rules/players.h"

#define SAY(out, ...) snprintf(out, sizeof (out), __VA_ARGS__)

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
    SAY(out->people, "People %d of %d: %d on the land, %d in town", c->population, city_content_limit(g, c), c->population - town, town);
    if (c->food < 0) SAY(out->growth, "Starving: it needs more food");
    else if (limit == LIMIT_WATER) SAY(out->growth, "Full: it needs an aqueduct");
    else if (limit == LIMIT_CONTENT) SAY(out->growth, "Unrest: a temple or more trade helps");
    else if (!room) SAY(out->growth, "No room to build");
    else if (turns < 0) SAY(out->growth, "Not growing: no food to spare");
    else {
        out->stuck = false;
        const char *early = c->tall && !city_can_rise(g, city) ? "No house can go up yet. " : "";     // so that Up does not seem broken
        SAY(out->growth, "%s%s in %d turn%s", early, g->tiles[spot.y][spot.x].density ? "Taller houses" : "New houses", turns ? turns : 1, turns > 1 ? "s" : "");
    }
    if (buy) SAY(out->buttons, "A:make  R:buy (%d gold)  Z:auto %s  B:back", buy, c->automatic ? "on" : "off");
    else SAY(out->buttons, "A:make  Z:auto %s  B:back", c->automatic ? "on" : "off");
}

int wrap_words(const char *words, int width)
{
    int length = strlen(words);
    if (length <= width) return length;
    int at = width;
    while (at > 0 && words[at] != ' ') at--;
    return at ? at : width;
}
