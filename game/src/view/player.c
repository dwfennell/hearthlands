#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "player.h"

#include <stdarg.h>
#include <stdio.h>
#include "city_card.h"
#include "names.h"
#include "settings.h"
#include "../rules/government.h"
#include "../rules/great.h"
#include "../rules/wild.h"
#include "../rules/ai.h"
#include "../rules/air.h"
#include "../rules/city.h"
#include "../rules/combat.h"
#include "../rules/league.h"
#include "../rules/map.h"
#include "../rules/path.h"
#include "../rules/players.h"
#include "../rules/roads.h"
#include "tree.h"
#include "unit_card.h"
#include "../rules/rules.h"
#include "../rules/space.h"
#include "../rules/ties.h"
#include "rival_card.h"
#include "history_page.h"
#include "../rules/units.h"

#include "say.h"
#include "standings.h"
#include "tips.h"

#define MOVE_ON_WAIT 0.4f           // to see what the last unit did
#define LOOK_WAIT 1.0f              // and to look around the map before that
#define UNASKED_WAIT 0.3f           // so that A, meant for a unit, does not choose what a city makes
#define ASK_WAIT 0.25f              // so that nobody ends the turn before seeing the question
#define RANK_NEWS "%s: %s now! +%d%% in fights"
#define TIP_WAIT 0.3f               // so that a button meant for the game does not close a hint unread
#define ASIDE_TIME 0.2f
#define ASIDE_X 3.25f               // in tiles: 76 pixels to the left and 14 up
#define ASIDE_Y -1.5f

static Aim first_aim(const Player *p, const Game *g);
static void tell(Player *p, const char *format, ...) __attribute__((format(printf, 2, 3)));
static void tell(Player *p, const char *format, ...)
{
    if (p->news_count == NEWS_LINES) return;
    va_list args;
    va_start(args, format);
    say_list(p->news[p->news_count++], sizeof p->news[0], format, args);
    va_end(args);
    p->news_time = NEWS_SECONDS;
}

void player_tell(Player *p, const char *message) { tell(p, "%s", message); }

static bool same(Point a, Point b) { return a.x == b.x && a.y == b.y; }
static bool aiming(const Player *p) { return p->selected >= 0 && p->plan.count; }
static bool is_flying(const Player *p, const Game *g) { return p->selected >= 0 && unit_is_plane(g->units[p->selected].type); }
static void let_go(Player *p) { p->selected = -1; p->plan = (Plan){0}; }

// Whoever had a way to go still has it. Soldiers and scouts also go on in the direction they
// went, if nothing has changed that.
static void take_unit(Player *p, const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    p->selected = unit;
    p->plan = same(p->walks[unit].at, u->at) ? p->walks[unit].plan : (Plan){0};
    if ((p->plan.again && unit_is_civilian(u->type)) || (first_aim(p, g).kind != AIM_GO && first_aim(p, g).kind != AIM_PASS)) p->plan = (Plan){0};
}

static void select_unit(Player *p, const Game *g, int unit)
{
    if (unit < 0) return;
    take_unit(p, g, unit);
    focus_move(&p->focus, g->units[unit].at);
}

static void move_on(Player *p, const Game *g) { p->moving_on = g->players[g->now].by_hand ? 0 : MOVE_ON_WAIT; }

// The menu is a book: one screen for each tab, in this order.
static const struct { uint8_t screen; const char *name; } BOOK[BOOK_TABS] = {
    {SCREEN_GAME, "Realm"}, {SCREEN_WORLD, "World"}, {SCREEN_CITIES, "Cities"}, {SCREEN_RIVALS, "Rivals"}, {SCREEN_WONDERS, "Wonders"}, {SCREEN_GOVERNMENT, "Rule"}, {SCREEN_HELP, "Help"}};

const char *book_tab(int tab) { return BOOK[tab].name; }

static int book_place(int screen)       // or -1 for the other screens
{
    if (screen == SCREEN_HISTORY) screen = SCREEN_WORLD;
    for (int i = 0; i < BOOK_TABS; i++) if (BOOK[i].screen == screen) return i;
    return -1;
}

static void open_screen(Player *p, Screen screen)
{
    p->from_book = p->screen == SCREEN_GAME && screen == SCREEN_RESEARCH;
    p->from_end = p->screen == SCREEN_ENDING && screen == SCREEN_HISTORY;
    p->screen = screen;
    p->menu.at = p->menu.top = 0;
}

// Starts at what is being studied, or the first that could be.
static void open_research(Player *p, const Game *g)
{
    open_screen(p, SCREEN_RESEARCH);
    int now = g->players[g->now].researching;
    for (int t = 0; t < TECHS && now >= TECHS; t++) if (tech_available(g, g->now, t)) now = t;
    p->menu.at = now < TECHS ? now : 0;
}

// --- Going around everyone before the turn ends ---

static bool passed_unit(const Player *p, int unit) { return p->passed_units[unit / 32] >> unit % 32 & 1; }

static int next_unit(const Player *p, const Game *g)
{
    for (int i = 0, n = p->selected; i < g->unit_count; i++) {
        n = unit_next_waiting(g, n);
        if (n < 0) return -1;
        if (n != p->selected && !passed_unit(p, n)) return n;
    }
    return -1;
}

static int next_city(const Player *p, const Game *g)
{
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (c->owner == g->now && c->item == ITEM_NONE && !c->automatic && !(p->passed_cities >> i & 1)) return i;
    }
    return -1;
}

static const char *next_hint(const Player *p, const Game *g)
{
    return next_city(p, g) >= 0 ? "R:next city" : next_unit(p, g) >= 0 ? "R:next unit" : "R:next turn";
}

static void ask_what_to_study(Player *p, const Game *g)
{
    if (!g->players[g->now].human || g->players[g->now].researching != NO_TECH || p->learned[0] || !player_cities(g, g->now)) return;
    for (int t = 0; t < TECHS; t++) if (tech_available(g, g->now, t)) { SAY(p->learned, "Nobody is studying anything."); return; }
}

void player_start(Player *p, const Game *g)
{
    *p = (Player){.selected = -1, .offer = -1, .war_from = -1};
    if (g->turn > 1) ask_what_to_study(p, g);           // the game may have been saved before they chose
    if (next_city(p, g) >= 0) move_on(p, g);
    int unit = unit_next_waiting(g, -1);
    if (unit >= 0) {
        take_unit(p, g, unit);
        focus_set(&p->focus, g->units[unit].at);
        if (g->turn <= 1 && next_unit(p, g) >= 0) { tell(p, "You lead 2 settlers, warriors and a scout."); p->news_time = 10; }
        return;
    }
    focus_set(&p->focus, (Point){map_size / 2, map_size / 2});
    for (int i = g->city_count - 1; i >= 0; i--) if (g->cities[i].owner == g->now) focus_set(&p->focus, g->cities[i].center);
}

static int my_city_at(const Game *g, Point at)
{
    const Tile *t = &g->tiles[at.y][at.x];
    return t->density && g->cities[t->city].owner == g->now ? t->city : -1;
}

static int my_unit_at(const Game *g, Point at)
{
    int soldier = unit_soldier_at(g, at), other = unit_civilian_at(g, at);
    if (soldier >= 0 && g->units[soldier].owner != g->now) soldier = -1;
    if (other >= 0 && g->units[other].owner != g->now) other = -1;
    // Whoever still has something to do comes first.
    if (soldier >= 0 && other >= 0 && !g->units[soldier].moves) return other;
    if (other >= 0 && soldier >= 0 && g->units[soldier].order != ORDER_NONE && g->units[other].moves) return other;
    int first = soldier >= 0 ? soldier : other;
    if (first < 0 || !g->units[first].moves || g->units[first].order != ORDER_NONE)
        for (int i = 0; i < g->unit_count; i++) {           // then the planes that wait there
            const Unit *u = &g->units[i];
            if (u->active && u->owner == g->now && unit_is_plane(u->type) && u->moves && u->order == ORDER_NONE && same(u->at, at)) return i;
        }
    return soldier >= 0 ? soldier : other;
}

// The city's list of what it could make, at what it makes now.
static void show_makes(Player *p, const Game *g)
{
    int city = p->city;
    p->built = false;
    p->menu.at = p->menu.top = 0;
    menu_city(&p->menu, g, city);
    int row = 0;
    while (row < p->menu.count - 1 && !p->menu.lines[row].on) row++;                // the first that can be made
    int item = g->cities[city].item == ITEM_NONE ? ai_pick_item(g, city, false) : g->cities[city].item;             // or what it would choose by itself
    for (int i = 0; i < p->menu.count; i++) if (p->menu.lines[i].value == item && p->menu.lines[i].on) row = i;
    menu_move(&p->menu, row);
}

static void open_city(Player *p, const Game *g, int city)
{
    p->city = city;
    p->unasked = 0;
    let_go(p);
    p->passed_cities |= 1ull << city;
    focus_set(&p->focus, g->cities[city].center);       // at once: sliding there under a new screen only flickers
    p->aside = 1;
    open_screen(p, SCREEN_CITY);
    show_makes(p, g);
}

// Whether A picks this one up before it opens the city. Someone on the way too: they may be needed here.
static bool answers_first(const Game *g, int unit)
{
    return unit >= 0 && g->units[unit].moves && (g->units[unit].order == ORDER_NONE || g->units[unit].order == ORDER_GOTO);
}

static int units_waiting(const Game *g)
{
    int first = unit_next_waiting(g, -1), count = 0;
    for (int n = first; n >= 0; ) { count++; n = unit_next_waiting(g, n); if (n == first) break; }
    return count;
}

static int idle_cities(const Game *g)
{
    int count = 0;
    for (int i = 0; i < g->city_count; i++) count += g->cities[i].owner == g->now && g->cities[i].item == ITEM_NONE && !g->cities[i].automatic;
    return count;
}

static void ask_to_end(Player *p) { let_go(p); p->asked = 0.001f; }
bool player_asks(const Player *p) { return p->asked > 0 && p->screen == SCREEN_MAP; }

// On to the next one that needs the player: cities, then units. After the last, asks to end the turn.
static void go_around(Player *p, const Game *g)
{
    if (p->selected >= 0) p->passed_units[p->selected / 32] |= 1u << p->selected % 32;
    int city = next_city(p, g), unit = city < 0 ? next_unit(p, g) : -1;
    if (unit >= 0) select_unit(p, g, unit);
    else if (city >= 0) { open_city(p, g, city); move_on(p, g); }
    else ask_to_end(p);
}

// --- The next city or unit by itself, unless the player turned that off ---

// Waits until the stick is let go, or the next unit would walk off with it. Whoever
// does something else first is left alone, but a city without orders only waits until they
// have looked around. True: the stick is still held from before.
static bool wait_to_move_on(Player *p, const Game *g, Input in, float dt)
{
    if (p->moving_on <= 0) return false;
    bool held = in.dir.x || in.dir.y, fresh = p->moving_on == MOVE_ON_WAIT;
    bool looks = in.pan.x || in.pan.y || in.pad.x || in.pad.y || in.b;
    if (in.a || in.r || in.l || in.z || in.start || (held && !fresh) || (looks && (p->selected >= 0 || next_city(p, g) < 0))) { p->moving_on = 0; return false; }
    if (looks) { p->moving_on = LOOK_WAIT; return false; }
    if (held) return true;
    if ((p->moving_on -= dt) > 0) return false;
    p->moving_on = 0;
    int city = next_city(p, g), unit = next_unit(p, g);
    if (city >= 0) { open_city(p, g, city); move_on(p, g); p->unasked = UNASKED_WAIT; }            // and on again when its screen closes
    else if (p->selected >= 0 && g->units[p->selected].moves) {}
    else if (unit >= 0) select_unit(p, g, unit);
    else ask_to_end(p);
    return false;
}

static void after_order(Player *p, const Game *g)
{
    p->screen = SCREEN_MAP;
    if (p->selected < 0) return;
    const Unit *u = &g->units[p->selected];
    if (!u->active || !u->moves || u->order != ORDER_NONE) {
        focus_move(&p->focus, u->at);
        let_go(p);                              // R goes to the next one, if it does not come by itself
        move_on(p, g);
    } else focus_move(&p->focus, u->at);
}

// --- Orders ---

static void tell_first(Player *p, const Game *g, int tech)
{
    char prize[MENU_WIDTH];
    if (tree_prize(prize, sizeof prize, g, tech)) tell(p, "First with %s: %s!", TECHNOLOGIES[tech].name, prize);
}

// What a unit came upon.
static void tell_find(Player *p, const Game *g, const Event *e)
{
    if (e->kind == EVENT_CAMP) tell(p, "The raider camp is gone. +%d gold!", e->extra);
    if (e->kind == EVENT_CARAVAN && e->foe == NOBODY) tell(p, "Caravan trades in %s: +%d gold", city_name(g, e->what), e->extra);
    if (e->kind == EVENT_CARAVAN && e->foe != NOBODY) tell(p, "Caravan helps %s build: +%d", city_name(g, e->what), e->extra);
    if (e->kind != EVENT_VILLAGE) return;
    if (e->what == GIFT_GOLD) tell(p, "The village gives you %d gold.", e->extra);
    if (e->what == GIFT_MAP) tell(p, "The village shows you the land around.");
    if (e->what == GIFT_IDEAS) tell(p, "The village teaches you. +%d science", e->extra);
    if (e->what == GIFT_SOLDIERS) tell(p, "Soldiers from the village join you!");
}

// Has the soldier at the center fallen, and does the city still stand?
static bool townsfolk_left(const Game *g, Point at)
{
    const Tile *t = &g->tiles[at.y][at.x];
    if (!t->density || g->cities[t->city].owner == g->now || unit_soldier_at(g, at) >= 0) return false;
    Point c = g->cities[t->city].center;
    return c.x == at.x && c.y == at.y;
}

// Stays where a plane went, so that they see what it did there.
static void linger(Player *p, const Game *g, Point at)
{
    focus_move(&p->focus, at);
    move_on(p, g);
    if (p->moving_on > 0) p->moving_on = LOOK_WAIT;
}

static void attack(Player *p, Game *g, Point at)
{
    bool plane = is_flying(p, g);
    int unit = p->selected, before = g->event_count;
    combat_attack(g, unit, at);
    p->screen = SCREEN_MAP;
    p->news_count = 0;
    for (int i = before; i < g->event_count; i++) {
        const Event *e = &g->events[i];
        const char *foe = e->foe == NOBODY ? "townsfolk" : unit_info(g, e->other, e->foe)->name;
        if (e->kind == EVENT_FIGHT) tell(p, e->extra ? "Your %s beat the %s!" : "Your %s fell to the %s.", unit_info(g, e->who, e->what)->name, foe);
        if (e->foe != NOBODY && e->extra && townsfolk_left(g, at)) tell(p, "Now beat the townsfolk to take %s.", city_name(g, g->tiles[at.y][at.x].city));
        if (e->kind == EVENT_SHOT) tell(p, e->extra ? "Your %s destroyed the %s!" : "Your %s hit the %s.", unit_info(g, e->who, e->what)->name, foe);
        if (e->kind == EVENT_SHOT_DOWN) tell(p, "They shoot your %s down!", unit_info(g, e->who, e->what)->name);
        if (e->kind == EVENT_CAPTURE) tell(p, "%s is yours!", city_name(g, e->what));
        if (e->kind == EVENT_RANK) tell(p, RANK_NEWS, unit_info(g, e->who, e->what)->name, rank_name(e->extra), e->extra == RANK_ELITE ? ELITE_PERCENT : VETERAN_PERCENT);
        if (e->kind == EVENT_SEIZED) tell(p, "You seize a %s.", unit_info(g, e->who, e->what)->name);
        if (e->kind == EVENT_DESTROYED) tell(p, "The %s are no more.", player_name(g, e->who));
    }
    p->plan = (Plan){0};
    if (plane) { let_go(p); linger(p, g, at); return; }
    if (!g->units[unit].active || g->units[unit].owner != g->now) let_go(p);
    else focus_move(&p->focus, g->units[unit].at);
    if (p->selected < 0 || !g->units[unit].moves) move_on(p, g);
}

static void obey(Player *p, Game *g, int action)
{
    int unit = p->selected;
    Unit *u = &g->units[unit];
    if (action >= DO_CARGO) {                       // then the stick says where to
        p->screen = SCREEN_MAP;
        take_unit(p, g, action - DO_CARGO);
        return;
    }
    if (action >= DO_TRIP && action < DO_TRIP + p->menu.trip_count) {
        const Trip *t = &p->menu.trips[action - DO_TRIP];
        p->news_count = 0;
        caravan_send(g, unit, t->city, t->help);
        after_order(p, g);
        return;
    }
    if (action >= DO_ATTACK) {
        attack(p, g, action_target(g, unit, action));
        return;
    }
    switch ((UnitAction)action) {
    case DO_FOUND: { int city = unit_found(g, unit); if (city >= 0) { open_city(p, g, city); move_on(p, g); return; } break; }
    case DO_IMPROVE: unit_order(g, unit, ORDER_IMPROVE); break;
    case DO_POST: unit_order(g, unit, ORDER_POST); break;
    case DO_FORT: unit_order(g, unit, ORDER_FORT); break;
    case DO_ROAD: unit_order(g, unit, ORDER_ROAD); break;
    case DO_RAIL: unit_order(g, unit, ORDER_RAIL); break;
    case DO_AUTO: unit_order(g, unit, ORDER_AUTO); if (u->type == U_WORKER) ai_worker(g, unit); else ai_scout(g, unit); break;       // boats look around too
    case DO_HELP: case DO_FORTIFY: unit_order(g, unit, ORDER_FORTIFY); break;
    case DO_STUDY: great_use(g, unit, GREAT_STUDY); break;
    case DO_BUILD: great_use(g, unit, GREAT_BUILD); break;
    case DO_TRADE: great_use(g, unit, GREAT_TRADE); break;
    case DO_HEAL: unit_order(g, unit, ORDER_SLEEP); break;
    case DO_SKIP: u->moves = 0; break;
    case DO_WAKE: unit_order(g, unit, ORDER_NONE); p->screen = SCREEN_MAP; return;
    case DO_UPGRADE: case DO_UPGRADE_ALSO: unit_upgrade_to(g, unit, unit_upgrade_type(u->type, action - DO_UPGRADE)); break;
    case DO_JOIN: if (unit_join(g, unit)) tell(p, "Three %s march as one.", unit_of(g, u)->name); break;
    case DO_DISBAND: open_screen(p, SCREEN_DISBAND); return;
    case DO_TRIP: case DO_ATTACK: case DO_CARGO: break;
    }
    after_order(p, g);
}

// The first passenger that could step to a tile if it had not moved yet, or -1.
static int passenger_for(const Game *g, int boat, Point to)
{
    int tired = -1;
    for (int i = unit_cargo(g, boat, -1); i >= 0; i = unit_cargo(g, boat, i)) {
        if (!unit_can_step(g, i, to) || unit_step_cost(g, i, to) > unit_full_moves(g, g->units[i].type, g->units[i].owner)) continue;
        if (g->units[i].moves >= unit_step_cost(g, i, to)) return i;
        tired = i;
    }
    return tired;
}

// A boat pushed at the shore puts someone ashore there.
static void land_passenger(Player *p, Game *g, Point step)
{
    Point at = g->units[p->selected].at, to = {at.x + step.x, at.y + step.y};
    int who = passenger_for(g, p->selected, to);
    p->news_count = 0;
    if (who < 0) return;
    if (unit_move(g, who, step.x, step.y)) tell(p, "Ashore: %s.", unit_of(g, &g->units[who])->name);
    else tell(p, "They can land next turn.");
}

// What a step onto a tile would be. Only the first of a plan starts beside the unit; for the
// others `near` is false, and what the player cannot see there is not given away.
static Aim aim_at(const Game *g, int unit, Point to, bool near)
{
    const Unit *u = &g->units[unit];
    if (!map_inside(to.x, to.y)) return (Aim){AIM_NO, u->at};
    const Tile *t = &g->tiles[to.y][to.x];
    bool boat = unit_is_boat(u->type), seen = t->visible >> g->now & 1;
    if (near && combat_can_attack(g, unit, to)) return (Aim){AIM_ATTACK, to};
    if (!near && !(t->seen >> g->now & 1)) return (Aim){AIM_GO, to};
    int other = near || seen ? unit_at(g, to) : -1, owner = t->density ? g->cities[t->city].owner : other >= 0 ? g->units[other].owner : g->now;
    if (owner != g->now && !at_war(g, g->now, owner)) return (Aim){AIM_PEACE, to};
    if (unit_shut_out(g, unit, to)) return (Aim){AIM_BORDER, to};
    if (!near && owner != g->now && !unit_is_civilian(u->type) && t->sea == boat &&
        (unit_soldier_at(g, to) >= 0 || (t->density && same(g->cities[t->city].center, to)))) return (Aim){AIM_ATTACK, to};
    if (boat && !t->sea) return (Aim){passenger_for(g, unit, to) >= 0 ? AIM_LAND : AIM_NO, to};
    if (!near && !seen) return (Aim){unit_step_cost(g, unit, to) && t->sea == boat && owner == g->now ? AIM_GO : AIM_NO, to};
    if (near && unit_step_cost(g, unit, to) > u->moves && unit_can_pass(g, unit, to)) return (Aim){AIM_FAR, to};
    if (!unit_can_step(g, unit, to)) return (Aim){unit_can_pass(g, unit, to) ? AIM_PASS : AIM_NO, to};
    if (near && unit_step_cost(g, unit, to) > u->moves) return (Aim){AIM_FAR, to};
    return (Aim){t->sea && !boat ? AIM_BOARD : AIM_GO, to};
}

static Point place_after(const Player *p, const Game *g, int steps)
{
    Point at = g->units[p->selected].at;
    for (int i = 0; i < steps; i++) at.x += p->plan.step[i].x, at.y += p->plan.step[i].y;
    return at;
}

static Aim plane_aim(const Player *p, const Game *g)
{
    static const uint8_t KIND[] = {[AIR_NO] = AIM_NO, [AIR_STRIKE] = AIM_ATTACK, [AIR_LAND] = AIM_GO, [AIR_LOOK] = AIM_LOOK,
        [AIR_FAR] = AIM_FAR, [AIR_FULL] = AIM_FULL, [AIR_PEACE] = AIM_PEACE, [AIR_TIRED] = AIM_FAR};
    Point to = place_after(p, g, 1);
    return (Aim){KIND[air_trip(g, p->selected, to)], to};
}

static Aim first_aim(const Player *p, const Game *g)
{
    if (is_flying(p, g)) return aiming(p) ? plane_aim(p, g) : (Aim){0};
    return aiming(p) ? aim_at(g, p->selected, place_after(p, g, 1), true) : (Aim){0};
}

// The places from here to the first where it may stop, when its own people are in between.
static int way_past(const Player *p, const Game *g, Point way[PLAN_STEPS])
{
    int count = 0;
    while (count < p->plan.count) {
        way[count] = place_after(p, g, count + 1);
        if (!unit_can_pass(g, p->selected, way[count++])) break;
    }
    return count;
}

Aim player_aim(const Player *p, const Game *g)
{
    if (p->screen != SCREEN_MAP || !aiming(p)) return (Aim){0};
    Aim first = first_aim(p, g);
    if (p->plan.count == 1) return first;
    Aim last = aim_at(g, p->selected, place_after(p, g, p->plan.count), false);
    if (first.kind == AIM_PASS && last.kind < AIM_FAR) {
        Point way[PLAN_STEPS];
        int count = way_past(p, g, way);
        if (!unit_can_step(g, p->selected, way[count - 1])) last.kind = AIM_NO;
        else if (!unit_can_cross(g, p->selected, way, count)) last.kind = AIM_FAR;
    }
    else if (first.kind >= AIM_FAR && first.kind != AIM_PASS) last.kind = first.kind;          // it cannot even begin
    return last;
}

int player_way(const Player *p, const Game *g, Point places[PLAN_STEPS], int *today)
{
    *today = 0;
    if (p->screen != SCREEN_MAP || !aiming(p)) return 0;
    const Unit *u = &g->units[p->selected];
    if (is_flying(p, g)) {
        places[0] = place_after(p, g, 1);
        *today = u->moves > 0;
        return 1;
    }
    Unit walker = *u;                               // who goes ahead, only on paper
    int moves = u->moves;
    bool going = true, boat = unit_is_boat(u->type);
    for (int i = 0; i < p->plan.count; i++) {
        Point to = places[i] = place_after(p, g, i + 1);
        const Tile *t = &g->tiles[to.y][to.x];
        bool known = t->seen >> g->now & 1;
        int cost = known ? unit_step_cost(g, p->selected, to) : 1;
        going &= moves && cost <= moves;
        if (!going) continue;
        if (!known || !unit_can_pass(g, p->selected, to)) *today = i + 1;       // it never stops on its own people
        if (!boat && (t->sea || unit_aboard(g, p->selected))) moves = 0;            // on or off a boat
        else if (!boat && known) cost = unit_ride(g, &walker, to, cost);
        moves -= moves ? cost : 0;
        walker.at = to;
    }
    return p->plan.count;
}

// The camera goes along with a long plan, so that its end stays in view.
#define PLAN_NEAR 3
static void look_along(Player *p, const Game *g)
{
    int steps = is_flying(p, g) ? p->plan.count : p->plan.count > PLAN_NEAR ? p->plan.count - PLAN_NEAR : 0;
    focus_move(&p->focus, place_after(p, g, steps));
}

static void undo_step(Player *p, const Game *g)
{
    if (p->plan.again || p->plan.count == 1) p->plan = (Plan){0};
    else p->plan.count--;
    p->walks[p->selected].plan = p->plan;
    look_along(p, g);
}

// A plane points at any place it can reach, and the stick moves that place around.
static void point_plane(Player *p, const Game *g, Point step)
{
    Plan *plan = &p->plan;
    Point far = plan->count ? plan->step[0] : (Point){0}, at = g->units[p->selected].at;
    int reach = unit_of(g, &g->units[p->selected])->range;
    far.x += step.x, far.y += step.y;
    if (abs(far.x) > reach || abs(far.y) > reach || !map_inside(at.x + far.x, at.y + far.y)) return;
    *plan = (Plan){.step = {far}, .count = far.x || far.y};
    look_along(p, g);
}

// Each push of the stick adds a step. While it is held, a thumb that rolls to another
// direction only corrects that step, and one step back the way it came takes the last away.
static void add_step(Player *p, const Game *g, Point step)
{
    if (is_flying(p, g)) { point_plane(p, g, step); return; }
    Plan *plan = &p->plan;
    Point *last = &plan->step[plan->count ? plan->count - 1 : 0];
    if (p->pushed && plan->count && same(*last, step)) return;
    if (!p->pushed && !plan->again && plan->count && (player_aim(p, g).kind < AIM_FAR || player_aim(p, g).kind == AIM_PASS) && last->x == -step.x && last->y == -step.y) { undo_step(p, g); p->pushed = true; return; }
    if (plan->again) *plan = (Plan){0};
    else if (plan->count && (p->pushed || (player_aim(p, g).kind != AIM_GO && player_aim(p, g).kind != AIM_PASS))) plan->count--;       // nothing leads on from there
    p->pushed = true;
    if (plan->count == PLAN_STEPS || !map_inside(place_after(p, g, plan->count).x + step.x, place_after(p, g, plan->count).y + step.y)) return;
    plan->step[plan->count++] = step;
    look_along(p, g);
}

static void fly_there(Player *p, Game *g, Aim aim)
{
    int unit = p->selected;
    const char *name = unit_of(g, &g->units[unit])->name;
    if (aim.kind == AIM_ATTACK) { attack(p, g, aim.at); return; }
    air_fly(g, unit, aim.at);
    p->news_count = 0;
    if (aim.kind == AIM_GO) tell(p, "%s moved.", name);
    else tell(p, "%s back from a look around.", name);
    let_go(p);
    linger(p, g, aim.at);
}

static bool enemy_beside(const Game *g, Point at)
{
    for (int y = at.y - 1; y <= at.y + 1; y++)
        for (int x = at.x - 1; x <= at.x + 1; x++) {
            int unit = map_inside(x, y) ? unit_soldier_at(g, (Point){x, y}) : -1;
            if (unit >= 0 && at_war(g, g->now, g->units[unit].owner)) return true;
        }
    return false;
}

// Goes as far as the plan and the moves allow. What is left stays for the next press or the
// next turn, and it never leads into a fight by itself: that takes A beside the enemy. After
// a single step the direction stays, to go on with.
static void go_there(Player *p, Game *g)
{
    int unit = p->selected, events = g->event_count, steps = p->plan.count;
    Unit *u = &g->units[unit];
    Aim aim = first_aim(p, g);
    if (player_aim(p, g).kind >= AIM_FAR) return;               // the bar says why
    if (is_flying(p, g)) { fly_there(p, g, aim); return; }
    if (aim.kind == AIM_ATTACK) { attack(p, g, aim.at); return; }
    if (aim.kind == AIM_LAND) {
        land_passenger(p, g, p->plan.step[0]);
        p->plan = (Plan){0};
        return;
    }
    Point way = p->plan.step[0];
    while (aim.kind == AIM_GO || aim.kind == AIM_BOARD || aim.kind == AIM_PASS) {
        bool alone = !enemy_beside(g, u->at);
        way = p->plan.step[0];
        Point past[PLAN_STEPS];
        int count = aim.kind == AIM_PASS ? way_past(p, g, past) : 1;
        if (count > 1 ? !unit_cross(g, unit, past, count) : !unit_move(g, unit, way.x, way.y)) break;
        p->plan.count -= count;
        memmove(p->plan.step, p->plan.step + count, p->plan.count * sizeof way);
        if (aim.kind == AIM_BOARD && unit_aboard(g, unit)) {
            int boat = unit_soldier_at(g, aim.at);
            p->news_count = 0;
            tell(p, "%s aboard, %d of %d.", unit_of(g, u)->name, unit_cargo_count(g, boat), unit_capacity(g->units[boat].type));
            focus_move(&p->focus, u->at);
            let_go(p);
            move_on(p, g);
            return;
        }
        if (!p->plan.count || g->event_count != events || (alone && enemy_beside(g, u->at))) break;      // something to think about
        aim = first_aim(p, g);
    }
    if (steps == 1) p->plan = (Plan){.step = {way}, .count = 1, .again = true};
    p->walks[unit] = (Walk){u->at, p->plan};
    if (p->plan.again && first_aim(p, g).kind != AIM_GO) p->plan = (Plan){0};
    look_along(p, g);
    if (!u->moves) move_on(p, g);
}

// --- Screens ---

static void update_menu(Player *p, Game *g)
{
    Menu *m = &p->menu;
    m->team = g->now;
    m->tab = book_place(p->screen) + 1;
    switch ((Screen)p->screen) {
    case SCREEN_ORDERS: menu_orders(m, g, p->selected); break;
    case SCREEN_CITY: if (p->built) menu_built(m, g, p->city); else menu_city(m, g, p->city); break;
    case SCREEN_RESEARCH: menu_research(m, g, p->learned); break;
    case SCREEN_GAME: menu_game(m, g); break;
    case SCREEN_WORLD: menu_world(m, g); break;
    case SCREEN_HISTORY: menu_history(m, g, p->show); break;
    case SCREEN_RIVALS: menu_rivals(m, g); break;
    case SCREEN_TALK: menu_talk(m, g, p->talk); break;
    case SCREEN_CITIES: menu_cities(m, g); break;
    case SCREEN_WONDERS: menu_wonders(m, g); break;
    case SCREEN_GOVERNMENT: menu_government(m, g); break;
    case SCREEN_HELP: menu_help(m); break;
    case SCREEN_ENDING: menu_ending(m, g); break;
    case SCREEN_STANDINGS: menu_standings(m, g); break;
    case SCREEN_LETTER:
        menu_clear(m, p->letter[0]);
        SAY(m->info[0], "%s", p->letter[1]);
        SAY(m->foot, p->offer < 0 ? "A:go on" : p->demand ? "A:pay  B:refuse" : "A:accept  B:refuse");
        if (p->speaker >= 0) m->team = p->speaker;
        break;
    case SCREEN_DISBAND:
        menu_clear(m, "Disband them?");
        SAY(m->info[0], "Your %s will be gone for good.", unit_of(g, &g->units[p->selected])->name);
        if (unit_cargo_count(g, p->selected)) SAY(m->info[1], "The %d aboard will drown.", unit_cargo_count(g, p->selected));
        SAY(m->foot, "A:disband  B:no");
        break;
    case SCREEN_MAP: return;
    }
    if (m->at >= 0) menu_move(m, 0);
}

static void write_letter(Player *p, int offer, const char *title, const char *text)
{
    SAY(p->letter[0], "%s", title);
    SAY(p->letter[1], "%s", text);
    p->offer = p->speaker = offer;
    p->demand = false;
    open_screen(p, SCREEN_LETTER);
}

static void talk_peace(Player *p, Game *g, int other)
{
    char text[MENU_WIDTH + 2];
    bool person = g->players[other].human;
    int price = g->players[other].offers >> g->now & 1 ? 0 : person ? PEACE_NEVER : ai_peace_price(g, other, g->now);
    if (price != PEACE_NEVER) peace_buy(g, g->now, other, price);
    else if (person) g->players[g->now].offers |= 1 << other;
    SAY(text, !at_war(g, g->now, other) ? "The %s accept. The war is over." : person ? "The %s will hear it on their turn." : "The %s refuse. The war goes on.", player_name(g, other));
    write_letter(p, -1, "Your offer of peace", text);
    p->speaker = other;
}

static void talk_join(Player *p, Game *g, int other, int foe)
{
    static const char *SAYS[JOIN_ANSWERS] = {
        [JOIN_YES] = "We will fight the %s with you.", [JOIN_STRANGERS] = "We have never met the %s.",
        [JOIN_BUSY] = "We have a war of our own.", [JOIN_TREATY] = "We have a treaty with the %s.",
        [JOIN_WARY] = "Take your army from our border first.", [JOIN_FAR] = "We cannot reach the %s.",
        [JOIN_WEAK] = "The %s are too strong for us both.", [JOIN_NO] = "We have no quarrel with the %s."};
    char title[MENU_WIDTH + 2], text[MENU_WIDTH + 2];
    JoinAnswer answer = ai_joins_war(g, other, g->now, foe);
    if (answer == JOIN_YES) war_declare(g, other, foe, CAUSE_NONE);
    SAY(title, "The %s answer", player_name(g, other));
    SAY(text, SAYS[answer], player_name(g, foe));
    write_letter(p, -1, title, text);
    p->speaker = other;
}

static void talk_gift(Player *p, Game *g, int other)
{
    static const char *THANKS[] = {[MOOD_HOSTILE] = "We take it, but we do not forget.", [MOOD_COOL] = "We thank you. Perhaps we misjudged you.",
                                   [MOOD_NEUTRAL] = "We thank you. This is kind.", [MOOD_FRIENDLY] = "We thank you, our friends!", [MOOD_ALLY] = "We thank you, our allies!"};
    char title[MENU_WIDTH + 2];
    if (!ties_give(g, g->now, other)) return;
    SAY(title, "The %s answer", player_name(g, other));
    write_letter(p, -1, title, THANKS[ties_mood(g, other, g->now)]);
    p->speaker = other;
}

static void talk_ally(Player *p, Game *g, int other, bool leave)
{
    char title[MENU_WIDTH + 2], text[MENU_WIDTH + 2];
    if (leave) ties_ally_end(g, g->now, other);
    else if (ai_accepts_ally(g, other, g->now)) ties_ally_make(g, g->now, other);
    else return;
    SAY(title, "The %s answer", player_name(g, other));
    if (leave) SAY(text, "So be it. A treaty holds for %d turns.", TRUCE_TURNS);
    else SAY(text, "Who attacks you will fight us both.");
    write_letter(p, -1, title, text);
    p->speaker = other;
}

static void talk(Player *p, Game *g, int value)
{
    int other = p->talk;
    if (value == TALK_PEACE) talk_peace(p, g, other);
    else if (value == TALK_GIFT) talk_gift(p, g, other);
    else if (value == TALK_ALLY || value == TALK_LEAVE) talk_ally(p, g, other, value == TALK_LEAVE);
    else if (value == TALK_WAR && war_allowed(g, g->now, other)) {
        char text[MENU_WIDTH + 2];
        war_declare(g, g->now, other, CAUSE_NONE);
        SAY(text, "You are now at war with the %s.", player_name(g, other));
        write_letter(p, -1, "War!", text);
        p->speaker = other;
    } else if (value >= TALK_JOIN) talk_join(p, g, other, value - TALK_JOIN);
}

static void choose(Player *p, Game *g)
{
    int value = p->menu.at >= 0 ? menu_value(&p->menu) : -1;
    switch ((Screen)p->screen) {
    case SCREEN_ORDERS: if (value >= 0) obey(p, g, value); break;
    case SCREEN_CITY:
        if (value < 0) break;
        city_set_item(g, p->city, value);
        p->made[p->city] = ITEM_NONE;
        p->screen = SCREEN_MAP;
        break;
    case SCREEN_RESEARCH:
        if (value < 0) break;
        g->players[g->now].researching = tree_start(g, g->now, value);
        p->learned[0] = 0;
        p->screen = SCREEN_MAP;
        break;
    case SCREEN_WORLD:                                      // to where the C-buttons have moved the view
        focus_move(&p->focus, (Point){p->focus.cam.x + 0.5f, p->focus.cam.y + 0.5f});
        p->screen = SCREEN_MAP;
        break;
    case SCREEN_RIVALS: if (value >= 0) { p->talk = value; open_screen(p, SCREEN_TALK); } break;
    case SCREEN_TALK: if (value >= 0) talk(p, g, value); break;
    case SCREEN_CITIES: if (value >= 0) open_city(p, g, value); break;
    case SCREEN_GAME:
        if (value == GAME_FOCUS) {
            g->players[g->now].focus = (g->players[g->now].focus + 1) % 3;
            player_count_income(g, g->now);         // so every screen shows it at once
        }
        if (value == GAME_NEXT) g->players[g->now].by_hand = !g->players[g->now].by_hand;
        if (value == GAME_MUSIC) settings.no_music = !settings.no_music;
        if (value == GAME_SOUNDS) settings.no_sounds = !settings.no_sounds;
        if (value == GAME_HINTS) { settings.hints = !settings.hints; settings.told[g->now] = 0; }
        if (value == GAME_WORK) g->players[g->now].hide_work = !g->players[g->now].hide_work;
        if (value == GAME_RESEARCH) open_research(p, g);
        if (value == GAME_GOVERNMENT) open_screen(p, SCREEN_GOVERNMENT);
        if (value == GAME_TITLE) p->quit = true;
        break;
    case SCREEN_GOVERNMENT:
        if (value < 0 || !government_change(g, g->now, value)) break;
        p->news_count = 0;
        tell(p, "%s begins in %d turn%s.", GOVERNMENT[value].name, g->players[g->now].changing, g->players[g->now].changing == 1 ? "" : "s");
        p->screen = SCREEN_MAP;
        break;
    case SCREEN_LETTER:
        if (p->offer >= 0 && p->demand) ties_demand_answer(g, p->offer, g->now, true);
        else if (p->offer >= 0 && at_war(g, g->now, p->offer)) peace_make(g, g->now, p->offer);
        else if (p->offer >= 0) ties_ally_make(g, g->now, p->offer);
        p->offer = -1;
        p->screen = SCREEN_MAP;
        break;
    case SCREEN_ENDING: case SCREEN_STANDINGS: p->screen = SCREEN_MAP; break;
    case SCREEN_HELP: case SCREEN_WONDERS: case SCREEN_HISTORY: case SCREEN_MAP: break;
    case SCREEN_DISBAND:
        unit_remove(g, p->selected);
        after_order(p, g);
        break;
    }
}

static void back(Player *p, Game *g)
{
    if (p->screen == SCREEN_LETTER && p->offer >= 0 && p->demand) ties_demand_answer(g, p->offer, g->now, false);
    else if (p->screen == SCREEN_LETTER && p->offer >= 0) {
        g->players[p->offer].offers &= ~(1 << g->now);
        g->players[p->offer].patience = PATIENCE_TURNS;
    }
    p->offer = -1;
    if (p->screen == SCREEN_RESEARCH) p->learned[0] = 0;        // it may still wait behind a letter
    if (p->screen == SCREEN_RESEARCH && p->from_book) open_screen(p, SCREEN_GAME);
    else if (p->from_end && p->screen == SCREEN_HISTORY) open_screen(p, SCREEN_ENDING);
    else if (p->screen == SCREEN_TALK) {                // back to the same line of the list
        open_screen(p, SCREEN_RIVALS);
        menu_rivals(&p->menu, g);
        for (int i = 0; i < p->menu.count; i++) if (p->menu.lines[i].value == p->talk) p->menu.at = i;
    }
    else {
        if (p->screen == SCREEN_WORLD) p->focus.panned = false;
        p->screen = SCREEN_MAP;
    }
}

// Someone else is about to win. That is too much for a line of news that may be missed, so
// each kind comes once as a letter, while something can still be done.
enum { WARNED_NEAR = 1, WARNED_LAND = 2, WARNED_LEAGUE = 4, WARNED_SHIP = 8 };
static bool warn_of_a_win(Player *p, const Game *g)
{
    for (int o = 0; o < g->player_count && g->win_kind == WIN_NONE; o++) {
        int kind = dominion_holds(g, o) ? WARNED_LAND : space_flying(g, o) ? WARNED_SHIP : league_leads(g, o) ? WARNED_LEAGUE : 0;
        if (o == g->now || !g->players[o].alive || !kind || p->warned[o] & kind) continue;
        bool known = g->players[g->now].relation[o] != UNMET;
        char title[MENU_WIDTH + 2], text[MENU_WIDTH + 2];
        int turns = kind == WARNED_LAND ? dominion_turns(g, o) : kind == WARNED_SHIP ? space_turns(g, o) : league_turns(g, o);
        p->warned[o] |= kind;
        SAY(title, "%s will win in %d turn%s!", known ? player_name(g, o) : "A stranger", turns, turns == 1 ? "" : "s");
        if (kind == WARNED_LAND) SAY(text, "By land: they hold %d%%. Take some from them.", g->players[o].land * 100 / (g->land ? g->land : 1));
        else if (kind == WARNED_SHIP) SAY(text, "Their ship has left. Take %s!", city_name(g, space_city(g, o)));
        else SAY(text, "By trade. A war with them shuts their offices.");
        write_letter(p, -1, title, text);
        if (known) p->speaker = o;
        return true;
    }
    return false;
}

// Things that need an answer, one at a time, whenever the map is showing.
static void raise_matters(Player *p, Game *g)
{
    if (p->screen != SCREEN_MAP || g->player_count < 1 || !g->players[g->now].human) return;
    if (g->win_kind != WIN_NONE && !p->ended) { p->ended = true; open_screen(p, SCREEN_ENDING); return; }
    if (g->player_count > 1 && !g->players[g->now].alive && !p->fallen) {
        p->fallen = true;
        write_letter(p, -1, "Your last city has fallen", "Watch the others, or leave: L opens the menu.");
        return;
    }
    if (p->war_from >= 0) {
        char title[MENU_WIDTH + 2], text[MENU_WIDTH + 2];
        int o = p->war_from;
        p->war_from = -1;
        if (at_war(g, g->now, o)) {
            SAY(title, "The %s declare war!", player_name(g, o));
            if (p->war_why != CAUSE_GRUDGE || ties_deed(g, o, g->now) < DEED_CROWD || !memory_words(g, o, text, sizeof text)) SAY(text, "%s", cause_words(p->war_why));
            write_letter(p, -1, title, text);
            p->speaker = o;
            return;
        }
    }
    if (warn_of_a_win(p, g)) return;
    for (int o = 0; o < g->player_count; o++)
        if ((g->players[o].offers >> g->now & 1) && g->players[o].alive) {
            char title[MENU_WIDTH + 2];
            bool war = at_war(g, g->now, o);
            if (!war && !ties_ally_allowed(g, g->now, o)) { g->players[o].offers &= ~(1 << g->now); continue; }
            SAY(title, war ? "The %s want peace" : "The %s want an alliance", player_name(g, o));
            write_letter(p, o, title, war ? "Will you end the war?" : "Who attacks one of us would then fight both.");
            return;
        }
    for (int o = 0; o < g->player_count; o++)
        if (ties_demands(g, o, g->now) && g->players[o].alive) {
            char title[MENU_WIDTH + 2], text[MENU_WIDTH + 2];
            int price = ties_demand_price(g, g->now);
            if (!price) { ties_demand_answer(g, o, g->now, false); continue; }
            SAY(title, "The %s want gold", player_name(g, o));
            SAY(text, "Pay us %d gold and we keep the peace. Or else!", price);
            write_letter(p, o, title, text);
            p->demand = true;
            return;
        }
    if (p->learned[0]) { open_research(p, g); return; }
    if (standings_due(g) && p->stood != g->turn) { p->stood = g->turn; open_screen(p, SCREEN_STANDINGS); }
}

// Moves a city's marker to the nearest place it can build that way on the screen.
static void hop_marker(Game *g, int city, Point way)
{
    const City *c = &g->cities[city];
    Point from = city_spot(c), best = from;
    int least = 1 << 20;
    for (int y = c->low.y - 1; y <= c->high.y + 1; y++)
        for (int x = c->low.x - 1; x <= c->high.x + 1; x++) {
            int right = (x - from.x) - (y - from.y), down = (x - from.x) + (y - from.y);
            int along = right * way.x + down * way.y, aside = abs(right * way.y - down * way.x);
            if (along <= 0 || aside > along * 2 || along + aside * 2 >= least || !city_can_build_at(g, city, (Point){x, y})) continue;
            least = along + aside * 2;
            best = (Point){x, y};
        }
    if (best.x != from.x || best.y != from.y) city_steer(g, city, best);
}

// Calls everyone who holds in a city, and starts with the first of them.
static void wake_city(Player *p, Game *g)
{
    int first = city_held(g, p->city, -1), rested = -1;
    for (int i = first; i >= 0; i = city_held(g, p->city, i)) {
        unit_order(g, i, ORDER_NONE);
        if (rested < 0 && g->units[i].moves) rested = i;
    }
    p->screen = SCREEN_MAP;
    select_unit(p, g, rested >= 0 ? rested : first);
}

static bool update_screen(Player *p, Game *g, Input in, float dt)
{
    // Sideways turns to the next tab, or does nothing in a list; diagonals still count as up or down.
    bool tree = p->screen == SCREEN_RESEARCH;
    int tab = book_place(p->screen);
    Point step = stepper_update(&p->stepper, (Point){tree || ((tab >= 0 || p->screen == SCREEN_CITY) && !in.dir.y) ? in.dir.x : 0, in.dir.y}, dt);
    if (tab >= 0 && step.x) open_screen(p, BOOK[(tab + step.x + BOOK_TABS) % BOOK_TABS].screen);
    if (p->screen == SCREEN_CITY && (step.x || (p->built && (in.b || in.a)))) {        // its other page; A and B also lead back
        if (p->built) show_makes(p, g);
        else p->built = true, p->menu.at = p->menu.top = 0;
        in.a = in.b = false;
    }
    if (in.z && (p->screen == SCREEN_WORLD || p->screen == SCREEN_ENDING)) open_screen(p, SCREEN_HISTORY);
    else if (in.z && p->screen == SCREEN_HISTORY) open_screen(p, SCREEN_WORLD);
    if (p->screen == SCREEN_HISTORY) p->show = (p->show + step.y + SHOWS) % SHOWS;
    update_menu(p, g);
    if (tree && (step.x || step.y)) p->menu.at = tree_move(p->menu.at, step);
    else if (step.y && p->menu.at >= 0) menu_move(&p->menu, step.y);
    if (p->screen == SCREEN_CITY) {
        City *c = &g->cities[p->city];
        Point hop = stepper_update(&p->marker, in.pan, dt);
        if (hop.x || hop.y) hop_marker(g, p->city, hop);
        if (in.r) city_buy(g, p->city);
        if (in.l && city_held(g, p->city, -1) >= 0) { wake_city(p, g); return false; }
        if (in.z) { c->automatic = !c->automatic; if (c->automatic && c->item == ITEM_NONE) city_set_item(g, p->city, ai_pick_item(g, p->city, false)), p->made[p->city] = ITEM_NONE; }
    }
    if (p->screen == SCREEN_CITY && p->unasked > 0) { p->unasked -= dt; in.a = false; }
    if (in.a) choose(p, g);
    else if (in.b || in.l) back(p, g);
    else if (in.start && p->screen == SCREEN_ENDING) p->quit = true;
    update_menu(p, g);
    return false;
}

static void press_a(Player *p, Game *g)
{
    if (p->selected >= 0) {
        open_screen(p, SCREEN_ORDERS);
        p->menu.trip_count = caravan_trips(g, p->selected, p->menu.trips, MENU_TRIPS);
        menu_orders(&p->menu, g, p->selected);
        while (p->menu.at < p->menu.count - 1 && !p->menu.lines[p->menu.at].on) p->menu.at++;     // the first that can be done
        return;
    }
    int unit = my_unit_at(g, p->focus.cursor), city = my_city_at(g, p->focus.cursor);
    if (city >= 0 && !answers_first(g, unit)) open_city(p, g, city);
    else if (unit >= 0) select_unit(p, g, unit);
}

// Rivals met while walking around during the player's own turn.
static void greet(Player *p, const Game *g)
{
    if (g->event_count < p->events_seen) p->events_seen = 0;
    for (; p->events_seen < g->event_count; p->events_seen++) {
        const Event *e = &g->events[p->events_seen];
        if (e->who == g->now) tell_find(p, g, e);
        if (e->kind == EVENT_MET && (e->who == g->now || e->other == g->now)) tell(p, "You meet the %s.", player_name(g, e->who == g->now ? e->other : e->who));
    }
}

// The city and orders screens have a list on the right, so what they are about goes to the left of it.
Camera player_camera(const Player *p)
{
    bool close = p->close && p->screen != SCREEN_CITY;          // a city shows all the land it can reach
    float aside = close ? p->aside / 2 : p->aside;
    return (Camera){p->focus.cam.x + ASIDE_X * aside, p->focus.cam.y + ASIDE_Y * aside, close};
}

// Puts the cursor on the next of the player's cities, or the one before. From open land it
// starts at the nearest.
static void visit_city(Player *p, const Game *g, int by)
{
    int from = my_city_at(g, p->focus.cursor), to = -1;
    if (from >= 0) {
        for (to = from; ; ) {
            to = (to + by + g->city_count) % g->city_count;
            if (g->cities[to].owner == g->now) break;               // at the latest, itself
        }
    } else {
        int nearest = 0;
        for (int i = 0; i < g->city_count; i++) {
            int dx = g->cities[i].center.x - p->focus.cursor.x, dy = g->cities[i].center.y - p->focus.cursor.y, away = dx * dx + dy * dy;
            if (g->cities[i].owner == g->now && (to < 0 || away < nearest)) to = i, nearest = away;
        }
    }
    if (to < 0) return;
    let_go(p);
    p->asked = 0;
    focus_move(&p->focus, g->cities[to].center);
}

// On the map the D-pad does not move anything: up and down come closer and go back, left and
// right go through the cities.
static Input take_pad(Player *p, const Game *g, Input in)
{
    Point tap = {p->pad.x ? 0 : in.pad.x, p->pad.y ? 0 : in.pad.y};
    p->pad = in.pad;
    if (p->screen != SCREEN_MAP || (!in.pad.x && !in.pad.y)) return in;
    in.dir = (Point){0};
    if (tap.y) p->close = tap.y < 0;
    else if (tap.x) visit_city(p, g, tap.x);
    return in;
}

static void pass_news(Player *p, float dt)
{
    if (p->news_time <= 0 || (p->news_time -= dt) > 0) return;
    p->news_count = p->news_count > NEWS_SHOWN ? p->news_count - NEWS_SHOWN : 0;
    if (!p->news_count) return;
    memmove(p->news, p->news + NEWS_SHOWN, p->news_count * sizeof p->news[0]);
    p->news_time = NEWS_SECONDS;
}

// A hint holds everything else until they have gone on from it, or turned them all off.
static bool read_tip(Player *p, Game *g, Input in, float dt)
{
    if (!p->tip && (p->tip = tip_due(p, g))) {
        p->tip_time = 0;
        tip_told(p, g, p->tip);
        if (p->screen != SCREEN_MAP) update_menu(p, g);      // it may only have opened just now
    }
    if (!p->tip) return false;
    if ((p->tip_time += dt) < TIP_WAIT) return true;
    if (in.z) {
        settings.hints = false;
        p->news_count = 0;
        tell(p, "No more hints. L, Realm brings them back.");
    }
    if (in.a || in.b || in.r || in.l || in.z || in.start) p->tip = TIP_NONE;
    return true;
}

bool player_update(Player *p, Game *g, Input in, float dt)
{
    if (p->screen == SCREEN_MAP && !p->tip) pass_news(p, dt);           // nobody can read it under a list
    if (p->selected >= 0 && (!g->units[p->selected].active || g->units[p->selected].owner != g->now)) let_go(p);
    greet(p, g);
    raise_matters(p, g);
    if (read_tip(p, g, in, dt)) return false;
    in = take_pad(p, g, in);
    bool city = p->screen == SCREEN_CITY;           // there the C-buttons move the marker
    focus_update(&p->focus, city ? (Point){0} : in.pan, dt);
    p->aside += ((city || p->screen == SCREEN_ORDERS ? 1 : -1) * dt) / ASIDE_TIME;      // both have a list on the right
    p->aside = p->aside < 0 ? 0 : p->aside > 1 ? 1 : p->aside;
    if (p->screen != SCREEN_MAP) return update_screen(p, g, in, dt);

    bool held_over = wait_to_move_on(p, g, in, dt);
    // A direction pressed together with A counts at once.
    bool at_once = in.a && (in.dir.x || in.dir.y) && (p->stepper.fresh || !(p->stepper.dir.x || p->stepper.dir.y));
    Point step = stepper_update(&p->stepper, in.dir, dt);
    step = screen_to_map(at_once ? in.dir : step);
    bool ends = in.start || (in.r && p->asked > ASK_WAIT);
    if ((step.x || step.y) && !held_over) {
        if (p->selected >= 0) add_step(p, g, step);
        else focus_move(&p->focus, (Point){p->focus.cursor.x + step.x, p->focus.cursor.y + step.y});
        p->asked = 0;
    }
    if (!in.dir.x && !in.dir.y) p->pushed = false;
    if (p->asked > 0) {
        p->asked += dt;
        if (in.b) {                             // round again, to whoever was passed over
            memset(p->passed_units, 0, sizeof p->passed_units);
            p->passed_cities = 0;
        }
        if (in.a || in.b || in.l || in.start || ends) p->asked = 0;
    } else if (in.b) {
        if (aiming(p)) undo_step(p, g);
        else let_go(p);
    }
    // One thing at a time, or a button could undo what another just opened.
    if (in.b || ends) {}
    else if (in.a && p->selected >= 0 && aiming(p)) go_there(p, g);
    else if (in.a) press_a(p, g);
    else if (in.l) open_screen(p, SCREEN_GAME);
    else if (in.z && p->selected >= 0) obey(p, g, unit_is_civilian(g->units[p->selected].type) ? DO_SKIP : DO_FORTIFY);
    else if (in.z) focus_move(&p->focus, (Point){lroundf(p->focus.cam.x), lroundf(p->focus.cam.y)});       // the cursor comes to where they look
    else if (in.r && p->asked <= 0) go_around(p, g);
    update_menu(p, g);
    return ends;
}

const Menu *player_menu(const Player *p)
{
    return p->screen == SCREEN_MAP ? NULL : &p->menu;
}

// --- News ---

static bool is_capital(const Game *g, int city) { return player_capital(g, g->cities[city].name / 16) == city; }

static bool for_the_ship(int item) { return ITEM_IS_PART(item) || item == ITEM_BUILDING(B_LAUNCH); }

// What this player should know about, out of everything that happened.
static bool concerns(const Event *e, int player)
{
    return e->who == player || (e->other == player && e->kind != EVENT_BUILT) || e->kind == EVENT_CAPTURE || e->kind == EVENT_DESTROYED || e->kind == EVENT_WAR || e->kind == EVENT_ALLIED ||
           e->kind == EVENT_LEAGUE || e->kind == EVENT_LAUNCH || e->kind == EVENT_SHIP_LOST || (e->kind == EVENT_BUILT && (ITEM_IS_WONDER(e->what) || for_the_ship(e->what)));
}

int player_made(const Player *p, const Game *g) { return g->cities[p->city].item == ITEM_NONE ? p->made[p->city] : ITEM_NONE; }

void player_hear(Player *p, const Game *g, int player)
{
    for (int i = 0; i < g->event_count; i++) {
        const Event *e = &g->events[i];
        if (e->kind == EVENT_CAPTURE) p->made[e->what] = ITEM_NONE;
        if (!concerns(e, player)) continue;
        if (e->kind == EVENT_BUILT && e->who == player) p->made[e->other] = e->what;
        if (p->heard_count == MAX_EVENTS) memmove(p->heard, p->heard + 1, sizeof p->heard - sizeof p->heard[0]), p->heard_count--;
        p->heard[p->heard_count++] = g->events[i];
    }
}

#define LAND_NEAR 10                // percent of the land short of a win, when it is worth a word
#define ENEMY_NEAR 3                // tiles from the middle of a city
// Enemies in sight of a city, once until they have gone, and anyone who will soon win by land.
static void tell_of_enemies(Player *p, const Game *g)
{
    uint64_t near = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner >= g->player_count || !at_war(g, g->now, u->owner) || !unit_is_soldier(u->type) || !(g->tiles[u->at.y][u->at.x].visible >> g->now & 1)) continue;
        for (int c = 0; c < g->city_count; c++) {
            Point m = g->cities[c].center;
            if (g->cities[c].owner != g->now || near >> c & 1 || abs(m.x - u->at.x) > ENEMY_NEAR || abs(m.y - u->at.y) > ENEMY_NEAR) continue;
            near |= 1ull << c;
            if (!(p->alarmed >> c & 1)) tell(p, "%s near %s%s", player_name(g, u->owner), city_name(g, c), city_has(&g->cities[c], B_WALLS) ? "!" : ": no Walls!");
        }
    }
    p->alarmed = near;
    for (int o = 0; o < g->player_count && g->win_kind == WIN_NONE; o++) {
        int bar = players_dominion(g), part = g->players[o].land * 100 / (g->land ? g->land : 1);
        if (o == g->now || p->warned[o] & WARNED_NEAR || g->players[g->now].relation[o] == UNMET || part < bar - LAND_NEAR || dominion_holds(g, o)) continue;
        p->warned[o] |= WARNED_NEAR;
        tell(p, "%s hold %d%% of the land. %d%% wins.", player_name(g, o), part, bar);
    }
}

#define SHIP_NEAR 3                 // turns before it arrives, when everyone is told again
void player_news(Player *p, const Game *g)
{
    player_hear(p, g, g->now);
    p->news_count = 0;
    p->events_seen = g->event_count;
    memset(p->passed_units, 0, sizeof p->passed_units);
    p->passed_cities = 0;
    if (p->selected >= 0 && g->units[p->selected].order != ORDER_NONE) let_go(p);
    if (p->selected >= 0) take_unit(p, g, p->selected);
    p->moving_on = p->asked = 0;
    move_on(p, g);                          // what to study comes before that: see raise_matters
    if (g->player_count < 1) { p->heard_count = 0; return; }
    for (int o = 0; o < g->player_count && g->win_kind == WIN_NONE; o++) {
        int left = league_turns(g, o);
        if (league_leads(g, o) && left <= SHIP_NEAR) {
            if (o == g->now) tell(p, "Your Trade League wins in %d turn%s.", left, left == 1 ? "" : "s");
            else tell(p, "%s Trade League: %d turn%s left!", g->players[g->now].relation[o] == UNMET ? "A stranger's" : player_name(g, o), left, left == 1 ? "" : "s");
        }
        left = dominion_turns(g, o);
        if (dominion_holds(g, o)) {
            if (o == g->now) tell(p, "Hold your land %d more turn%s to win!", left, left == 1 ? "" : "s");
            else if (g->players[g->now].relation[o] == UNMET) tell(p, "A stranger wins by land in %d turn%s!", left, left == 1 ? "" : "s");
            else tell(p, "%s win by land in %d turn%s!", player_name(g, o), left, left == 1 ? "" : "s");
        }
        left = space_turns(g, o);
        if (left < 1 || left > SHIP_NEAR) continue;
        if (o == g->now) tell(p, "Your ship arrives in %d turn%s.", left, left == 1 ? "" : "s");
        else tell(p, "%s ship: %d turn%s left! Take %s!", g->players[g->now].relation[o] == UNMET ? "A stranger's" : player_name(g, o), left, left == 1 ? "" : "s", city_name(g, space_city(g, o)));
    }
    tell_of_enemies(p, g);
    // What touches the player most comes first.
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < p->heard_count; i++) {
            const Event *e = &p->heard[i];
            bool mine = e->who == g->now, on_me = e->other == g->now && e->kind != EVENT_BUILT;
            bool known = e->who < MAX_PLAYERS && g->players[g->now].relation[e->who] != UNMET;
            const char *who = player_name(g, e->who);
            if (pass == 0) {
                if (e->kind == EVENT_CAPTURE && on_me) tell(p, "The %s take %s!", who, city_name(g, e->what));
                if (e->kind == EVENT_SACKED && on_me) tell(p, "Raiders sack %s: %d gold lost!", city_name(g, e->what), e->extra);
                if (mine) tell_find(p, g, e);
                if (e->kind == EVENT_WAR && on_me && !e->extra && !g->players[e->who].human) p->war_from = e->who, p->war_why = e->what;
                else if (e->kind == EVENT_WAR && on_me) tell(p, e->extra ? "The %s join their ally against you!" : "The %s declare war on you!", who);
                if (e->kind == EVENT_ALLIED && (mine || on_me)) tell(p, "The %s are your allies.", player_name(g, mine ? e->other : e->who));
                if (e->kind == EVENT_ALLY_LEFT && on_me) tell(p, "The %s end the alliance!", who);
                if (e->kind == EVENT_WARY && on_me) tell(p, "The %s are wary of your army.", who);
                if (e->kind == EVENT_PEACE && (mine || on_me)) tell(p, "You are at peace with the %s.", player_name(g, mine ? e->other : e->who));
                if (e->kind == EVENT_MET && (mine || on_me)) tell(p, "You meet the %s.", player_name(g, mine ? e->other : e->who));
                if (e->kind == EVENT_FIGHT && on_me) tell(p, e->extra ? "%s beat your %s." : "%s fail against your %s.", who, e->foe == NOBODY ? "townsfolk" : unit_info(g, e->other, e->foe)->name);
                if (e->kind == EVENT_PRESENT && on_me) tell(p, "The %s send you %d gold.", who, e->extra * 10);
                if (e->kind == EVENT_SHUT_OUT && on_me) tell(p, "%s land shuts: %s sent out.", who, unit_info(g, e->other, e->what)->name);
                if (e->kind == EVENT_SEIZED && on_me) tell(p, "The %s seize your %s.", who, unit_info(g, e->other, e->what)->name);
                if (e->kind == EVENT_SHOT && on_me && e->extra) tell(p, "%s destroy your %s.", who, e->foe == NOBODY ? "townsfolk" : unit_info(g, e->other, e->foe)->name);
                if (e->kind == EVENT_SHOT_DOWN && mine) tell(p, "You shoot down a %s!", unit_info(g, e->who, e->what)->name);
                if (e->kind == EVENT_SHOT_DOWN && on_me) tell(p, "%s shoot down your %s.", who, unit_info(g, e->other, e->what)->name);
                if (e->kind == EVENT_RANK && mine) tell(p, RANK_NEWS, unit_info(g, e->who, e->what)->name, rank_name(e->extra), e->extra == RANK_ELITE ? ELITE_PERCENT : VETERAN_PERCENT);
                if (e->kind == EVENT_BROKE && mine && !e->extra) tell(p, "No gold: %s disbanded.", unit_info(g, e->who, e->what)->name);
                if (e->kind == EVENT_BROKE && mine && e->extra) tell(p, "No gold: %s sold in %s.", building_info(g, e->who, e->what)->name, city_name(g, e->foe));
                if (e->kind == EVENT_FULL && mine) tell(p, "%s waits: too many units.", city_name(g, e->what));
                if (e->kind == EVENT_FEW && mine) tell(p, "%s: Settlers wait for %d people.", city_name(g, e->what), SETTLER_CITY_MIN);
                if (e->kind == EVENT_COVERED && mine) tell(p, "%s built over a %s.", city_name(g, e->what), built_name(&(Tile){.terrain = e->foe, .post = e->extra}));
                if (e->kind == EVENT_GREAT && mine) tell(p, "A great person is born in %s!", city_name(g, e->what));
                if (e->kind == EVENT_BEATEN && mine) tell(p, "Too late: %s gets %d gold.", city_name(g, e->foe), e->extra);
                if (e->kind == EVENT_BUILT && !mine && ITEM_IS_WONDER(e->what)) {
                    if (known) tell(p, "The %s build the %s!", who, item_name(g, e->who, e->what));
                    else tell(p, "Someone has built the %s!", item_name(g, e->who, e->what));
                }
                if (e->kind == EVENT_BUILT && !mine && e->what == ITEM_BUILDING(B_LAUNCH)) {
                    if (known) tell(p, "%s has a Launch Site! (%s)", city_name(g, e->other), who);
                    else tell(p, "Someone has built a Launch Site!");
                }
                if (e->kind == EVENT_BUILT && !mine && ITEM_IS_PART(e->what)) tell(p, "%s: %s ready, %d of %d", known ? who : "Someone", item_name(g, e->who, e->what), space_count(g, e->who), SHIP_PARTS);
                if (e->kind == EVENT_OFFICE && mine) tell(p, "Trade office in %s (%d of %d)", city_name(g, e->what), league_offices(g, e->who), league_needed(g, e->who));
                if (e->kind == EVENT_OFFICE && on_me) tell(p, "%s office in %s: +%d gold", who, city_name(g, e->what), OFFICE_HOST_GOLD);
                if (e->kind == EVENT_LEAGUE && mine) tell(p, "You lead the Trade League! Keep it %d turns.", league_turns(g, e->who));
                if (e->kind == EVENT_LEAGUE && !mine) tell(p, "%s lead%s the Trade League: %d turns!", known ? who : "Someone", known ? "" : "s", league_turns(g, e->who));
                if (e->kind == EVENT_LAUNCH && mine) tell(p, "Your ship has left! Hold %s %d turns.", city_name(g, space_city(g, e->who)), space_turns(g, e->who));
                if (e->kind == EVENT_LAUNCH && !mine) tell(p, "%s ship has left: %d turns to go!", known ? who : "A stranger's", space_turns(g, e->who));
                if (e->kind == EVENT_SHIP_LOST && mine) tell(p, "Your ship is lost with its launch site!");
                if (e->kind == EVENT_SHIP_LOST && !mine) tell(p, "%s ship is lost!", known ? who : "A stranger's");
                if (e->kind == EVENT_GOVERNMENT && mine) tell(p, "Your people now live under %s.", GOVERNMENT[e->what].name);
                for (int i = 0; i < GOVERNMENTS && e->kind == EVENT_TECH && mine; i++)
                    if (GOVERNMENT[i].tech == e->what) tell(p, "You can now choose %s: see the menu", GOVERNMENT[i].name);
                if (e->kind == EVENT_FIRST && mine) tell_first(p, g, e->what);
                for (int good = GOOD_LATE; good < GOODS && e->kind == EVENT_TECH && mine; good++)
                    if (good_tech(good) == e->what) tell(p, "You can now see %s in the land.", good_name(good));
                if (e->kind == EVENT_TECH && mine) SAY(p->learned, "Learned: %s", TECHNOLOGIES[e->what].name);
            } else {
                if (e->kind == EVENT_CAPTURE && !mine && known && is_capital(g, e->what)) {
                    if (player_capitals(g, e->who) == g->player_count - 1 && g->player_count > 2) tell(p, "The %s need one more capital to win!", who);
                    else if (!on_me) tell(p, "The %s take the capital %s.", who, city_name(g, e->what));
                }
                if (e->kind == EVENT_BUILT && mine) tell(p, "%s: %s ready", city_name(g, e->other), item_name(g, e->who, e->what));
                if (e->kind == EVENT_DESTROYED && !mine && known) tell(p, "The %s are no more.", who);
                bool ally = e->other < MAX_PLAYERS && ties_allied(g, g->now, e->other);
                if (e->kind == EVENT_WAR && !on_me && !mine && known) tell(p, ally ? "The %s attack your ally!" : "The %s attack the %s.", who, player_name(g, e->other));
                if (e->kind == EVENT_ALLIED && !on_me && !mine && known && g->players[g->now].relation[e->other] != UNMET) tell(p, "The %s and the %s are allies.", who, player_name(g, e->other));
            }
        }
    p->heard_count = 0;
    ask_what_to_study(p, g);
}

// --- Hints ---

// True if the unit could step somewhere with this many moves.
static bool can_step(const Game *g, int unit, int moves)
{
    Point at = g->units[unit].at;
    for (int v = -1; v <= 1; v++)
        for (int u = -1; u <= 1; u++) {
            Point to = {at.x + u, at.y + v};
            int cost = unit_step_cost(g, unit, to);
            if ((u || v) && cost && cost <= moves && (unit_can_step(g, unit, to) || unit_can_pass(g, unit, to))) return true;
        }
    return false;
}

// The land under a worker, and what could be done there.
static const char *worker_hint(const Game *g, int unit)
{
    static char does[MENU_WIDTH + 2];
    const Unit *u = &g->units[unit];
    const Tile *t = &g->tiles[u->at.y][u->at.x];
    if (!u->moves) return "";
    if (land_needs_work(g, u->at)) { SAY(does, "A:build a %s  ", improve_name(t)); return does; }
    if (!t->density && land_for_houses(g, u->at)) return "Houses will go here  ";
    return t->density || t->improved || t->fort ? "Go to marked land  " : "Nobody works here  ";
}

static bool can_land_someone(const Game *g, int boat)
{
    Point at = g->units[boat].at;
    for (int y = at.y - 1; y <= at.y + 1; y++)
        for (int x = at.x - 1; x <= at.x + 1; x++) {
            if (!map_inside(x, y) || g->tiles[y][x].sea) continue;
            int who = passenger_for(g, boat, (Point){x, y});
            if (who >= 0 && g->units[who].moves) return true;
        }
    return false;
}

// Somebody to capture at the end of the way, or -1. Scouts take nobody.
static int capture_at(const Player *p, const Game *g, Aim aim)
{
    if (p->selected < 0 || aim.kind != AIM_GO || !(g->tiles[aim.at.y][aim.at.x].visible >> g->now & 1)) return -1;
    int type = g->units[p->selected].type, other = unit_civilian_at(g, aim.at);
    return other >= 0 && !unit_is_civilian(type) && type != U_SCOUT && !unit_is_boat(type) && !unit_is_plane(type) && at_war(g, g->now, g->units[other].owner) ? other : -1;
}

// "{ 5 } 3 ` 1 | 10": hud.c draws the signs. Moves are those it has left, but what it has each turn for someone else's.
static void unit_worth(const Game *g, const Unit *u, char *out, int size)
{
    const UnitInfo *t = unit_of(g, u);
    if (unit_is_plane(u->type)) say_words(out, size, "{ %d } %d \\ %d | %d", t->attack, t->defense, t->range, HEALTH - u->damage);
    else say_words(out, size, "{ %d } %d ` %d | %d", t->attack, t->defense, u->owner == g->now ? u->moves : t->moves, HEALTH - u->damage);
}

// Someone else's unit, with all that can be seen of it. What does not fit is left out, the least needed first.
static void their_unit(const Game *g, int unit, char *out, int size)
{
    const Unit *u = &g->units[unit];
    const UnitInfo *t = unit_of(g, u);
    const Tile *here = &g->tiles[u->at.y][u->at.x];
    Rank rank = unit_rank(u);
    char name[MENU_WIDTH], where[24] = "", worth[24], full[96];
    SAY(name, "%s%s %s%s", player_name(g, u->owner), u->owner == WILD ? ":" : "", t->name, squad_word(u));
    if (unit_is_civilian(u->type)) {
        say_words(out, size, at_war(g, g->now, u->owner) ? "%s: can be captured" : "%s  ` %d", name, t->moves);
        return;
    }
    if (here->density) SAY(where, " in %s", city_name(g, here->city));
    unit_worth(g, u, worth, sizeof worth);
    for (int less = 0; less < 3; less++) {
        snprintf(full, sizeof full, "%s%s  %s%s%s", name, less < 2 ? where : "", worth, rank && !less ? "  " : "", rank && !less ? rank_name(rank) : "");
        if (strlen(full) <= MENU_WIDTH) break;
    }
    say_words(out, size, "%s", full);
}

const char *player_hint(const Player *p, const Game *g)
{
    static char hint[MENU_WIDTH + 2];
    if (p->asked > 0) return units_waiting(g) || idle_cities(g) ? "R:end the turn  B:go round again" : "R:end the turn  B:not yet";
    if (p->plan.count > 1) switch ((AimKind)player_aim(p, g).kind) {          // B takes back one step at a time
    case AIM_NONE: break;
    case AIM_FAR: return "Too few moves for that  B:undo";
    case AIM_PEACE: return "At peace  B:undo";
    case AIM_BORDER: return "Their border is closed  B:undo";
    case AIM_NO: return "They can't go there  B:undo";
    case AIM_PASS: return "Go on past them  B:undo";
    case AIM_ATTACK: return "A:walk up to them  B:undo";
    default: return "A:go  B:undo";
    }
    switch ((AimKind)player_aim(p, g).kind) {
    case AIM_NONE: break;
    case AIM_GO: return capture_at(p, g, player_aim(p, g)) >= 0 ? "A:capture  B:cancel" : "A:move  B:cancel";
    case AIM_BOARD: return "A:go aboard  B:cancel";
    case AIM_LAND: return "A:land here  B:cancel";
    case AIM_ATTACK: return is_flying(p, g) ? "A:strike  B:cancel" : unit_of(g, &g->units[p->selected])->range > 1 ? "A:shoot  B:cancel" : "A:attack  B:cancel";
    case AIM_LOOK: return "A:fly there and look  B:cancel";
    case AIM_FULL: return "No room for more planes  B:cancel";
    case AIM_FAR: return is_flying(p, g) ? "It flew already this turn  B:cancel" : "Too few moves for that  B:cancel";
    case AIM_PEACE: return "At peace. L:menu to declare war";
    case AIM_BORDER: return "Closed: only friends and caravans pass";
    case AIM_NO: return "They can't go there  B:cancel";
    case AIM_PASS: return "Go on past them  B:cancel";
    }
    const char *next = next_hint(p, g), *does = "";
    if (p->selected >= 0) {
        const Unit *u = &g->units[p->selected];
        bool can_found = unit_can_found(g, p->selected), settler = u->type == U_SETTLER;
        if (is_flying(p, g)) does = u->moves ? "Point where to fly  " : "";
        else if (!can_step(g, p->selected, unit_full_moves(g, u->type, u->owner)) && !unit_cargo_count(g, p->selected)) does = can_found ? "No way out  A:orders  " : "No way out  ";
        else if (can_land_someone(g, p->selected)) does = "Point at shore to land  ";
        else if (can_found) does = "A:orders, found city  ";
        else if (!u->moves) does = "";
        else if (u->type == U_WORKER) does = worker_hint(g, p->selected);
        else if (u->type == U_CARAVAN) does = "A:orders, trade  ";
        else does = settler ? "Can't settle here  " : "A:orders  ";
    } else {
        int unit = my_unit_at(g, p->focus.cursor);
        if (answers_first(g, unit)) does = g->units[unit].type == U_SETTLER ? "A:move settler  " : "A:select  ";
        else if (my_city_at(g, p->focus.cursor) >= 0) {             // the cursor may only have stayed here
            SAY(hint, "%s  A:city", next);
            return hint;
        }
        else if (unit >= 0) does = "A:select  ";
    }
    SAY(hint, "%s%s", does, next);
    return hint;
}

void player_info(const Player *p, const Game *g, char *out, int size)
{
    Aim aim = player_aim(p, g);
    if (p->asked > 0) {
        int units = units_waiting(g), cities = idle_cities(g);
        if (units) say_words(out, size, "Next turn?  %d unit%s can still move", units, units == 1 ? "" : "s");
        else if (cities) say_words(out, size, "Next turn?  %d cit%s nothing to make", cities, cities == 1 ? "y has" : "ies have");
        else say_words(out, size, "Next turn?  Everyone has their orders");
        return;
    }
    if (aim.kind == AIM_ATTACK) {
        const UnitInfo *t = unit_of(g, &g->units[p->selected]);
        int foe = unit_soldier_at(g, aim.at), odds = combat_odds(g, p->selected, aim.at);
        const char *name = foe >= 0 ? unit_of(g, &g->units[foe])->name : "the townsfolk";
        int shooter, other = foe >= 0 ? g->units[foe].owner : g->cities[g->tiles[aim.at.y][aim.at.x].city].owner;
        bool guns = is_flying(p, g) && air_guns(g, other, aim.at, &shooter);
        if (t->range > 1) say_words(out, size, guns ? "%s at %s: %d of 10. They shoot back" : "%s at %s: about %d of 10 damage", t->name, name, (odds + 5) / 10);
        else if (foe < 0) say_words(out, size, "%s: %d%% to take %s", t->name, odds, city_name(g, g->tiles[aim.at.y][aim.at.x].city));
        else say_words(out, size, "%s against %s: %d%% to win", t->name, name, odds);
        return;
    }
    int prize = capture_at(p, g, aim), foreign = aim.kind == AIM_PEACE && (g->tiles[aim.at.y][aim.at.x].visible >> g->now & 1) ? unit_at(g, aim.at) : -1;
    if (prize >= 0) {
        const Unit *u = &g->units[prize];
        say_words(out, size, "Capture the %s%s", unit_of(g, u)->name, u->type == U_SETTLER ? ": they become workers" : ": they will be yours");
        return;
    }
    if (foreign >= 0 && g->units[foreign].owner != g->now) { their_unit(g, foreign, out, size); return; }
    static const char *DOING[] = {"", "  holding", "  building", "  road", "  automatic", "  resting", "  on the way", "  road to city", "  building", "  off to trade", "  to a wonder", "  building", "  railroad"};
    Point at = p->focus.cursor;
    const Tile *t = &g->tiles[at.y][at.x];
    int unit = p->selected >= 0 ? p->selected : my_unit_at(g, at);
    if (unit < 0 && (t->visible >> g->now & 1)) unit = unit_at(g, at);
    bool intruder = unit >= 0 && t->density && g->units[unit].owner != g->cities[t->city].owner;
    if (unit >= 0 && g->units[unit].owner != g->now) their_unit(g, unit, out, size);
    else if (unit >= 0 && (p->selected >= 0 || !t->density || intruder)) {
        const Unit *u = &g->units[unit];
        Rank rank = unit_rank(u);
        char worth[24], aboard[16] = "";
        unit_worth(g, u, worth, sizeof worth);
        if (unit_cargo_count(g, unit)) SAY(aboard, "  %d aboard", unit_cargo_count(g, unit));
        if (u->type == U_WORKER && p->selected >= 0) {
            char gives[MENU_WIDTH + 2];
            const Tile *here = &g->tiles[u->at.y][u->at.x];
            yield_words(gives, sizeof gives, improve_yield(g, u->owner, here, false));
            if (here->density && u->order == ORDER_FORTIFY) say_words(out, size, "%s  helping in town", unit_of(g, u)->name);
            else if (here->density) say_words(out, size, "%s  ` %d  Can't build on houses", unit_of(g, u)->name, u->moves);
            else if (here->improved || here->fort) say_words(out, size, "%s  ` %d", unit_of(g, u)->name, u->moves);
            else say_words(out, size, "%s  ` %d  A %s: +%s", unit_of(g, u)->name, u->moves, improve_name(here), gives);
        }
        else if (unit_is_civilian(u->type)) say_words(out, size, "%s  ` %d%s", unit_of(g, u)->name, u->moves, DOING[u->order]);
        else if (unit_is_plane(u->type)) say_words(out, size, "%s  %s  %s%s", unit_of(g, u)->name, worth, u->moves ? "Ready to fly" : "Flew this turn", DOING[u->order]);
        else if ((unit_capacity(u->type) || u->type == U_CARRIER) && u->order == ORDER_NONE) say_words(out, size, "%s %s%s", unit_of(g, u)->name, worth, aboard);
        else if (unit_capacity(u->type) || u->type == U_CARRIER) say_words(out, size, "%s %s%s%s", unit_of(g, u)->name, worth, aboard, DOING[u->order]);
        else if (rank && u->order == ORDER_NONE) say_words(out, size, "%s%s  %s  %s", unit_of(g, u)->name, squad_word(u), worth, rank_name(rank));
        else say_words(out, size, "%s%s  %s%s", unit_of(g, u)->name, squad_word(u), worth, DOING[u->order]);
    } else if ((t->seen >> g->now & 1) && t->density) {
        const City *c = &g->cities[t->city];
        if (c->owner != g->now) say_words(out, size, "%s, %s city%s", city_name(g, t->city), player_name(g, c->owner), league_office(g, g->now, t->city) ? league_open(g, g->now, t->city) ? "  Your office" : "  Office shut" : "");
        else {
            int turns = c->item == ITEM_NONE || c->item == ITEM_WEALTH ? -1 : city_turns_to_make(g, t->city, c->item);
            int n = snprintf(out, size, "%s %d: %s", city_name(g, t->city), c->population, c->item == ITEM_NONE ? "making nothing" : item_name(g, c->owner, c->item));
            if (turns > 0 && n < size) snprintf(out + n, size - n, ", %d turn%s", turns, turns == 1 ? "" : "s");
        }
    } else if (!(t->seen >> g->now & 1)) say_words(out, size, "Unexplored");
    else if (t->hut) say_words(out, size, "A village, with a gift for the first to come");
    else if (t->camp) say_words(out, size, "Raiders come from here. Clear it for %d gold", CAMP_GOLD);
    else if (good_seen(g, g->now, t)) say_words(out, size, "%s", good_help(good_seen(g, g->now, t)));
    else if (border_closed(g, land_holder(g, at.x, at.y), g->now)) say_words(out, size, t->sea ? "%s waters: closed to boats" : "%s land: closed to all but caravans", player_name(g, land_holder(g, at.x, at.y)));
    else if (t->worked && t->city != NO_CITY) say_words(out, size, "%s works this land", city_name(g, t->city));
    else say_words(out, size, "%s", map_buildable(g, at.x, at.y) ? "Nobody works this land" : "");
}

LandView player_land(const Player *p, const Game *g)
{
    if (p->selected >= 0) {
        const Unit *u = &g->units[p->selected];
        Aim aim = player_aim(p, g);
        return (LandView){.mode = u->type == U_WORKER ? LAND_WORK : u->type == U_SETTLER ? LAND_SETTLE : LAND_PLAIN, .around = aim.kind ? aim.at : u->at};
    }
    int city = p->screen == SCREEN_CITY ? p->city : -1;
    return city >= 0 ? (LandView){.mode = LAND_CITY, .city = city} : (LandView){0};
}

bool player_card(const Player *p, const Game *g, TileCard *out)
{
    return p->screen == SCREEN_MAP && land_card(g, player_aim(p, g).kind ? player_aim(p, g).at : p->focus.cursor, out);
}
