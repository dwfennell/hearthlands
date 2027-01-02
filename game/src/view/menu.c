#include "world_map.h"
#include "menu.h"

#include <stdarg.h>
#include <stdio.h>
#include "names.h"
#include "settings.h"
#include "../rules/ai.h"
#include "../rules/city.h"
#include "../rules/government.h"
#include "../rules/great.h"
#include "../rules/combat.h"
#include "../rules/caravan.h"
#include "../rules/path.h"
#include "../rules/players.h"
#include "help.h"
#include "land.h"
#include "rival_card.h"
#include "../rules/league.h"
#include "tree.h"
#include "../rules/rules.h"
#include "../rules/space.h"
#include "../rules/ties.h"
#include "../rules/units.h"
#include "unit_card.h"

#include "say.h"

void menu_clear(Menu *m, const char *title)
{
    m->count = m->column = m->chart = 0;
    m->info[0][0] = m->info[1][0] = m->about[0][0] = m->about[1][0] = m->about[2][0] = m->about[3][0] = m->note[0] = m->foot[0] = 0;
    SAY(m->title, "%s", title);
}

void menu_add(Menu *m, int value, bool on, const char *format, ...)
{
    if (m->count == MENU_LINES) return;
    MenuLine *line = &m->lines[m->count++];
    line->value = value;
    line->on = on;
    va_list args;
    va_start(args, format);
    say_list(line->text, sizeof line->text, format, args);
    va_end(args);
}

// Keeps the choice on the list and in view.
void menu_move(Menu *m, int by)
{
    if (!m->count) { m->at = m->top = 0; return; }
    m->at += by;
    if (by && m->at < 0) m->at = m->count - 1;
    if (by && m->at >= m->count) m->at = 0;
    if (m->at >= m->count) m->at = m->count - 1;
    if (m->at < m->top) m->top = m->at;
    if (m->at >= m->top + MENU_ROWS) m->top = m->at - MENU_ROWS + 1;
}

int menu_value(const Menu *m) { return m->at < m->count && m->lines[m->at].on ? m->lines[m->at].value : -1; }

// --- Orders ---

Point action_target(const Game *g, int unit, int action)
{
    int n = action - DO_ATTACK;
    return (Point){g->units[unit].at.x + n % 5 - 2, g->units[unit].at.y + n / 5 - 2};
}

static void add_attacks(Menu *m, const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    for (int n = 0; n < 25; n++) {
        Point at = action_target(g, unit, DO_ATTACK + n);
        if (!combat_can_attack(g, unit, at)) continue;
        int soldier = unit_soldier_at(g, at);
        const char *who = soldier >= 0 ? unit_of(g, &g->units[soldier])->name : "townsfolk";
        if (unit_of(g, u)->range > 1) menu_add(m, DO_ATTACK + n, true, "Shoot %s", who);
        else menu_add(m, DO_ATTACK + n, true, "Attack %s %d%%", who, combat_odds(g, unit, at));
    }
}

static void worker_orders(Menu *m, const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    const Tile *here = &g->tiles[u->at.y][u->at.x];
    if (here->density) SAY(m->info[0], "Can't build on houses. Go to marked land.");
    else if (land_for_houses(g, u->at)) SAY(m->info[0], "Houses will go here. Farm further out.");
    else if (unit_can_improve(g, unit) && !here->worked) SAY(m->info[0], "Nobody works this land yet.");
    if (!here->density && !here->improved && !here->fort && !unit_aboard(g, unit)) {
        menu_add(m, DO_IMPROVE, unit_can_improve(g, unit) && u->moves, "Build a %s", improve_name(here));
        if (land_takes_post(here->terrain)) menu_add(m, DO_POST, unit_can_post(g, unit) && u->moves, "Build a trading post");
    }
    if (here->density && g->cities[here->city].owner == u->owner) menu_add(m, DO_HELP, true, "Help %s", city_name(g, here->city));
    if (!here->density && !here->road && !(here->river && path_rivers(g, u->owner)) && !unit_aboard(g, unit)) menu_add(m, DO_ROAD, unit_can_road(g, unit) && u->moves, "Build a road here");
    if (unit_can_rail(g, unit)) menu_add(m, DO_RAIL, u->moves, "Build a railroad here");
}

// What is there can be changed. This comes late in the list, so that nobody does it by accident.
static void change_orders(Menu *m, const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    const Tile *here = &g->tiles[u->at.y][u->at.x];
    if (!here->improved || here->fort || here->density || unit_aboard(g, unit)) return;
    if (here->post) menu_add(m, DO_IMPROVE, unit_can_improve(g, unit) && u->moves, "To a %s", improve_name(here));
    else if (land_takes_post(here->terrain)) menu_add(m, DO_POST, unit_can_post(g, unit) && u->moves, "To a trading post");
}

static void great_orders(Menu *m, const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    const Tile *here = &g->tiles[u->at.y][u->at.x];
    bool home = here->density && g->cities[here->city].owner == u->owner;
    SAY(m->info[0], home ? "One great thing, once. What will it be?" : "Bring them to one of your cities.");
    menu_add(m, DO_STUDY, great_can(g, unit, GREAT_STUDY), "Study  +%d science", great_amount(g, GREAT_STUDY));
    menu_add(m, DO_BUILD, great_can(g, unit, GREAT_BUILD), "Build  +%d made", great_amount(g, GREAT_BUILD));
    menu_add(m, DO_TRADE, great_can(g, unit, GREAT_TRADE), "Trade  +%d gold", great_amount(g, GREAT_TRADE));
}

static void caravan_orders(Menu *m, const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (unit_aboard(g, unit)) SAY(m->info[0], "Land it first.");
    else if (!m->trip_count) SAY(m->info[0], "No city it can reach would pay for this.");
    else if (u->home) SAY(m->info[0], "From %s. Cities far away pay more.", city_name(g, u->home - 1));
    for (int i = 0; i < m->trip_count; i++) menu_add(m, DO_TRIP + i, true, "%s: %s", m->trips[i].help ? "Help" : "Trade", city_name(g, m->trips[i].city));
}

static void add_upgrades(Menu *m, const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    for (int i = 0; i < 2; i++) {
        int to = unit_upgrade_type(u->type, i);
        if (to == u->type) continue;
        bool on = unit_upgrade_state(g, unit, to) == UPGRADE_READY && g->players[u->owner].gold >= unit_upgrade_price(g, u, to);
        menu_add(m, DO_UPGRADE + i, on, "Become %s", unit_info(g, g->now, to)->name);
    }
}

static void describe_upgrade(Menu *m, const Game *g, int unit, int to)
{
    const Unit *u = &g->units[unit];
    int price = unit_upgrade_price(g, u, to), gold = g->players[u->owner].gold;
    switch (unit_upgrade_state(g, unit, to)) {
    case UPGRADE_TECH: SAY(m->note, "First learn %s.", TECHNOLOGIES[UNITS[to].tech].name); break;
    case UPGRADE_AWAY: SAY(m->note, unit_is_boat(u->type) ? "%d gold, beside one of your cities." : "%d gold, in one of your cities.", price); break;
    case UPGRADE_TIRED: SAY(m->note, "%d gold, next turn. No moves left.", price); break;
    case UPGRADE_NEVER: break;
    case UPGRADE_READY:
        if (gold < price) SAY(m->note, "%d gold. You have %d.", price, gold);
        else if (unit_capacity(to)) SAY(m->note, "%d gold. Defense %d, room for %d.", price, unit_info(g, g->now, to)->defense, unit_capacity(to));
        else SAY(m->note, "%d gold. Attack %d, defense %d.", price, unit_info(g, g->now, to)->attack, unit_info(g, g->now, to)->defense);
    }
}

static void describe_trip(Menu *m, const Game *g, int unit, const Trip *t)
{
    char when[16] = "now";
    int owner = g->cities[t->city].owner;
    if (t->turns) SAY(when, "%d turn%s", t->turns, t->turns == 1 ? "" : "s");
    if (t->help) SAY(m->note, "%s: +%d, %s", item_name(g, g->now, g->cities[t->city].item), t->amount, when);
    else if (t->office) SAY(m->note, "+%d gold, %s. Opens a trade office.", t->amount, when);
    else if (owner != g->units[unit].owner) SAY(m->note, "+%d gold, %s. Half, with an office there.", t->amount, when);
    else SAY(m->note, "+%d gold, %s. Other peoples pay more.", t->amount, when);
}

// More about the chosen line, for the bar along the bottom.
static void describe_order(Menu *m, const Game *g, int unit)
{
    if (!m->count) return;
    const Unit *u = &g->units[unit];
    const UnitInfo *t = unit_of(g, u);
    const Tile *here = &g->tiles[u->at.y][u->at.x];
    const MenuLine *line = &m->lines[m->at < 0 || m->at >= m->count ? 0 : m->at];
    int value = line->value, learning = g->players[u->owner].researching;
    char gives[MENU_WIDTH + 2];
    if (value >= DO_CARGO && unit_is_plane(g->units[value - DO_CARGO].type)) { SAY(m->note, line->on ? "Then point where to fly, and press A." : "It flew already this turn."); return; }
    if (value >= DO_CARGO) { SAY(m->note, line->on ? "Then point at the shore, and press A." : "It can land next turn."); return; }
    if (value >= DO_ATTACK) {
        Point at = action_target(g, unit, value);
        int soldier = unit_soldier_at(g, at), odds = combat_odds(g, unit, at);
        const char *whose = soldier >= 0 ? player_name(g, g->units[soldier].owner) : city_name(g, g->tiles[at.y][at.x].city);
        if (t->range > 1) SAY(m->note, "%s: hits for about %d of %d.", whose, (odds + 5) / 10, HEALTH);
        else SAY(m->note, "%s: %d%% to win.", whose, odds);
        return;
    }
    if (value >= DO_TRIP) { if (value - DO_TRIP < m->trip_count) describe_trip(m, g, unit, &m->trips[value - DO_TRIP]); return; }
    switch ((UnitAction)value) {
    case DO_FOUND:
        if (line->on) {
            int who = ties_crowds(g, u->owner, u->at), one = 0;
            while (who && !(who >> one & 1)) one++;
            if (!who) SAY(m->note, "A new city, right here.");
            else if (who & (who - 1)) SAY(m->note, "Too close for your neighbors. They will mind.");
            else SAY(m->note, "Too close for the %s. They will mind.", player_name(g, one));
        }
        else SAY(m->note, "Needs open land, %d tiles from other cities.", CITY_SPACING);
        break;
    case DO_IMPROVE: case DO_POST:
        yield_words(gives, sizeof gives, improve_yield(g, u->owner, here, value == DO_POST));
        if (line->on && here->improved) SAY(m->note, "+%s, not the %s. %d turns.", gives, built_name(here), unit_improve_turns(g, g->now));
        else if (line->on) SAY(m->note, "+%s. Takes %d turns.", gives, unit_improve_turns(g, g->now));
        else SAY(m->note, u->moves ? "Not on this land." : "No moves left this turn.");
        break;
    case DO_ROAD: SAY(m->note, "Everyone goes twice as far along roads."); break;
    case DO_RAIL: SAY(m->note, "You go %d times as far along them. %d turns.", RAIL_TIMES, unit_rail_turns(here)); break;
    case DO_FORT: {
        int percent = tech_known(g, u->owner, CASTLE_TECH) ? CASTLE_PERCENT : FORT_PERCENT;
        if (here->improved) SAY(m->note, "+%d%% defense, %d turns. The %s goes", percent, FORT_TURNS, built_name(here));
        else SAY(m->note, "+%d%% defense for whoever is in it. %d turns.", percent, FORT_TURNS);
        break;
    }
    case DO_HELP: SAY(m->note, "+%d made each turn. One team in each city.", HELP_PRODUCTION); break;
    case DO_AUTO: SAY(m->note, u->type == U_WORKER ? "They lay roads, improve land, or help in town." : "It goes where nobody has been."); break;
    case DO_FORTIFY:
        if (u->type == U_FIGHTER) SAY(m->note, "It still rises against planes that come near.");
        else if (unit_is_civilian(u->type) || unit_is_boat(u->type) || unit_is_plane(u->type)) SAY(m->note, "It stays until you call it again.");
        else SAY(m->note, "+%d%% defense until it moves.", FORTIFY_PERCENT);
        break;
    case DO_HEAL: SAY(m->note, "%d health a turn in a city or fort, else %d.", HEAL_CITY, HEAL_FIELD); break;
    case DO_UPGRADE: case DO_UPGRADE_ALSO: describe_upgrade(m, g, unit, unit_upgrade_type(u->type, value - DO_UPGRADE)); break;
    case DO_JOIN:
        if (line->on) SAY(m->note, "Three become one: +%d%%, and it is for good.", SQUAD_PERCENT);
        else SAY(m->note, "Needs 2 more %s beside it, with moves.", t->name);
        break;
    case DO_SKIP: SAY(m->note, "Done for now. Back again next turn."); break;
    case DO_WAKE: SAY(m->note, "Ready for new orders."); break;
    case DO_DISBAND: SAY(m->note, "Sends them home for good."); break;
    case DO_STUDY: SAY(m->note, "To learn %s sooner.", learning < TECHS ? TECHNOLOGIES[learning].name : "nothing"); break;
    case DO_BUILD: SAY(m->note, "Toward what the city makes now."); break;
    case DO_TRADE: SAY(m->note, "Gold for you, at once."); break;
    case DO_TRIP: case DO_ATTACK: case DO_CARGO: break;
    }
}

// Short lines, for a narrow list: `note` says more about the chosen one. What is done most often comes first:
// what only this unit does here, then waiting, and what cannot be undone last.
void menu_orders(Menu *m, const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    char name[MENU_WIDTH];
    SAY(name, "%s%s", unit_of(g, u)->name, squad_word(u));
    menu_clear(m, name);
    bool boat = unit_is_boat(u->type);
    bool plane = unit_is_plane(u->type);
    if (plane) SAY(m->info[0], "Point at a place, up to %d tiles away.", unit_of(g, u)->range);
    else add_attacks(m, g, unit);
    for (int i = unit_cargo(g, unit, -1); i >= 0; i = unit_cargo(g, unit, i))
        menu_add(m, DO_CARGO + i, g->units[i].moves, unit_is_plane(g->units[i].type) ? "Fly %s" : "Land %s", unit_of(g, &g->units[i])->name);
    if (u->order != ORDER_NONE) menu_add(m, DO_WAKE, true, "Wake up");
    int holder = land_holder(g, u->at.x, u->at.y);
    if (u->type == U_SETTLER && holder < MAX_PLAYERS && holder != u->owner) SAY(m->info[0], "This land belongs to the %s.", player_name(g, holder));
    if (u->type == U_SETTLER) menu_add(m, DO_FOUND, unit_can_found(g, unit), "Found a city");
    if (u->type == U_WORKER) worker_orders(m, g, unit);
    if (u->type == U_GREAT) great_orders(m, g, unit);
    if (u->type == U_CARAVAN) caravan_orders(m, g, unit);
    if (!m->info[0][0] && u->type == U_SETTLER) SAY(m->info[0], "Rivers and the sea make good homes.");
    if (!m->info[0][0] && u->type == U_WORKER) SAY(m->info[0], "Farms, mines and roads.");
    bool explores = (u->type == U_SCOUT || boat) && !unit_aboard(g, unit), works = u->type == U_WORKER || u->type == U_SETTLER;
    if (explores && !boat) menu_add(m, DO_AUTO, true, "Explore by itself");
    if (!works) menu_add(m, DO_SKIP, true, "Wait this turn");
    if (explores && boat) menu_add(m, DO_AUTO, true, "Explore by itself");
    if (!unit_is_civilian(u->type)) {
        if (u->damage) menu_add(m, DO_HEAL, true, "Rest until healed");
        menu_add(m, DO_FORTIFY, true, boat || plane ? "Hold until called" : "Hold and dig in");
        if (unit_is_soldier(u->type) && !u->squad && tech_known(g, u->owner, SQUAD_TECH)) menu_add(m, DO_JOIN, unit_can_join(g, unit), "Form a squad");
        add_upgrades(m, g, unit);
    }
    if (u->type == U_WORKER && unit_can_fort(g, unit))              // below, so that nobody loses a farm by pressing A
        menu_add(m, DO_FORT, u->moves, "Build a %s", tech_known(g, u->owner, CASTLE_TECH) ? "castle" : "fort");
    if (u->type == U_WORKER) change_orders(m, g, unit);
    if (works) menu_add(m, DO_SKIP, true, "Wait this turn");
    if (unit_is_civilian(u->type)) menu_add(m, DO_FORTIFY, true, "Hold until called");
    if (u->type == U_WORKER && !unit_aboard(g, unit)) menu_add(m, DO_AUTO, true, "Work by themselves");
    menu_add(m, DO_DISBAND, true, "Disband");
    describe_order(m, g, unit);
    SAY(m->foot, "A:do it  B:back");
}

// --- A city ---

static void describe(Menu *m, const Game *g, int player, int item)
{
    if (ITEM_IS_UNIT(item)) {
        const OwnUnit *own = own_unit(g, player);
        if (own && own->type == item - 1 && unit_is_civilian(item - 1)) SAY(m->note, "%s.", own->better);
        else if (item - 1 == U_SETTLER) SAY(m->note, "Founds a city. Takes %d people along.", SETTLER_PEOPLE);
        else if (item - 1 == U_WORKER) SAY(m->note, "Builds farms, mines and roads.");
        else if (item - 1 == U_CARAVAN) SAY(m->note, "Trades far away, or adds %d to a wonder.", CARAVAN_COST);
        else if (unit_capacity(item - 1)) SAY(m->note, "Carries %d units over the sea.", unit_capacity(item - 1));
        else if (item - 1 == U_CARRIER) SAY(m->note, "Carries %d planes. They fly from it.", CARRIER_ROOM);
        else unit_stats(g, player, item - 1, m->note, sizeof m->note);
    } else if (ITEM_IS_BUILDING(item)) SAY(m->note, "%s", building_info(g, player, BUILDING_OF(item))->help);
    else if (ITEM_IS_WONDER(item)) SAY(m->note, "Wonder: %s.", WONDERS_OF_THE_WORLD[WONDER_OF(item)].help);
    else if (ITEM_IS_PART(item)) SAY(m->note, "%s.", SHIP[item - ITEM_PART(0)].help);
    else if (item == ITEM_WEALTH) SAY(m->note, "Turns half of production into gold.");
}

void menu_city(Menu *m, const Game *g, int city)
{
    const City *c = &g->cities[city];
    menu_clear(m, city_name(g, city));
    m->team = c->owner;
    enum { FIRST = ITEM_WEALTH, LATE = BUILDING_TYPES - BUILDINGS_ROOM, SHIPS = FIRST + LATE + WONDERS, ALL = SHIPS + SHIP_PARTS };
    for (int n = 1; n <= ALL; n++) {        // units, buildings, wonders, parts of a ship, and gold comes last
        int item = n < FIRST ? n : n < FIRST + LATE ? ITEM_BUILDING(BUILDINGS_ROOM + n - FIRST) : n < SHIPS ? ITEM_WONDER(n - FIRST - LATE) : n < ALL ? ITEM_PART(n - SHIPS) : ITEM_WEALTH;
        const char *lacks = city_lacks(g, city, item);
        if (lacks && ITEM_IS_BUILDING(item) && !city_has(c, BUILDING_OF(item)) && tech_known(g, c->owner, building_info(g, c->owner, BUILDING_OF(item))->tech)) {
            menu_add(m, item, false, " %-16s  --", item_name(g, c->owner, item));
            continue;
        }
        if (!city_can_make(g, city, item)) continue;
        const char *mark = item == c->item ? ">" : " ";
        if (item == ITEM_WEALTH) menu_add(m, item, true, "%s%s", mark, item_name(g, c->owner, item));
        else if (item == ITEM_UNIT(U_SETTLER) && c->population < SETTLER_CITY_MIN)
            menu_add(m, item, false, "%s%-16s  --", mark, item_name(g, c->owner, item));
        else menu_add(m, item, true, "%s%-16s %3d", mark, item_name(g, c->owner, item), city_turns_to_make(g, city, item));
    }
    menu_move(m, 0);
    if (!m->count) return;
    int chosen = m->lines[m->at].value;
    if (chosen == ITEM_UNIT(U_SETTLER) && !m->lines[m->at].on) SAY(m->note, "Needs a city of %d people.", SETTLER_CITY_MIN);
    else if (city_lacks(g, city, chosen)) SAY(m->note, "It needs %s first.", city_lacks(g, city, chosen));
    else describe(m, g, c->owner, chosen);
}

// The room adds up to what the city can hold, so that the page also explains that.
void menu_built(Menu *m, const Game *g, int city)
{
    enum { ALL = 1000, THE_CITY, JOINED, DRY };
    const City *c = &g->cities[city];
    int links = city_links_used(c), town = city_crafts(g, city);
    menu_clear(m, city_name(g, city));
    m->team = c->owner;
    menu_add(m, ALL, true, " %-16s %3d", "Room in all", city_room(g, c));
    menu_add(m, THE_CITY, true, " %-16s %3d", "To start with", CONTENT_BASE);
    char joined[20];
    SAY(joined, "%d joined cit%s", links, links == 1 ? "y" : "ies");
    menu_add(m, JOINED, true, " %-16s %3d", joined, links * CONTENT_LINK);
    for (int b = 0; b < BUILDING_TYPES; b++) {
        int room = b == B_TEMPLE ? CONTENT_TEMPLE : b == B_WALLS || b == B_MONUMENT ? CONTENT_LANDMARK : 0, item = ITEM_BUILDING(b);
        if (!city_has(c, b)) continue;
        if (room) menu_add(m, item, true, " %-16s %3d", item_name(g, c->owner, item), room);
        else menu_add(m, item, true, " %s", item_name(g, c->owner, item));
    }
    for (int w = 0; w < WONDERS; w++) {
        if (!wonder_here(g, city, w)) continue;
        if (w == W_CATHEDRAL) menu_add(m, ITEM_WONDER(w), true, " %-16s %3d", item_name(g, c->owner, ITEM_WONDER(w)), CATHEDRAL_ROOM);
        else menu_add(m, ITEM_WONDER(w), true, " %s", item_name(g, c->owner, ITEM_WONDER(w)));
    }
    if (!city_has(c, B_AQUEDUCT)) menu_add(m, DRY, false, " %-13s max %2d", "No aqueduct", DRY_POPULATION);
    menu_move(m, 0);
    int chosen = m->lines[m->at].value;
    if (chosen == ALL) SAY(m->note, "A full city stops growing.");
    else if (chosen == THE_CITY) SAY(m->note, "%d work the land, %d work in town.", c->population - town, town);
    else if (chosen == JOINED) SAY(m->note, "Room for %d each, up to %d. Use roads.", CONTENT_LINK, LINKS_MAX);
    else if (chosen == DRY) SAY(m->note, "Without one, never more than %d people.", DRY_POPULATION);
    else describe(m, g, c->owner, chosen);
}

// --- Learning ---

// One line for each technology, in their own order. hud.c draws them as a tree.
void menu_research(Menu *m, const Game *g, const char *news)
{
    menu_clear(m, news && news[0] ? news : "What should we learn?");
    m->team = g->now;
    for (int t = 0; t < TECHS; t++) menu_add(m, t, !tech_known(g, g->now, t), "%s", TECHNOLOGIES[t].name);
    menu_move(m, 0);
    int first = tree_start(g, g->now, m->at);
    if (first < 0) SAY(m->foot, "B:back");
    else if (first == m->at) SAY(m->foot, "A:learn this  B:back");
    else SAY(m->foot, "A:start with %s  B:back", TECHNOLOGIES[first].name);
}

// --- The world ---

// A line for each people that is known: their land. hud.c puts them in the corners.
// For whoever trades abroad: where a caravan would still open an office.
static bool say_no_office(Menu *m, const Game *g)
{
    int first = -1, more = 0;
    if (!tech_known(g, g->now, LEAGUE_TECH) && !league_offices(g, g->now)) return false;
    for (int i = 0; i < g->city_count; i++) {
        if (g->cities[i].owner == g->now || league_office(g, g->now, i) || !caravan_pays(g, g->now, -1, i) || !caravan_knows(g, g->now, i)) continue;
        if (first < 0) first = i;
        else more++;
    }
    if (first < 0) return false;
    if (more) SAY(m->note, "No office yet in %s and %d more.", city_name(g, first), more);
    else SAY(m->note, "No office yet in %s.", city_name(g, first));
    return true;
}

void menu_world(Menu *m, const Game *g)
{
    menu_clear(m, "World");
    for (int p = 0; p < g->player_count; p++) {
        if (!g->players[p].alive || (p != g->now && g->players[g->now].relation[p] == UNMET)) continue;
        menu_add(m, p, true, "%s\t%d%%", player_name(g, p), g->players[p].land * 100 / (g->land ? g->land : 1));
    }
    menu_move(m, 0);
    if (!say_no_office(m, g)) SAY(m->note, "You have seen %d%% of the world.", world_map_seen(g));
    SAY(m->foot, "C:look  A:go there  Z:history  B:close");
}

// --- Other players ---

void menu_rivals(Menu *m, const Game *g)
{
    menu_clear(m, "Rivals");
    m->column = 13;
    int mine = player_strength(g, g->now) + 10;
    int turns = dominion_turns(g, g->now), land = g->players[g->now].land * 100 / (g->land ? g->land : 1);
    if (dominion_holds(g, g->now)) SAY(m->info[0], "You hold %d%% of the land. %d turn%s to win.", land, turns, turns == 1 ? "" : "s");
    else if (g->player_count > 1) SAY(m->info[0], "You hold %d%% of the land. %d%% wins.", land, players_dominion(g));
    if (g->player_count > 1) SAY(m->info[1], "You hold %d of %d capitals. All of them wins.", player_capitals(g, g->now), g->player_count);
    char ship[MENU_WIDTH + 2];
    if (ship_words(g, g->now, ship, sizeof ship)) SAY(m->info[1], "Your ship: %s", ship);
    else if (league_words(g, g->now, ship, sizeof ship)) SAY(m->info[1], "Trade League: %s", ship);
    if (league_leads(g, g->now) && league_words(g, g->now, ship, sizeof ship)) SAY(m->info[1], "Trade League: %s", ship);
    for (int p = 0; p < g->player_count; p++) {
        const Player_State *o = &g->players[p];
        if (p == g->now) continue;
        if (!o->alive) { menu_add(m, p, false, "%s\tdestroyed", player_name(g, p)); continue; }
        if (o->relation[g->now] == UNMET) { menu_add(m, p, false, "Someone you have not met"); continue; }
        int ratio = (player_strength(g, p) + 10) * 100 / mine;
        menu_add(m, p, true, "%s\t%-5s %2d%% land  %-8s %.*s", player_name(g, p), o->relation[g->now] == WAR ? "WAR" : "peace",
                 o->land * 100 / (g->land ? g->land : 1), ratio > 130 ? "stronger" : ratio < 75 ? "weaker" : "equal", player_capitals(g, p), "****");
    }
    if (g->player_count < 2) SAY(m->info[1], "You have the land to yourself.");
    menu_move(m, 0);
    int p = menu_value(m);
    if (g->players[g->now].people) SAY(m->note, "You: %s.", traits_words(g->players[g->now].people - 1));
    if (p >= 0) {
        m->team = p;
        if (g->players[p].people) SAY(m->note, "%s. %s.", GOVERNMENT[government_of(g, p)].name, traits_words(g->players[p].people - 1));
        if (g->players[p].people && !g->players[p].human) {
            SAY(m->about[0], "%s.", TRAIT[PEOPLE[g->players[p].people - 1].traits[0]].way);
            if (g->players[p].wary >> g->now & 1) SAY(m->about[1], "They are wary of your army.");
        }
        const char *hope = hope_words(g, p);
        if (ship_words(g, p, ship, sizeof ship)) {          // that matters more
            if (!m->about[0][0]) SAY(m->about[0], "They want to win the space race.");
            SAY(m->about[1], "Their ship: %s", ship);
        } else if (tech_known(g, p, LEAGUE_TECH) && league_words(g, p, ship, sizeof ship)) SAY(m->about[1], "Trade League: %s", ship);
        if (league_leads(g, p) && league_words(g, p, ship, sizeof ship)) SAY(m->about[1], "Trade League: %s", ship);
        int left = dominion_turns(g, p);
        if (dominion_holds(g, p)) SAY(m->about[1], "They win by land in %d turn%s!", left, left == 1 ? "" : "s");
        if (hope) SAY(m->about[m->about[1][0] ? 2 : 1], "%s", hope);
        // Where there is room left: what only they make.
        int room = m->about[1][0] ? 2 : 1;
        if (own_unit(g, p) && m->about[0][0] && !m->about[room][0]) SAY(m->about[room], "Their own: %s, %s.", own_unit(g, p)->info.name, own_building(g, p)->info.name);
        SAY(m->foot, "A:talk  B:close");
    } else SAY(m->foot, "B:close");
}

static void add_peace(Menu *m, const Game *g, int other)
{
    const Player_State *me = &g->players[g->now];
    if (g->players[other].offers >> g->now & 1) { menu_add(m, TALK_PEACE, true, "Make peace\tthey ask for it"); return; }
    if (g->players[other].human) { menu_add(m, TALK_PEACE, true, "Offer peace\tthey decide on their turn"); return; }
    int price = ai_peace_price(g, other, g->now);
    if (price == PEACE_NEVER) {
        menu_add(m, TALK_PEACE, false, "Make peace\tnot at any price");
        SAY(m->note, "They fear that you are about to win.");
    } else if (!price) menu_add(m, TALK_PEACE, true, "Make peace\tthey are willing");
    else {
        menu_add(m, TALK_PEACE, me->gold >= price, "Buy peace\t%d gold", price);
        SAY(m->note, me->gold >= price ? "The price falls as a war goes on." : "You have %d gold.", me->gold);
    }
}

void menu_talk(Menu *m, const Game *g, int other)
{
    const Player_State *me = &g->players[g->now];
    char title[MENU_WIDTH + 2];
    SAY(title, "The %s", player_name(g, other));
    menu_clear(m, title);
    m->team = other;
    m->column = 13;             // TALK_WIDTH letters in a line
    int busy = rival_wars(g, other);
    if (at_war(g, g->now, other)) add_peace(m, g, other);
    else {
        int left = TRUCE_TURNS - me->since[other];
        for (int foe = 0; foe < g->player_count && !g->players[other].human; foe++)
            if (g->players[foe].alive && at_war(g, g->now, foe) && !at_war(g, other, foe))
                menu_add(m, TALK_JOIN + foe, !busy, "Ask to join\twar on the %s", player_name(g, foe));
        if (busy && m->count) SAY(m->note, "They join no war while they have their own.");
        if (!g->players[other].human) {
            int price = ties_gift_price(g, g->now, other);
            if (ties_content(g, other, g->now)) menu_add(m, TALK_GIFT, false, "Give a gift\tthey have all they want");
            else menu_add(m, TALK_GIFT, me->gold >= price, "Give a gift\t%d gold", price);
            if (!ties_allied(g, g->now, other)) {
                int mine = ties_ally(g, g->now), theirs = ties_ally(g, other);
                bool friendly = ties_mood(g, other, g->now) == MOOD_FRIENDLY, left = ties_deed(g, other, g->now) == DEED_LEFT || ties_deed(g, g->now, other) == DEED_LEFT;
                menu_add(m, TALK_ALLY, mine < 0 && theirs < 0 && friendly && !left, "Alliance\t%s", left ? "never again" : mine >= 0 ? "you have an ally" : theirs >= 0 ? "they have an ally" : friendly ? "they are willing" : "if they are friendly");
            }
        }
        if (ties_allied(g, g->now, other)) {
            menu_add(m, TALK_LEAVE, true, "End the alliance");
            SAY(m->note, "Then a treaty bars war for %d turns.", TRUCE_TURNS);
        }
        else if (left > 0) menu_add(m, TALK_WAR, false, "Declare war\tin %d turn%s", left, left == 1 ? "" : "s");
        else menu_add(m, TALK_WAR, true, "Declare war");
    }
    if (!m->note[0]) memory_words(g, other, m->note, sizeof m->note);
    menu_move(m, 0);
    SAY(m->foot, menu_value(m) >= 0 ? "A:choose  B:back" : "B:back");
}

void menu_wonders(Menu *m, const Game *g)
{
    menu_clear(m, "Wonders of the world");
    m->column = 18;
    SAY(m->info[0], "Next great person: %d of %d (+%d a turn)", g->players[g->now].renown, great_needed(g, g->now), great_renown(g, g->now));
    for (int w = 0; w < WONDERS; w++) {
        const BuildingInfo *b = &WONDERS_OF_THE_WORLD[w];
        int who = wonder_holder(g, w);
        const char *name = who == NOBODY ? "" : who != g->now && g->players[g->now].relation[who] == UNMET ? "Someone" : player_name(g, who);
        if (who != NOBODY) menu_add(m, w, true, "%s\t%s", b->name, name);
        else if (tech_known(g, g->now, b->tech)) menu_add(m, w, true, "%s\tnot built yet", b->name);
        else menu_add(m, w, true, "%s\tneeds %s", b->name, TECHNOLOGIES[b->tech].name);
    }
    menu_move(m, 0);
    SAY(m->note, "%s.", WONDERS_OF_THE_WORLD[m->lines[m->at].value].help);
    SAY(m->foot, "B:close");
}

void menu_government(Menu *m, const Game *g)
{
    const Player_State *p = &g->players[g->now];
    menu_clear(m, "How shall we rule?");
    m->column = 15;
    for (int i = 0; i < GOVERNMENTS; i++) {
        const char *name = GOVERNMENT[i].name;
        if (p->changing && i == p->becoming) menu_add(m, i, false, "%s\tbegins in %d turn%s", name, p->changing, p->changing == 1 ? "" : "s");
        else if (i == p->government) menu_add(m, i, false, "%s\t%s", name, government_unrest(g, g->now) ? "gone" : "now");
        else if (!tech_known(g, g->now, GOVERNMENT[i].tech)) menu_add(m, i, false, "%s\tneeds %s", name, TECHNOLOGIES[GOVERNMENT[i].tech].name);
        else menu_add(m, i, government_can_change(g, g->now, i), "%s", name);
    }
    menu_move(m, 0);
    const GovernmentInfo *t = &GOVERNMENT[m->lines[m->at].value];
    SAY(m->info[0], "Good: %s", t->good);
    SAY(m->info[1], "Bad:  %s", t->bad);
    if (wonder_holder(g, W_HALL) == g->now) SAY(m->note, "The Hall of Laws: it begins next turn.");
    else SAY(m->note, "%d turns of unrest: nothing made or learned.", UNREST_TURNS);
    SAY(m->foot, menu_value(m) >= 0 ? "A:change  B:close" : "B:close");
}

void menu_cities(Menu *m, const Game *g)
{
    menu_clear(m, "Your cities");
    m->column = 13;
    int n = 0;
    for (int good = GOOD_NONE + 1; good < GOODS; good++)
        if (player_holds(g, g->now, good) && n < MENU_WIDTH) n += snprintf(m->info[0] + n, sizeof m->info[0] - n, "%s%s", n ? ", " : "Have ", good_name(good));      // all of them just fit
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (c->owner != g->now) continue;
        menu_add(m, i, true, "%s\t%3d people   %s", city_name(g, i), c->population, c->item == ITEM_NONE ? "- idle -" : item_name(g, c->owner, c->item));
    }
    SAY(m->foot, m->count ? "A:open  B:close" : "B:close");
}

void menu_game(Menu *m, const Game *g)
{
    static const char *FOCUS[] = {"Balanced", "Gold", "Science"};
    static const char *FOCUS_HELP[] = {"Trade becomes some gold and some science.", "More of your trade becomes gold.", "More of your trade becomes science."};
    static const char *WHERE[WORLDS][2] = {[WORLD_LAND] = {"", "  Large land"}, [WORLD_ISLANDS] = {"  Islands", "  Large islands"}, [WORLD_CONTINENTS] = {"  Continents", "  Big continents"}};
    const Player_State *p = &g->players[g->now];
    menu_clear(m, "Realm");
    m->column = 14;
    SAY(m->info[0], "Turn %d of %d   Map %lu%s", g->turn, LAST_TURN, (unsigned long)g->seed, WHERE[g->world % WORLDS][g->size > MAP_SIZE]);
    SAY(m->info[1], "Gold %d (%+d)  Science %d  Land %d%%", p->gold, p->gold_rate, p->science_rate, p->land * 100 / (g->land ? g->land : 1));
    int turns = p->researching < TECHS ? tech_turns(g, g->now, p->researching) : -1;
    if (turns >= 0) menu_add(m, GAME_RESEARCH, true, "Learning\t%s (%d)", TECHNOLOGIES[p->researching].name, turns);
    else menu_add(m, GAME_RESEARCH, true, "Learning\t%s", p->researching < TECHS ? TECHNOLOGIES[p->researching].name : "Nothing yet");
    menu_add(m, GAME_FOCUS, true, "Trade\t%s", FOCUS[p->focus % 3]);
    if (p->changing) menu_add(m, GAME_GOVERNMENT, true, "Government\t%s in %d turn%s", GOVERNMENT[p->becoming].name, p->changing, p->changing == 1 ? "" : "s");
    else menu_add(m, GAME_GOVERNMENT, true, "Government\t%s", GOVERNMENT[government_of(g, g->now)].name);
    menu_add(m, GAME_NEXT, true, "Next to act\t%s", p->by_hand ? "When you press R" : "Comes by itself");
    menu_add(m, GAME_WORK, true, "City work\t%s", p->hide_work ? "Hidden" : "Shown on the map");
    menu_add(m, GAME_MUSIC, true, "Music\t%s", settings.no_music ? "Off" : "On");
    menu_add(m, GAME_SOUNDS, true, "Other sounds\t%s", settings.no_sounds ? "Off" : "On");
    menu_add(m, GAME_HINTS, true, "Hints\t%s", settings.hints ? "On" : "Off");
    menu_add(m, GAME_TITLE, true, "Save and leave");
    menu_move(m, 0);
    switch (m->lines[m->at].value) {
    case GAME_RESEARCH: SAY(m->note, "See every idea and what it brings."); break;
    case GAME_FOCUS: SAY(m->note, "%s", FOCUS_HELP[p->focus % 3]); break;
    case GAME_GOVERNMENT: SAY(m->note, "%s.", GOVERNMENT[government_of(g, g->now)].good); break;
    case GAME_NEXT: SAY(m->note, "The next idle city, or unit without orders."); break;
    case GAME_WORK: SAY(m->note, "What your cities make, and the turns left."); break;
    case GAME_MUSIC: case GAME_SOUNDS: SAY(m->note, "Stays that way in every game."); break;
    case GAME_HINTS: SAY(m->note, settings.hints ? "They come when something is new." : "On: all of them once more."); break;
    case GAME_TITLE: SAY(m->note, "Back to the title. You can go on later."); break;
    }
    SAY(m->foot, "%s", m->lines[m->at].value == GAME_FOCUS || (m->lines[m->at].value >= GAME_NEXT && m->lines[m->at].value <= GAME_HINTS) ? "A:change  B:close" : m->lines[m->at].value == GAME_TITLE ? "A:leave  B:close" : "A:open  B:close");
}

void menu_help(Menu *m)
{
    menu_clear(m, "Help");
    for (int i = 0; i < HELP_TOPICS; i++) menu_add(m, i, true, "%s", help_topic(i));
    menu_move(m, 0);
    SAY(m->foot, "B:close");
}

void menu_ending(Menu *m, const Game *g)
{
    static const char *HOW[] = {"", [WIN_DOMINION] = "holds the most land", [WIN_CONQUEST] = "holds every capital", [WIN_EXHIBITION] = "built the Great Exhibition", [WIN_SCORE] = "has the best score", [WIN_SPACE] = "reached the stars", [WIN_LEAGUE] = "leads the Trade League"};
    menu_clear(m, g->winner == g->now ? "You win!" : "The game is over");
    m->team = g->winner;
    SAY(m->info[0], "%s %s.", player_name(g, g->winner), HOW[g->win_kind]);
    SAY(m->info[1], "Turn %d", g->turn);
    for (int i = 0; i < g->player_count; i++) {
        int rank = 0, pick = 0;
        for (int p = 0; p < g->player_count; p++) {
            rank = 0;
            for (int q = 0; q < g->player_count; q++)
                rank += g->players[q].score > g->players[p].score || (g->players[q].score == g->players[p].score && q < p);
            if (rank == i) { pick = p; break; }
        }
        menu_add(m, 0, false, "%d. %-12s %4d points  %2d%% land", i + 1, player_name(g, pick), g->players[pick].score,
                 g->players[pick].land * 100 / (g->land ? g->land : 1));
    }
    m->at = -1;
    SAY(m->foot, "A:keep playing  Z:history  START:title");
}
