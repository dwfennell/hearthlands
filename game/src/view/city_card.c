#include "city_card.h"

#include <stdio.h>
#include <string.h>
#include "names.h"
#include "../rules/city.h"
#include "../rules/players.h"
#include "../rules/rules.h"

#include "say.h"

int city_held(const Game *g, int city, int after)
{
    for (int i = after + 1; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        const Tile *t = &g->tiles[u->at.y][u->at.x];
        if (u->active && u->owner == g->cities[city].owner && u->type != U_WORKER && (u->order == ORDER_FORTIFY || u->order == ORDER_SLEEP) && t->density && t->city == city) return i;
    }
    return -1;
}

// A full city: the first thing its people could do about it.
static void more_room(const Game *g, int city, char *out, int size)
{
    static const uint8_t ROOMY[] = {B_TEMPLE, B_MONUMENT, B_WALLS};
    const City *c = &g->cities[city];
    int cities = 0, learn = NO_TECH;
    if (city_limit(g, c) == LIMIT_WATER) {
        int tech = building_info(g, c->owner, B_AQUEDUCT)->tech;
        if (tech_known(g, c->owner, tech)) say_words(out, size, "Full: it needs an aqueduct");
        else say_words(out, size, "Full: learn %s", TECHNOLOGIES[tech].name);
        return;
    }
    for (int i = 0; i < 3; i++) {
        const BuildingInfo *b = building_info(g, c->owner, ROOMY[i]);
        if (city_has(c, ROOMY[i])) continue;
        if (tech_known(g, c->owner, b->tech)) { say_words(out, size, "Full. More room: %s", b->name); return; }
        if (learn == NO_TECH) learn = b->tech;
    }
    for (int i = 0; i < g->city_count; i++) cities += g->cities[i].owner == c->owner;
    if (city_links_used(c) < LINKS_MAX && cities > c->links + 1) say_words(out, size, "Full. More room: join cities");
    else if (learn != NO_TECH) say_words(out, size, "Full: learn %s", TECHNOLOGIES[learn].name);
    else say_words(out, size, "Full: as big as it can be");
}

void city_card(const Game *g, int city, CityCard *out)
{
    const City *c = &g->cities[city];
    int turns = city_turns_to_grow(g, c), buy = city_buy_cost(g, city), need = city_store_size(g, c), cost = city_item_cost(g, city, c->item);
    Point spot = city_spot(c);
    *out = (CityCard){.food = c->food, .production = city_production(g, c), .trade = c->trade, .stuck = true};
    out->grown = c->food_store >= need ? 100 : c->food_store * 100 / need;
    out->made = cost <= 0 ? 0 : c->build_store >= cost ? 100 : c->build_store * 100 / cost;
    SAY(out->name, "%s%s", player_capital(g, c->name / 16) == city ? "*" : "", city_name(g, city));
    SAY(out->size, "Size %d of %d", c->population, city_room(g, c));
    if (c->food < 0) SAY(out->growth, "Starving: it needs more food");
    else if (city_limit(g, c) != LIMIT_NONE) more_room(g, city, out->growth, sizeof out->growth);
    else if (!city_can_build_at(g, city, spot)) SAY(out->growth, "No land left for houses");
    else if (turns < 0) SAY(out->growth, "No food to spare");
    else {
        out->stuck = false;
        SAY(out->growth, "Size %d in %d turn%s", c->population + 1, turns ? turns : 1, turns > 1 ? "s" : "");
    }
    if (c->item == ITEM_NONE) SAY(out->making, "Nothing yet");
    else if (c->item == ITEM_WEALTH) SAY(out->making, "%s", item_name(g, c->owner, c->item));
    else {
        int left = city_turns_to_make(g, city, c->item);
        SAY(out->making, "%s in %d turn%s", item_name(g, c->owner, c->item), left, left == 1 ? "" : "s");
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
    if (c->item == ITEM_NONE) say_words(out, size, "Idle");
    else if (c->item == ITEM_WEALTH) say_words(out, size, "%s", item_name(g, c->owner, c->item));
    else if (c->item == ITEM_UNIT(U_SETTLER) && c->population < SETTLER_CITY_MIN && city_turns_to_make(g, city, c->item) == 1) say_words(out, size, "%s (size %d)", item_name(g, c->owner, c->item), SETTLER_CITY_MIN);
    else say_words(out, size, "%s (%d)", item_name(g, c->owner, c->item), city_turns_to_make(g, city, c->item));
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
