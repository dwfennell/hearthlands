#include <stdlib.h>
#include <string.h>
#include "player.h"

#include <stdarg.h>
#include <stdio.h>
#include "names.h"
#include "../rules/government.h"
#include "../rules/great.h"
#include "../rules/wild.h"
#include "../rules/ai.h"
#include "../rules/city.h"
#include "../rules/combat.h"
#include "../rules/map.h"
#include "../rules/players.h"
#include "../rules/roads.h"
#include "tree.h"
#include "../rules/rules.h"
#include "../rules/units.h"

#define SAY(where, ...) snprintf(where, sizeof where, __VA_ARGS__)

#define MOVE_ON_WAIT 0.4f           // to see what the last unit did
#define ASIDE_TIME 0.2f
#define ASIDE_X 3.25f               // in tiles: 76 pixels to the left and 14 up
#define ASIDE_Y -1.5f

static void tell(Player *p, const char *format, ...) __attribute__((format(printf, 2, 3)));
static void tell(Player *p, const char *format, ...)
{
    if (p->news_count == NEWS_LINES) return;
    va_list args;
    va_start(args, format);
    vsnprintf(p->news[p->news_count++], sizeof p->news[0], format, args);
    va_end(args);
    p->news_time = NEWS_SECONDS;
}

void player_tell(Player *p, const char *message) { tell(p, "%s", message); }

static void select_unit(Player *p, const Game *g, int unit)
{
    if (unit < 0) return;
    p->selected = unit;
    focus_move(&p->focus, g->units[unit].at);
}

static void move_on(Player *p, const Game *g) { p->moving_on = g->players[g->now].by_hand ? 0 : MOVE_ON_WAIT; }

// The menu is a book: one screen for each tab, in this order.
static const struct { uint8_t screen; const char *name; } BOOK[BOOK_TABS] = {
    {SCREEN_GAME, "Realm"}, {SCREEN_CITIES, "Cities"}, {SCREEN_RIVALS, "Rivals"}, {SCREEN_WONDERS, "Wonders"}, {SCREEN_GOVERNMENT, "Rule"}, {SCREEN_HELP, "Help"}};

const char *book_tab(int tab) { return BOOK[tab].name; }

static int book_place(int screen)       // or -1 for the other screens
{
    for (int i = 0; i < BOOK_TABS; i++) if (BOOK[i].screen == screen) return i;
    return -1;
}

static void open_screen(Player *p, Screen screen)
{
    p->from_book = p->screen == SCREEN_GAME && screen == SCREEN_RESEARCH;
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
    return next_city(p, g) >= 0 ? "R:next city" : next_unit(p, g) >= 0 ? "R:next unit" : "START:end turn";
}

void player_start(Player *p, const Game *g)
{
    *p = (Player){.selected = -1, .offer = -1};
    if (next_city(p, g) >= 0) move_on(p, g);
    int unit = unit_next_waiting(g, -1);
    if (unit >= 0) {
        p->selected = unit;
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
    return soldier >= 0 ? soldier : other;
}

static int next_idle_city(const Game *g, int after)
{
    for (int i = 1; i <= g->city_count; i++) {
        int n = (after + i) % g->city_count;
        if (g->cities[n].owner == g->now && g->cities[n].item == ITEM_NONE && !g->cities[n].automatic) return n;
    }
    return -1;
}

static void open_city(Player *p, const Game *g, int city)
{
    p->city = city;
    p->selected = -1;
    p->passed_cities |= 1ull << city;
    focus_move(&p->focus, g->cities[city].center);
    open_screen(p, SCREEN_CITY);
    menu_city(&p->menu, g, city);
    int row = 0;
    while (row < p->menu.count - 1 && !p->menu.lines[row].on) row++;                // the first that can be made
    for (int i = 0; i < p->menu.count; i++) if (p->menu.lines[i].value == g->cities[city].item) row = i;
    menu_move(&p->menu, row);
}

// On to the next one that needs the player: cities, then units. After the last, round again.
static void go_around(Player *p, const Game *g)
{
    if (p->selected >= 0) p->passed_units[p->selected / 32] |= 1u << p->selected % 32;
    int city = next_city(p, g), unit = city < 0 ? next_unit(p, g) : -1;
    if (unit < 0 && city < 0) {
        unit = unit_next_waiting(g, p->selected);
        if (unit < 0) city = next_idle_city(g, p->city);
    }
    if (unit >= 0) select_unit(p, g, unit);
    else if (city >= 0) { open_city(p, g, city); move_on(p, g); }
}

// --- The next city or unit by itself, unless the player turned that off ---

// Waits until the stick is let go, or the next unit would walk off with it. Whoever
// does something else first is left alone. True: the stick is still held from before.
static bool wait_to_move_on(Player *p, const Game *g, Input in, float dt)
{
    if (p->moving_on <= 0) return false;
    bool held = in.dir.x || in.dir.y, fresh = p->moving_on == MOVE_ON_WAIT;
    if (in.a || in.b || in.r || in.l || in.z || in.start || in.pan.x || in.pan.y || (held && !fresh)) { p->moving_on = 0; return false; }
    if (held) return true;
    if ((p->moving_on -= dt) > 0) return false;
    p->moving_on = 0;
    int city = next_city(p, g);
    if (city >= 0) { open_city(p, g, city); move_on(p, g); }            // and on again when its screen closes
    else if (p->selected < 0 || !g->units[p->selected].moves) select_unit(p, g, next_unit(p, g));
    return false;
}

static void after_order(Player *p, const Game *g)
{
    p->screen = SCREEN_MAP;
    if (p->selected < 0) return;
    const Unit *u = &g->units[p->selected];
    if (!u->active || !u->moves || u->order != ORDER_NONE) {
        focus_move(&p->focus, u->at);
        p->selected = -1;                       // R goes to the next one, if it does not come by itself
        move_on(p, g);
    } else focus_move(&p->focus, u->at);
}

// --- Orders ---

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

static void attack(Player *p, Game *g, Point at)
{
    int unit = p->selected, before = g->event_count;
    combat_attack(g, unit, at);
    p->screen = SCREEN_MAP;
    p->news_count = 0;
    for (int i = before; i < g->event_count; i++) {
        const Event *e = &g->events[i];
        const char *foe = e->foe == NOBODY ? "militia" : UNITS[e->foe].name;
        if (e->kind == EVENT_FIGHT) tell(p, e->extra ? "Your %s beat the %s!" : "Your %s fell to the %s.", UNITS[e->what].name, foe);
        if (e->kind == EVENT_SHOT) tell(p, e->extra ? "Your %s destroy the %s!" : "Your %s hit the %s.", UNITS[e->what].name, foe);
        if (e->kind == EVENT_CAPTURE) tell(p, "%s is yours!", city_name(g, e->what));
        if (e->kind == EVENT_SEIZED) tell(p, "You seize a %s.", UNITS[e->what].name);
        if (e->kind == EVENT_DESTROYED) tell(p, "The %s are no more.", player_name(g, e->who));
    }
    if (!g->units[unit].active || g->units[unit].owner != g->now) p->selected = -1;
    else focus_move(&p->focus, g->units[unit].at);
    if (p->selected < 0 || !g->units[unit].moves) move_on(p, g);
}

static void obey(Player *p, Game *g, int action)
{
    int unit = p->selected;
    Unit *u = &g->units[unit];
    if (action >= DO_CARGO) {                       // then the stick says where to
        p->selected = action - DO_CARGO;
        p->screen = SCREEN_MAP;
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
    case DO_FORT: unit_order(g, unit, ORDER_FORT); break;
    case DO_ROAD: unit_order(g, unit, ORDER_ROAD); break;
    case DO_ROUTE:
        u->goal = g->cities[p->menu.road_to - 1].center;
        unit_order(g, unit, ORDER_ROUTE);
        unit_route(g, unit);
        break;
    case DO_AUTO: unit_order(g, unit, ORDER_AUTO); if (u->type == U_WORKER) ai_worker(g, unit); else ai_scout(g, unit); break;       // boats look around too
    case DO_HELP: case DO_FORTIFY: unit_order(g, unit, ORDER_FORTIFY); break;
    case DO_STUDY: great_use(g, unit, GREAT_STUDY); break;
    case DO_BUILD: great_use(g, unit, GREAT_BUILD); break;
    case DO_TRADE: great_use(g, unit, GREAT_TRADE); break;
    case DO_HEAL: unit_order(g, unit, ORDER_SLEEP); break;
    case DO_SKIP: u->moves = 0; break;
    case DO_WAKE: unit_order(g, unit, ORDER_NONE); p->screen = SCREEN_MAP; return;
    case DO_GOTO: p->screen = SCREEN_GOTO; return;
    case DO_UPGRADE: unit_upgrade(g, unit); break;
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
        if (!unit_can_step(g, i, to) || unit_step_cost(g, i, to) > UNITS[g->units[i].type].moves) continue;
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
    if (unit_move(g, who, step.x, step.y)) tell(p, "Ashore: %s.", UNITS[g->units[who].type].name);
    else tell(p, "They can land next turn.");
}

static void step_unit(Player *p, Game *g, Point step)
{
    Unit *u = &g->units[p->selected];
    Point to = {u->at.x + step.x, u->at.y + step.y};
    p->blocked_by_peace = false;
    if (combat_can_attack(g, p->selected, to)) {
        p->target = to;
        open_screen(p, SCREEN_ATTACK);
        return;
    }
    if (map_inside(to.x, to.y)) {
        const Tile *t = &g->tiles[to.y][to.x];
        int other = unit_at(g, to), owner = t->density ? g->cities[t->city].owner : other >= 0 ? g->units[other].owner : g->now;
        p->blocked_by_peace = owner != g->now && !at_war(g, g->now, owner);
        p->too_far = unit_can_step(g, p->selected, to) && unit_move_cost(g, to) > u->moves;
    }
    bool ashore = map_inside(to.x, to.y) && !g->tiles[to.y][to.x].sea;
    if (unit_is_boat(u->type) && ashore) { land_passenger(p, g, step); return; }
    unit_move(g, p->selected, step.x, step.y);
    focus_move(&p->focus, u->at);
    if (!ashore && u->at.x == to.x && u->at.y == to.y && unit_aboard(g, p->selected)) {
        int boat = unit_soldier_at(g, to);
        p->news_count = 0;
        tell(p, "%s aboard, %d of %d.", UNITS[u->type].name, unit_cargo_count(g, boat), unit_capacity(g->units[boat].type));
        p->selected = -1;
        move_on(p, g);
    } else if (!u->moves) move_on(p, g);
}

// --- Screens ---

static void update_menu(Player *p, Game *g)
{
    Menu *m = &p->menu;
    m->team = g->now;
    m->tab = book_place(p->screen) + 1;
    switch ((Screen)p->screen) {
    case SCREEN_ORDERS: menu_orders(m, g, p->selected); break;
    case SCREEN_CITY: menu_city(m, g, p->city); break;
    case SCREEN_RESEARCH: menu_research(m, g, p->learned); break;
    case SCREEN_GAME: menu_game(m, g); break;
    case SCREEN_RIVALS: menu_rivals(m, g); break;
    case SCREEN_CITIES: menu_cities(m, g); break;
    case SCREEN_WONDERS: menu_wonders(m, g); break;
    case SCREEN_GOVERNMENT: menu_government(m, g); break;
    case SCREEN_HELP: menu_help(m); break;
    case SCREEN_ENDING: menu_ending(m, g); break;
    case SCREEN_ATTACK: {
        int soldier = unit_soldier_at(g, p->target), odds = combat_odds(g, p->selected, p->target);
        bool shoots = UNITS[g->units[p->selected].type].range > 1;
        menu_clear(m, shoots ? "Shoot?" : "Attack?");
        m->team = soldier >= 0 ? g->units[soldier].owner : g->cities[g->tiles[p->target.y][p->target.x].city].owner;
        SAY(m->info[0], "%s against %s", UNITS[g->units[p->selected].type].name, soldier >= 0 ? UNITS[g->units[soldier].type].name : "the city's militia");
        if (shoots) SAY(m->info[1], "Hits for about %d of 10 health.", (odds + 5) / 10);
        else SAY(m->info[1], "%d%% chance to win.", odds);
        SAY(m->foot, "A:attack  B:no");
        break;
    }
    case SCREEN_LETTER:
        menu_clear(m, p->letter[0]);
        SAY(m->info[0], "%s", p->letter[1]);
        SAY(m->foot, p->offer >= 0 ? "A:accept  B:refuse" : "A:go on");
        if (p->offer >= 0) m->team = p->offer;
        break;
    case SCREEN_DISBAND:
        menu_clear(m, "Disband them?");
        SAY(m->info[0], "Your %s will be gone for good.", UNITS[g->units[p->selected].type].name);
        if (unit_cargo_count(g, p->selected)) SAY(m->info[1], "The %d aboard will drown.", unit_cargo_count(g, p->selected));
        SAY(m->foot, "A:disband  B:no");
        break;
    case SCREEN_MAP: case SCREEN_GOTO: return;
    }
    if (m->at >= 0) menu_move(m, 0);
}

static void write_letter(Player *p, int offer, const char *title, const char *text)
{
    SAY(p->letter[0], "%s", title);
    SAY(p->letter[1], "%s", text);
    p->offer = offer;
    open_screen(p, SCREEN_LETTER);
}

static void choose_rival(Player *p, Game *g, int other)
{
    char text[MENU_WIDTH + 2];
    if (at_war(g, g->now, other)) {
        bool person = g->players[other].human, yes = (g->players[other].offers >> g->now & 1) || (!person && ai_accepts_peace(g, other, g->now));
        if (yes) peace_make(g, g->now, other);
        else if (person) g->players[g->now].offers |= 1 << other;
        SAY(text, yes ? "%s accept. The war is over." : person ? "%s will hear it on their turn." : "%s refuse. The war goes on.", player_name(g, other));
        write_letter(p, -1, "Your offer of peace", text);
    } else if (war_allowed(g, g->now, other)) {
        war_declare(g, g->now, other);
        SAY(text, "You are now at war with the %s.", player_name(g, other));
        write_letter(p, -1, "War!", text);
    }
}

static void choose(Player *p, Game *g)
{
    int value = p->menu.at >= 0 ? menu_value(&p->menu) : -1;
    switch ((Screen)p->screen) {
    case SCREEN_ORDERS: if (value >= 0) obey(p, g, value); break;
    case SCREEN_CITY:
        if (value < 0) break;
        city_set_item(g, p->city, value);
        p->screen = SCREEN_MAP;
        break;
    case SCREEN_RESEARCH:
        if (value < 0) break;
        g->players[g->now].researching = tree_start(g, g->now, value);
        p->learned[0] = 0;
        p->screen = SCREEN_MAP;
        break;
    case SCREEN_RIVALS: if (value >= 0) choose_rival(p, g, value); break;
    case SCREEN_CITIES: if (value >= 0) open_city(p, g, value); break;
    case SCREEN_GAME:
        if (value == GAME_FOCUS) g->players[g->now].focus = (g->players[g->now].focus + 1) % 3;
        if (value == GAME_NEXT) g->players[g->now].by_hand = !g->players[g->now].by_hand;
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
    case SCREEN_ATTACK:
        attack(p, g, p->target);
        break;
    case SCREEN_LETTER:
        if (p->offer >= 0) peace_make(g, g->now, p->offer);
        p->offer = -1;
        p->screen = SCREEN_MAP;
        break;
    case SCREEN_ENDING: p->screen = SCREEN_MAP; break;
    case SCREEN_HELP: case SCREEN_WONDERS: case SCREEN_MAP: case SCREEN_GOTO: break;
    case SCREEN_DISBAND:
        unit_remove(g, p->selected);
        after_order(p, g);
        break;
    }
}

static void back(Player *p, Game *g)
{
    if (p->screen == SCREEN_LETTER && p->offer >= 0) {
        g->players[p->offer].offers &= ~(1 << g->now);
        g->players[p->offer].patience = PATIENCE_TURNS;
    }
    p->offer = -1;
    p->learned[0] = 0;
    if (p->screen == SCREEN_RESEARCH && p->from_book) open_screen(p, SCREEN_GAME);
    else p->screen = SCREEN_MAP;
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
    for (int o = 0; o < g->player_count; o++)
        if ((g->players[o].offers >> g->now & 1) && g->players[o].alive) {
            char title[MENU_WIDTH + 2];
            SAY(title, "The %s want peace", player_name(g, o));
            write_letter(p, o, title, "Will you end the war?");
            return;
        }
    if (p->learned[0]) open_research(p, g);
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

static bool update_screen(Player *p, Game *g, Input in, float dt)
{
    // Sideways turns to the next tab, or does nothing in a list; diagonals still count as up or down.
    bool tree = p->screen == SCREEN_RESEARCH;
    int tab = book_place(p->screen);
    Point step = stepper_update(&p->stepper, (Point){tree || (tab >= 0 && !in.dir.y) ? in.dir.x : 0, in.dir.y}, dt);
    if (tab >= 0 && step.x) open_screen(p, BOOK[(tab + step.x + BOOK_TABS) % BOOK_TABS].screen);
    update_menu(p, g);
    if (tree && (step.x || step.y)) p->menu.at = tree_move(p->menu.at, step);
    else if (step.y && p->menu.at >= 0) menu_move(&p->menu, step.y);
    if (p->screen == SCREEN_CITY) {
        City *c = &g->cities[p->city];
        Point hop = stepper_update(&p->marker, in.pan, dt);
        if (hop.x || hop.y) hop_marker(g, p->city, hop);
        if (in.r) city_buy(g, p->city);
        if (in.z) { c->automatic = !c->automatic; if (c->automatic && c->item == ITEM_NONE) city_set_item(g, p->city, ai_pick_item(g, p->city, false)); }
    }
    if (in.a) choose(p, g);
    else if (in.b || in.l) back(p, g);
    else if (in.start && p->screen == SCREEN_ENDING) p->quit = true;
    update_menu(p, g);
    return false;
}

static bool update_goto(Player *p, Game *g, Input in, float dt)
{
    Point step = screen_to_map(stepper_update(&p->stepper, in.dir, dt));
    if (step.x || step.y) focus_move(&p->focus, (Point){p->focus.cursor.x + step.x, p->focus.cursor.y + step.y});
    if (in.a) {
        unit_go(g, p->selected, p->focus.cursor);
        const Unit *u = &g->units[p->selected];
        bool there = u->at.x == p->focus.cursor.x && u->at.y == p->focus.cursor.y;
        if (u->order != ORDER_GOTO && !there) tell(p, "There is no way there.");
        after_order(p, g);
    }
    else if (in.b) { p->screen = SCREEN_MAP; focus_move(&p->focus, g->units[p->selected].at); }
    return false;
}

static void press_a(Player *p, Game *g)
{
    if (p->selected >= 0) {
        open_screen(p, SCREEN_ORDERS);
        const Unit *u = &g->units[p->selected];
        p->menu.road_to = u->type == U_WORKER && !unit_aboard(g, p->selected) ? road_partner(g, g->now, u->at) + 1 : 0;
        p->menu.trip_count = caravan_trips(g, p->selected, p->menu.trips, MENU_TRIPS);
        menu_orders(&p->menu, g, p->selected);
        while (p->menu.at < p->menu.count - 1 && !p->menu.lines[p->menu.at].on) p->menu.at++;     // the first that can be done
        return;
    }
    int unit = my_unit_at(g, p->focus.cursor), city = my_city_at(g, p->focus.cursor);
    bool waiting = unit >= 0 && g->units[unit].moves && g->units[unit].order == ORDER_NONE;
    if (city >= 0 && !waiting) open_city(p, g, city);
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

// The city screen has its list on the right, so the city goes to the left of it.
Camera player_camera(const Player *p)
{
    return (Camera){p->focus.cam.x + ASIDE_X * p->aside, p->focus.cam.y + ASIDE_Y * p->aside};
}

static void pass_news(Player *p, float dt)
{
    if (p->news_time <= 0 || (p->news_time -= dt) > 0) return;
    p->news_count = p->news_count > NEWS_SHOWN ? p->news_count - NEWS_SHOWN : 0;
    if (!p->news_count) return;
    memmove(p->news, p->news + NEWS_SHOWN, p->news_count * sizeof p->news[0]);
    p->news_time = NEWS_SECONDS;
}

bool player_update(Player *p, Game *g, Input in, float dt)
{
    if (p->screen == SCREEN_MAP) pass_news(p, dt);           // nobody can read it under a list
    if (p->selected >= 0 && (!g->units[p->selected].active || g->units[p->selected].owner != g->now)) p->selected = -1;
    greet(p, g);
    raise_matters(p, g);
    bool city = p->screen == SCREEN_CITY;           // there the C-buttons move the marker
    focus_update(&p->focus, city ? (Point){0} : in.pan, dt);
    p->aside += ((city ? 1 : -1) * dt) / ASIDE_TIME;
    p->aside = p->aside < 0 ? 0 : p->aside > 1 ? 1 : p->aside;
    if (p->screen == SCREEN_GOTO) return update_goto(p, g, in, dt);
    if (p->screen != SCREEN_MAP) return update_screen(p, g, in, dt);

    bool held_over = wait_to_move_on(p, g, in, dt);
    Point step = screen_to_map(stepper_update(&p->stepper, in.dir, dt));
    if ((step.x || step.y) && !held_over) {
        if (p->selected >= 0) step_unit(p, g, step);
        else focus_move(&p->focus, (Point){p->focus.cursor.x + step.x, p->focus.cursor.y + step.y});
    }
    if (in.a || in.b || in.r || in.start || in.z) p->too_far = p->blocked_by_peace = false;
    // One thing at a time, or a button could undo what another just opened.
    if (p->screen != SCREEN_MAP) {}
    else if (in.a) press_a(p, g);
    else if (in.b) p->selected = -1;
    else if (in.l) open_screen(p, SCREEN_GAME);
    else if (in.z && p->selected >= 0) obey(p, g, unit_is_civilian(g->units[p->selected].type) ? DO_SKIP : DO_FORTIFY);
    else if (in.r) go_around(p, g);
    update_menu(p, g);
    return in.start && p->screen == SCREEN_MAP;
}

const Menu *player_menu(const Player *p)
{
    return p->screen == SCREEN_MAP || p->screen == SCREEN_GOTO ? NULL : &p->menu;
}

// --- News ---

static bool is_capital(const Game *g, int city) { return player_capital(g, g->cities[city].name / 16) == city; }

// What this player should know about, out of everything that happened.
static bool concerns(const Event *e, int player)
{
    return e->who == player || (e->other == player && e->kind != EVENT_BUILT) || e->kind == EVENT_CAPTURE || e->kind == EVENT_DESTROYED || e->kind == EVENT_WAR ||
           (e->kind == EVENT_BUILT && ITEM_IS_WONDER(e->what));
}

void player_hear(Player *p, const Game *g, int player)
{
    for (int i = 0; i < g->event_count; i++) {
        if (!concerns(&g->events[i], player)) continue;
        if (p->heard_count == MAX_EVENTS) memmove(p->heard, p->heard + 1, sizeof p->heard - sizeof p->heard[0]), p->heard_count--;
        p->heard[p->heard_count++] = g->events[i];
    }
}

void player_news(Player *p, const Game *g)
{
    player_hear(p, g, g->now);
    p->news_count = 0;
    p->events_seen = g->event_count;
    memset(p->passed_units, 0, sizeof p->passed_units);
    p->passed_cities = 0;
    if (p->selected >= 0 && g->units[p->selected].order != ORDER_NONE) p->selected = -1;
    p->moving_on = 0;
    move_on(p, g);                          // what to study comes before that: see raise_matters
    if (g->player_count < 1) { p->heard_count = 0; return; }
    uint8_t building = 0;
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (c->owner == g->now || c->item != ITEM_BUILDING(B_EXHIBITION)) continue;
        building |= 1 << c->owner;
        if (!(p->alarmed >> c->owner & 1)) tell(p, "%s builds the Great Exhibition!", city_name(g, i));
    }
    p->alarmed = building;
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
                if (e->kind == EVENT_WAR && on_me) tell(p, "The %s declare war on you!", who);
                if (e->kind == EVENT_WARY && on_me) tell(p, "The %s are wary of your army.", who);
                if (e->kind == EVENT_PEACE && (mine || on_me)) tell(p, "You are at peace with the %s.", player_name(g, mine ? e->other : e->who));
                if (e->kind == EVENT_MET && (mine || on_me)) tell(p, "You meet the %s.", player_name(g, mine ? e->other : e->who));
                if (e->kind == EVENT_FIGHT && on_me) tell(p, e->extra ? "%s beat your %s." : "%s fail against your %s.", who, e->foe == NOBODY ? "militia" : UNITS[e->foe].name);
                if (e->kind == EVENT_SEIZED && on_me) tell(p, "The %s seize your %s.", who, UNITS[e->what].name);
                if (e->kind == EVENT_SHOT && on_me && e->extra) tell(p, "%s shoot down your %s.", who, e->foe == NOBODY ? "militia" : UNITS[e->foe].name);
                if (e->kind == EVENT_BROKE && mine && !e->extra) tell(p, "No gold: %s disbanded.", UNITS[e->what].name);
                if (e->kind == EVENT_BROKE && mine && e->extra) tell(p, "No gold: %s sold in %s.", BUILDINGS[e->what].name, city_name(g, e->foe));
                if (e->kind == EVENT_FULL && mine) tell(p, "%s waits: too many units.", city_name(g, e->what));
                if (e->kind == EVENT_COVERED && mine) tell(p, "%s built over a %s.", city_name(g, e->what), improve_name(&(Tile){.terrain = e->foe}));
                if (e->kind == EVENT_GREAT && mine) tell(p, "A great person is born in %s!", city_name(g, e->what));
                if (e->kind == EVENT_BEATEN && mine) tell(p, "Too late: %s gets %d gold.", city_name(g, e->foe), e->extra);
                if (e->kind == EVENT_BUILT && !mine && ITEM_IS_WONDER(e->what)) {
                    if (known) tell(p, "The %s build the %s!", who, item_name(e->what));
                    else tell(p, "Someone has built the %s!", item_name(e->what));
                }
                if (e->kind == EVENT_GOVERNMENT && mine) tell(p, "Your people are a %s now.", GOVERNMENT[e->what].name);
                for (int i = 0; i < GOVERNMENTS && e->kind == EVENT_TECH && mine; i++)
                    if (GOVERNMENT[i].tech == e->what) tell(p, "You can now be a %s: see the menu", GOVERNMENT[i].name);
                if (e->kind == EVENT_TECH && mine) SAY(p->learned, "Learned: %s", TECHNOLOGIES[e->what].name);
            } else {
                if (e->kind == EVENT_CAPTURE && !mine && known && is_capital(g, e->what)) {
                    if (player_capitals(g, e->who) == g->player_count - 1 && g->player_count > 2) tell(p, "The %s need one more capital to win!", who);
                    else if (!on_me) tell(p, "The %s take the capital %s.", who, city_name(g, e->what));
                }
                if (e->kind == EVENT_BUILT && mine) tell(p, "%s: %s ready", city_name(g, e->other), item_name(e->what));
                if (e->kind == EVENT_DESTROYED && !mine && known) tell(p, "The %s are no more.", who);
                if (e->kind == EVENT_WAR && !on_me && !mine && known) tell(p, "The %s attack the %s.", who, player_name(g, e->other));
            }
        }
    p->heard_count = 0;
    if (g->players[g->now].human && g->players[g->now].researching == NO_TECH && !p->learned[0]) {
        for (int t = 0; t < TECHS; t++) if (tech_available(g, g->now, t)) { SAY(p->learned, "Nobody is studying anything."); break; }
        if (!player_cities(g, g->now)) p->learned[0] = 0;
    }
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
            if ((u || v) && cost && cost <= moves && unit_can_step(g, unit, to)) return true;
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

const char *player_hint(const Player *p, const Game *g)
{
    static char hint[MENU_WIDTH + 2];
    if (p->screen == SCREEN_GOTO) return "A:go here  B:back";
    const char *next = next_hint(p, g), *does = "";
    if (p->selected >= 0) {
        const Unit *u = &g->units[p->selected];
        bool can_found = unit_can_found(g, p->selected), settler = u->type == U_SETTLER;
        if (p->blocked_by_peace) return "At peace. L:menu to declare war";
        if (p->too_far) does = "Too few moves  ";
        else if (!can_step(g, p->selected, UNITS[u->type].moves) && !unit_cargo_count(g, p->selected)) does = can_found ? "No way out  A:orders  " : "No way out  ";
        else if (can_land_someone(g, p->selected)) does = "Push at shore to land  ";
        else if (can_found) does = "A:orders, found city  ";
        else if (!u->moves) does = "";
        else if (u->type == U_WORKER) does = worker_hint(g, p->selected);
        else if (u->type == U_CARAVAN) does = "A:orders, trade  ";
        else does = settler ? "Can't settle here  " : "A:orders  ";
    } else {
        int unit = my_unit_at(g, p->focus.cursor);
        bool waiting = unit >= 0 && g->units[unit].moves && g->units[unit].order == ORDER_NONE;
        if (waiting) does = g->units[unit].type == U_SETTLER ? "A:move settler  " : "A:select  ";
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
    static const char *DOING[] = {"", "  holding", "  building", "  road", "  automatic", "  resting", "  on the way", "  road to a city", "  building", "  off to trade", "  off to a wonder"};
    Point at = p->focus.cursor;
    const Tile *t = &g->tiles[at.y][at.x];
    int unit = p->selected >= 0 && p->screen != SCREEN_GOTO ? p->selected : my_unit_at(g, at);
    if (unit < 0 && (t->visible >> g->now & 1)) unit = unit_at(g, at);
    bool intruder = unit >= 0 && t->density && g->units[unit].owner != g->cities[t->city].owner;
    if (unit >= 0 && (p->selected >= 0 || !t->density || intruder)) {
        const Unit *u = &g->units[unit];
        if (u->owner != g->now) snprintf(out, size, "%s: %s  Health %d", player_name(g, u->owner), UNITS[u->type].name, HEALTH - u->damage);
        else if (u->type == U_WORKER && p->selected >= 0) {
            char gives[MENU_WIDTH + 2];
            const Tile *here = &g->tiles[u->at.y][u->at.x];
            yield_words(gives, sizeof gives, improve_yield(here));
            if (here->density && u->order == ORDER_FORTIFY) snprintf(out, size, "%s  helping in town", UNITS[u->type].name);
            else if (here->density) snprintf(out, size, "%s  Moves %d  Can't build on houses", UNITS[u->type].name, u->moves);
            else if (here->improved || here->fort) snprintf(out, size, "%s  Moves %d", UNITS[u->type].name, u->moves);
            else snprintf(out, size, "%s  Moves %d  A %s: +%s", UNITS[u->type].name, u->moves, improve_name(here), gives);
        }
        else if (unit_is_civilian(u->type)) snprintf(out, size, "%s  Moves %d%s", UNITS[u->type].name, u->moves, DOING[u->order]);
        else if (unit_capacity(u->type)) snprintf(out, size, "%s  Health %d  Moves %d  %d aboard%s", UNITS[u->type].name, HEALTH - u->damage, u->moves, unit_cargo_count(g, unit), DOING[u->order]);
        else snprintf(out, size, "%s  Health %d  Moves %d%s", UNITS[u->type].name, HEALTH - u->damage, u->moves, DOING[u->order]);
    } else if ((t->seen >> g->now & 1) && t->density) {
        const City *c = &g->cities[t->city];
        if (c->owner != g->now) snprintf(out, size, "%s  (%s)", city_name(g, t->city), player_name(g, c->owner));
        else {
            int turns = c->item == ITEM_NONE || c->item == ITEM_WEALTH ? -1 : city_turns_to_make(g, t->city, c->item);
            int n = snprintf(out, size, "%s %d: %s", city_name(g, t->city), c->population, c->item == ITEM_NONE ? "making nothing" : item_name(c->item));
            if (turns > 0 && n < size) snprintf(out + n, size - n, ", %d turn%s", turns, turns == 1 ? "" : "s");
        }
    } else if (!(t->seen >> g->now & 1)) snprintf(out, size, "Unexplored");
    else if (t->hut) snprintf(out, size, "A village, with a gift for the first to come");
    else if (t->camp) snprintf(out, size, "Raiders come from here. Clear it for %d gold", CAMP_GOLD);
    else if (t->good) snprintf(out, size, "%s", good_help(t->good));
    else if (t->worked && t->city != NO_CITY) snprintf(out, size, "%s works this land", city_name(g, t->city));
    else snprintf(out, size, "%s", map_buildable(g, at.x, at.y) ? "Nobody works this land" : "");
}

LandView player_land(const Player *p, const Game *g)
{
    if (p->selected >= 0) return (LandView){.mode = g->units[p->selected].type == U_WORKER ? LAND_WORK : LAND_PLAIN};
    int city = p->screen == SCREEN_CITY ? p->city : -1;
    return city >= 0 ? (LandView){.mode = LAND_CITY, .city = city} : (LandView){0};
}

bool player_card(const Player *p, const Game *g, TileCard *out)
{
    return (p->screen == SCREEN_MAP || p->screen == SCREEN_GOTO) && land_card(g, p->focus.cursor, out);
}
