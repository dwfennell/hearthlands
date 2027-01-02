#include "units.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "air.h"
#include "city.h"
#include "known.h"
#include "map.h"
#include "path.h"
#include "players.h"
#include "roads.h"
#include "rules.h"
#include "ties.h"
#include "wild.h"

bool unit_is_civilian(int type) { return type == U_SETTLER || type == U_WORKER || type == U_GREAT || type == U_CARAVAN; }

bool unit_is_boat(int type) { return (type >= U_GALLEY && type <= U_FRIGATE) || type == U_GALLEON || type == U_IRONCLAD || (type >= U_TRANSPORT && type <= U_CARRIER); }
bool unit_is_plane(int type) { return type == U_FIGHTER || type == U_BOMBER; }
bool unit_is_soldier(int type) { return (type > U_SCOUT && type < U_GALLEY) || type == U_RIFLEMAN || type == U_TANK || type == U_ARTILLERY; }
int unit_needs(int type)
{
    if (type == U_HORSEMAN || type == U_KNIGHT || type == U_CAVALRY) return GOOD_HORSES;
    if (type == U_SWORDSMAN || type == U_CATAPULT || type == U_PIKEMAN) return GOOD_IRON;
    if (type == U_MUSKETEER || type == U_CANNON || type == U_RIFLEMAN || type == U_ARTILLERY) return GOOD_SALTPETER;
    return type == U_IRONCLAD ? GOOD_COAL : type == U_TANK || unit_is_plane(type) || (type >= U_TRANSPORT && type <= U_CARRIER) ? GOOD_OIL : GOOD_NONE;
}
int unit_capacity(int type) { return type == U_GALLEY ? GALLEY_ROOM : type == U_GALLEON ? GALLEON_ROOM : type == U_TRANSPORT ? TRANSPORT_ROOM : 0; }

bool unit_aboard(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    return g->tiles[u->at.y][u->at.x].sea && !unit_is_boat(u->type);
}

int unit_cargo(const Game *g, int boat, int after)
{
    Point at = g->units[boat].at;
    if (!unit_is_boat(g->units[boat].type) || !g->tiles[at.y][at.x].sea) return -1;
    for (int i = after + 1; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->at.x == at.x && u->at.y == at.y && u->active && !unit_is_boat(u->type)) return i;
    }
    return -1;
}

int unit_cargo_count(const Game *g, int boat)
{
    int count = 0;
    for (int i = unit_cargo(g, boat, -1); i >= 0; i = unit_cargo(g, boat, i)) count++;
    return count;
}

void unit_remove(Game *g, int unit)
{
    for (int i = unit_cargo(g, unit, -1); i >= 0; i = unit_cargo(g, unit, i)) g->units[i].active = false;
    g->units[unit].active = false;
}

// Units by where they stand: a short list for each of these. Tiles side by side have lists of their own.
#define CROWDS 256
#define NEXT_NONE 0xFFFF
static uint16_t crowd[CROWDS], crowd_next[MAX_UNITS];
static const Game *crowd_of;

static unsigned crowd_at(Point p) { return (unsigned)(p.x + p.y * 37) % CROWDS; }

static void join_crowd(int unit, Point at)
{
    uint16_t *list = &crowd[crowd_at(at)];
    crowd_next[unit] = *list;
    *list = unit;
}

void units_index(const Game *g)
{
    memset(crowd, 0xFF, sizeof crowd);
    for (int i = 0; i < g->unit_count; i++) join_crowd(i, g->units[i].at);
    crowd_of = g;
}

void units_index_end(void) { crowd_of = NULL; }
bool units_indexed(const Game *g) { return crowd_of == g; }

void unit_place(Game *g, int unit, Point to)
{
    Unit *u = &g->units[unit];
    if (crowd_of == g) {
        for (uint16_t *link = &crowd[crowd_at(u->at)]; *link != NEXT_NONE; link = &crowd_next[*link]) if (*link == unit) { *link = crowd_next[unit]; break; }
        join_crowd(unit, to);
    }
    u->at = to;
}

// Whoever is aboard a boat is out of sight: at sea, only the boat is found.
static bool found(const Unit *u, Point at, bool civilian, bool sea)
{
    return u->at.x == at.x && u->at.y == at.y && u->active && !unit_is_plane(u->type) && unit_is_civilian(u->type) == civilian && (!sea || unit_is_boat(u->type));
}

static int look_for(const Game *g, Point at, bool civilian, bool sea)
{
    for (int i = 0; i < g->unit_count; i++) if (found(&g->units[i], at, civilian, sea)) return i;
    return -1;
}

static int find_at(const Game *g, Point at, bool civilian)
{
    bool sea = map_inside(at.x, at.y) && g->tiles[at.y][at.x].sea;
    if (crowd_of != g) return look_for(g, at, civilian, sea);
    int best = -1;                                  // the first, as without the lists
    for (int i = crowd[crowd_at(at)]; i != NEXT_NONE; i = crowd_next[i]) if ((best < 0 || i < best) && found(&g->units[i], at, civilian, sea)) best = i;
#ifdef SELF_CHECK
    if (best != look_for(g, at, civilian, sea)) { fprintf(stderr, "a unit at %d,%d was moved without unit_place\n", at.x, at.y); abort(); }
#endif
    return best;
}

int unit_soldier_at(const Game *g, Point at) { return find_at(g, at, false); }
int unit_civilian_at(const Game *g, Point at) { return find_at(g, at, true); }

int unit_at(const Game *g, Point at)
{
    int soldier = unit_soldier_at(g, at);
    return soldier >= 0 ? soldier : unit_civilian_at(g, at);
}

bool units_room(const Game *g, int player)
{
    int count = 0;
    for (int i = 0; i < g->unit_count; i++) if (g->units[i].active && g->units[i].owner == player) count += unit_men(&g->units[i]);
    return count < (player == WILD ? WILD_LIMIT : UNIT_LIMIT);
}

int unit_add(Game *g, int type, int player, Point at)
{
    int n = 0;
    while (n < g->unit_count && g->units[n].active) n++;
    if (n == MAX_UNITS || !units_room(g, player)) return -1;
    bool more = n == g->unit_count;
    Point last = g->units[n].at;                    // an old unit's place, which its list knows it by
    g->units[n] = (Unit){.at = last, .moves = unit_full_moves(g, type, player), .active = true, .type = type, .owner = player};
    if (more) { g->unit_count++; if (crowd_of == g) join_crowd(n, last); }
    unit_place(g, n, at);
    unit_look(g, n);
    return n;
}

int unit_move_cost(const Game *g, int player, Point to)
{
    if (!map_buildable(g, to.x, to.y)) return 0;
    const Tile *t = &g->tiles[to.y][to.x];
    if (t->density || t->road || (t->river && path_rivers(g, player))) return 1;
    return t->terrain == T_FOREST || t->terrain == T_HILLS ? 2 : 1;
}

int unit_step_cost(const Game *g, int unit, Point to)
{
    if (unit_is_plane(g->units[unit].type)) return 0;           // it flies, see air_trip
    if (map_inside(to.x, to.y) && g->tiles[to.y][to.x].sea) return 1;
    return unit_is_boat(g->units[unit].type) ? 0 : unit_move_cost(g, g->units[unit].owner, to);
}

int unit_full_moves(const Game *g, int type, int player)
{
    return unit_info(g, player, type)->moves + (unit_is_boat(type) && wonder_holder(g, W_CANAL) == player ? CANAL_MOVES : 0);
}

// Tracks must go on from tile to tile, but the owner's streets do not break them.
static bool on_tracks(const Game *g, int player, Point from, Point to)
{
    bool a = path_rail(g, player, from.x, from.y), b = path_rail(g, player, to.x, to.y);
    return (a && (b || g->tiles[to.y][to.x].density)) || (b && g->tiles[from.y][from.x].density);
}

int unit_ride(const Game *g, Unit *u, Point to, int cost)
{
    if (!path_fast(g, u->owner, u->at.x, u->at.y) || !path_fast(g, u->owner, to.x, to.y)) return cost;
    if (on_tracks(g, u->owner, u->at, to)) return (u->rode = (u->rode + 1) % RAIL_TIMES) ? 0 : cost;
    return (u->strode = !u->strode) ? 0 : cost;
}

void unit_reveal(Game *g, int player, Point around, int range)
{
    if (player >= MAX_PLAYERS) return;
    for (int y = around.y - range; y <= around.y + range; y++)
        for (int x = around.x - range; x <= around.x + range; x++)
            if (map_inside(x, y)) {
                if (!(g->tiles[y][x].seen >> player & 1)) known_reveal(player, x, y);
                g->tiles[y][x].seen |= 1 << player;
                g->tiles[y][x].visible |= 1 << player;
            }
}

static int sight(int type) { return type == U_SCOUT ? SIGHT + 1 : SIGHT; }

void unit_look(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    int range = sight(u->type);
    unit_reveal(g, u->owner, u->at, range);
    if (u->owner >= MAX_PLAYERS) return;
    bool strangers = false;
    for (int i = 0; i < g->player_count; i++) strangers |= i != u->owner && g->players[u->owner].relation[i] == UNMET;
    if (!strangers) return;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *o = &g->units[i];
        if (o->active && o->owner != u->owner && abs(o->at.x - u->at.x) <= range && abs(o->at.y - u->at.y) <= range)
            players_meet(g, u->owner, o->owner);
    }
    for (int y = u->at.y - range; y <= u->at.y + range; y++)
        for (int x = u->at.x - range; x <= u->at.x + range; x++)
            if (map_inside(x, y) && g->tiles[y][x].density) players_meet(g, u->owner, g->cities[g->tiles[y][x].city].owner);
}

void units_see(Game *g)
{
    for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) g->tiles[y][x].visible = 0;
    // Houses in a row see for the same player all at once.
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            if (!g->tiles[y][x].density) continue;
            int owner = g->cities[g->tiles[y][x].city].owner, from = x;
            while (x + 1 < map_size && g->tiles[y][x + 1].density && g->cities[g->tiles[y][x + 1].city].owner == owner) x++;
            if (owner >= MAX_PLAYERS) continue;
            for (int v = y - SIGHT; v <= y + SIGHT; v++)
                for (int u = from - SIGHT; u <= x + SIGHT; u++)
                    if (map_inside(u, v)) {
                        g->tiles[v][u].seen |= 1 << owner;
                        g->tiles[v][u].visible |= 1 << owner;
                    }
        }
    for (int i = 0; i < g->unit_count; i++)
        if (g->units[i].active) unit_reveal(g, g->units[i].owner, g->units[i].at, sight(g->units[i].type));
}

// Are the houses on this tile open to it?
static bool gate_open(const Game *g, const Unit *u, Point to)
{
    const Tile *t = &g->tiles[to.y][to.x];
    if (!t->density || g->cities[t->city].owner == u->owner) return true;
    const Point c = g->cities[t->city].center;
    return !unit_is_civilian(u->type) && at_war(g, u->owner, g->cities[t->city].owner) && !(c.x == to.x && c.y == to.y);
}

bool unit_shut_out(const Game *g, int unit, Point to)
{
    const Unit *u = &g->units[unit];
    if (u->type == U_CARAVAN || u->owner >= MAX_PLAYERS || (g->tiles[to.y][to.x].sea && !unit_is_boat(u->type))) return false;
    int holder = land_holder(g, to.x, to.y);
    return holder != u->owner && border_closed(g, holder, u->owner);
}

bool unit_can_step(const Game *g, int unit, Point to)
{
    const Unit *u = &g->units[unit];
    if (!unit_step_cost(g, unit, to)) return false;
    const Tile *t = &g->tiles[to.y][to.x];
    if (t->sea) {
        int boat = unit_soldier_at(g, to);
        if (unit_is_boat(u->type)) return boat < 0 && !unit_shut_out(g, unit, to);
        return boat >= 0 && g->units[boat].owner == u->owner && unit_cargo_count(g, boat) < unit_capacity(g->units[boat].type);
    }
    bool civilian = unit_is_civilian(u->type);
    if (!gate_open(g, u, to) || unit_shut_out(g, unit, to)) return false;
    int soldier = unit_soldier_at(g, to), other = unit_civilian_at(g, to);
    if (soldier >= 0 && (!civilian || g->units[soldier].owner != u->owner)) return false;
    if (other < 0) return true;
    if (g->units[other].owner == u->owner) return !civilian;
    return !civilian && u->type != U_SCOUT && at_war(g, u->owner, g->units[other].owner);
}

// Workers, caravans and great people change sides. Settlers do too, and become workers.
static void seize(Game *g, int by, Point at)
{
    int n = unit_civilian_at(g, at);
    if (n < 0 || g->units[n].owner == by) return;
    event_add(g, (Event){.kind = EVENT_SEIZED, .who = by, .other = g->units[n].owner, .what = g->units[n].type, .at = at});
    bool room = by != WILD && units_room(g, by);
    int type = g->units[n].type == U_SETTLER ? U_WORKER : g->units[n].type;
    g->units[n] = (Unit){.at = at, .active = room, .type = type, .owner = by, .home = g->units[n].home};
}

static void step_onto(Game *g, int unit, Point to, int cost)
{
    Unit *u = &g->units[unit];
    // Getting on or off a boat takes the rest of the turn.
    bool afloat = unit_aboard(g, unit) || (g->tiles[to.y][to.x].sea && !unit_is_boat(u->type));
    if (!g->tiles[to.y][to.x].sea) seize(g, u->owner, to);
    for (int i = unit_cargo(g, unit, -1), next; i >= 0; i = next) {
        next = unit_cargo(g, unit, i);
        unit_place(g, i, to);
    }
    if (!afloat && !unit_is_boat(u->type)) cost = unit_ride(g, u, to, cost);
    unit_place(g, unit, to);
    u->moves = afloat ? 0 : u->moves - cost;
    u->acted = 1;
    bool under_way = u->order == ORDER_AUTO || u->order == ORDER_GOTO || u->order == ORDER_ROUTE || u->order == ORDER_TRADE || u->order == ORDER_SUPPLY;
    if (!under_way) u->order = ORDER_NONE;
    if (unit_aboard(g, unit)) u->order = ORDER_NONE, u->automatic = 0;
    unit_look(g, unit);
    wild_enter(g, unit);
}

bool unit_move(Game *g, int unit, int dx, int dy)
{
    const Unit *u = &g->units[unit];
    Point to = {u->at.x + dx, u->at.y + dy};
    int cost = unit_step_cost(g, unit, to);
    if (!u->active || (!dx && !dy) || !cost || cost > u->moves || !unit_can_step(g, unit, to)) return false;
    step_onto(g, unit, to, cost);
    return true;
}

// --- Past their own ---

bool unit_can_pass(const Game *g, int unit, Point to)
{
    const Unit *u = &g->units[unit];
    // Not boats: two on one tile would mix up who is aboard which.
    if (unit_is_boat(u->type) || !unit_step_cost(g, unit, to) || unit_aboard(g, unit)) return false;
    if (g->tiles[to.y][to.x].sea || !gate_open(g, u, to) || unit_shut_out(g, unit, to)) return false;
    int other = unit_is_civilian(u->type) ? unit_civilian_at(g, to) : unit_soldier_at(g, to);
    return other >= 0 && other != unit && g->units[other].owner == u->owner;
}

bool unit_can_cross(const Game *g, int unit, const Point *way, int count)
{
    Unit walker = g->units[unit];                   // who goes ahead, only on paper
    if (!walker.active || count < 1 || !unit_can_step(g, unit, way[count - 1])) return false;
    for (int i = 0; i < count; i++) {
        int cost = unit_step_cost(g, unit, way[i]);
        if (!walker.moves || cost > walker.moves || (i < count - 1 && !unit_can_pass(g, unit, way[i]))) return false;
        walker.moves -= unit_ride(g, &walker, way[i], cost);
        walker.at = way[i];
    }
    return true;
}

bool unit_cross(Game *g, int unit, const Point *way, int count)
{
    if (!unit_can_cross(g, unit, way, count)) return false;
    for (int i = 0; i < count; i++) step_onto(g, unit, way[i], unit_step_cost(g, unit, way[i]));
    return true;
}

// The way on past its own people, always to where the field is lowest. 0 if they are not in the way, or it leads nowhere.
static int way_past(const Game *g, int unit, PathField field, Point way[PASS_STEPS])
{
    Point at = g->units[unit].at;
    for (int count = 0; count < PASS_STEPS; ) {
        int best = field[at.y][at.x];
        bool found = false, open = false;
        for (int v = -1; v <= 1; v++)
            for (int w = -1; w <= 1; w++) {
                Point to = {at.x + w, at.y + v};
                if ((!v && !w) || !map_inside(to.x, to.y) || field[to.y][to.x] > best || (field[to.y][to.x] == best && (!found || open))) continue;
                bool free = unit_can_step(g, unit, to);
                if (!free && (field[to.y][to.x] == best && found ? true : !unit_can_pass(g, unit, to))) continue;
                best = field[to.y][to.x];
                open = free;
                found = true;
                way[count] = to;
            }
        if (!found) return 0;
        at = way[count++];
        if (open) return count > 1 ? count : 0;
    }
    return 0;
}

bool unit_walk(Game *g, int unit, PathField field)
{
    Point way[PASS_STEPS], step;
    const Point at = g->units[unit].at;
    bool open = path_next(g, unit, field, &step);
    int reach = open ? field[step.y][step.x] : field[at.y][at.x];
    // Mostly the best tile is free. Only when one of its own stands on a better one is there more to look at.
    bool blocked = false;
    for (int y = at.y - 1; y <= at.y + 1; y++)
        for (int x = at.x - 1; x <= at.x + 1; x++)
            if (!blocked && map_inside(x, y) && field[y][x] < reach) blocked = unit_can_pass(g, unit, (Point){x, y});
    if (blocked) {
        int past = way_past(g, unit, field, way);
        if (past && unit_cross(g, unit, way, past)) return true;
    }
    return open && unit_move(g, unit, step.x - at.x, step.y - at.y);
}

bool unit_can_found(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!u->active || u->type != U_SETTLER || g->city_count >= MAX_CITIES || unit_aboard(g, unit) || g->tiles[u->at.y][u->at.x].density) return false;
    for (int i = 0; i < g->city_count; i++) {
        int dx = abs(g->cities[i].center.x - u->at.x), dy = abs(g->cities[i].center.y - u->at.y);
        if ((dx > dy ? dx : dy) < CITY_SPACING) return false;
    }
    int holder = land_holder(g, u->at.x, u->at.y);
    return holder == NOBODY || holder == u->owner;
}

int unit_found(Game *g, int unit)
{
    if (!unit_can_found(g, unit)) return -1;
    Unit *u = &g->units[unit];
    int city = g->city_count++, name = 0;
    for (int i = 0; i < city; i++) if (g->cities[i].name / 16 == u->owner) name++;
    g->cities[city] = (City){.center = u->at, .low = u->at, .high = u->at, .population = 1 + unit_more(g, u->owner, U_SETTLER), .tiles = 1,
                             .owner = u->owner, .name = u->owner * 16 + name % 16};
    Tile *t = &g->tiles[u->at.y][u->at.x];
    t->density = g->cities[city].population;
    t->city = city;
    t->worked = t->ruins = t->improved = t->post = t->work = t->fort = t->castle = 0;
    t->claimed = ++g->claims;
    u->active = false;
    ties_founded(g, u->owner, u->at);
    event_add(g, (Event){.kind = EVENT_FOUNDED, .who = u->owner, .other = NOBODY, .what = city, .at = u->at});
    city_assign_workers(g);
    return city;
}

int unit_next_waiting(const Game *g, int after)
{
    for (int i = 1; i <= g->unit_count; i++) {
        int n = (after + i + g->unit_count) % g->unit_count;
        const Unit *u = &g->units[n];
        if (u->active && u->owner == g->now && u->moves && u->order == ORDER_NONE && (!unit_aboard(g, n) || unit_is_plane(u->type))) return n;
    }
    return -1;
}

// --- Long walks ---

bool unit_keep_going(Game *g, int unit)
{
    static PathField field;
    Unit *u = &g->units[unit];
    path_for(g, unit, &u->goal, 1, 200, field);
    int start = field[u->at.y][u->at.x];
    while (u->moves && unit_walk(g, unit, field)) {}
    int left = field[u->at.y][u->at.x];
    bool more = left > 0 && left != PATH_FAR && (left < start || u->moves < unit_full_moves(g, u->type, u->owner));      // or wait for a fresh start
    if (!more) u->order = ORDER_NONE;
    return more;
}

void unit_go(Game *g, int unit, Point goal)
{
    g->units[unit].goal = goal;
    g->units[unit].order = ORDER_GOTO;
    unit_keep_going(g, unit);
}

// --- Digging ---

static bool can_dig(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    return u->active && u->type == U_WORKER && !unit_aboard(g, unit) && !g->tiles[u->at.y][u->at.x].density;
}

bool unit_can_improve(const Game *g, int unit)
{
    const Tile *t = &g->tiles[g->units[unit].at.y][g->units[unit].at.x];
    return can_dig(g, unit) && (!t->improved || t->post) && !t->fort;
}

bool unit_can_post(const Game *g, int unit)
{
    const Tile *t = &g->tiles[g->units[unit].at.y][g->units[unit].at.x];
    return can_dig(g, unit) && land_takes_post(t->terrain) && !t->post && !t->fort;
}

bool unit_can_fort(const Game *g, int unit)
{
    const Tile *t = &g->tiles[g->units[unit].at.y][g->units[unit].at.x];
    return can_dig(g, unit) && !t->castle && tech_known(g, g->units[unit].owner, t->fort ? CASTLE_TECH : FORT_TECH);
}

bool unit_can_road(const Game *g, int unit)
{
    const Tile *t = &g->tiles[g->units[unit].at.y][g->units[unit].at.x];
    return can_dig(g, unit) && !t->road && !(t->river && path_rivers(g, g->units[unit].owner));      // a river is as good as a road, once they sail
}

// The nearest of a player's cities, which its new tracks belong to; or -1.
static int nearest_city(const Game *g, int player, Point at)
{
    int best = -1, least = 0;
    for (int i = 0; i < g->city_count; i++) {
        int dx = g->cities[i].center.x - at.x, dy = g->cities[i].center.y - at.y, d = dx * dx + dy * dy;
        if (g->cities[i].owner != player || (best >= 0 && d >= least)) continue;
        best = i;
        least = d;
    }
    return best;
}

int unit_improve_turns(const Game *g, int player) { return IMPROVE_TURNS - unit_more(g, player, U_WORKER); }
int unit_rail_turns(const Tile *t) { return t->road ? RAIL_TURNS : RAIL_BARE_TURNS; }

bool unit_can_rail(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    return can_dig(g, unit) && !g->tiles[u->at.y][u->at.x].rail && tech_known(g, u->owner, RAIL_TECH) && nearest_city(g, u->owner, u->at) >= 0;
}

// Work that keeps a team on its tile until it is done.
bool unit_is_digging(int order) { return order == ORDER_IMPROVE || order == ORDER_POST || order == ORDER_ROAD || order == ORDER_RAIL || order == ORDER_FORT; }

void unit_order(Game *g, int unit, Order order)
{
    Unit *u = &g->units[unit];
    if (order == ORDER_IMPROVE && !unit_can_improve(g, unit)) return;
    if (order == ORDER_POST && !unit_can_post(g, unit)) return;
    if (order == ORDER_ROAD && !unit_can_road(g, unit)) return;
    if (order == ORDER_RAIL && !unit_can_rail(g, unit)) return;
    if (order == ORDER_FORT && !unit_can_fort(g, unit)) return;
    if (order != u->order && order != ORDER_AUTO) g->tiles[u->at.y][u->at.x].work = 0;
    if (order == ORDER_AUTO) u->automatic = 1;
    if (order == ORDER_NONE) u->automatic = 0;
    u->order = order;
    if (unit_is_digging(order)) u->moves = 0;
}

// One stretch of a long road: on to the next bare tile, which is dug when the turn ends.
void unit_route(Game *g, int unit)
{
    Unit *u = &g->units[unit];
    Point next;
    for (;;) {
        const Tile *t = &g->tiles[u->at.y][u->at.x], *goal = &g->tiles[u->goal.y][u->goal.x];
        bool there = t->density && goal->density && t->city == goal->city;
        if (there || !road_step(g, u->owner, u->at, u->goal, &next)) { u->order = u->automatic ? ORDER_AUTO : ORDER_NONE; return; }
        if (unit_can_road(g, unit)) { u->moves = 0; return; }
        if (!unit_can_step(g, unit, next) || !unit_move(g, unit, next.x - u->at.x, next.y - u->at.y)) return;     // wait
    }
}

static void dig(Game *g, Unit *u)
{
    Tile *t = &g->tiles[u->at.y][u->at.x];
    bool fort = u->order == ORDER_FORT, post = u->order == ORDER_POST, rail = u->order == ORDER_RAIL, road = u->order == ORDER_ROAD || u->order == ORDER_ROUTE;
    int home = rail ? nearest_city(g, u->owner, u->at) : -1;
    Order after = u->order == ORDER_ROUTE ? ORDER_ROUTE : u->automatic ? ORDER_AUTO : ORDER_NONE;
    if (t->density || (road && (t->road || (t->river && path_rivers(g, u->owner)))) || (rail && (t->rail || home < 0))) { u->order = after; return; }
    if (++t->work < (rail ? unit_rail_turns(t) : road ? ROAD_TURNS : fort ? FORT_TURNS : unit_improve_turns(g, u->owner))) return;
    if (road) {
        t->road = 1;
        change_add(g, CHANGE_ROAD, u->at, t->city == NO_CITY ? 0 : t->city);
    } else if (rail) {                              // over ruins too
        t->rail = t->road = 1;
        t->ruins = 0;
        t->claimed = 1 + home;
        change_add(g, CHANGE_RAIL, u->at, t->city == NO_CITY ? 0 : t->city);
    } else if (fort) {                              // on what was a farm or a mine, if there was one
        t->fort = 1;
        t->improved = t->post = 0;
        t->castle = tech_known(g, u->owner, CASTLE_TECH);
    } else {
        t->improved = 1;
        t->post = post;
    }
    t->work = 0;
    u->order = after;
}

// Boats are looked after beside their own cities.
static bool at_home(const Game *g, const Unit *u)
{
    int reach = unit_is_boat(u->type) ? 1 : 0;
    for (int y = u->at.y - reach; y <= u->at.y + reach; y++)
        for (int x = u->at.x - reach; x <= u->at.x + reach; x++)
            if (map_inside(x, y) && g->tiles[y][x].density && g->cities[g->tiles[y][x].city].owner == u->owner) return true;
    return false;
}

void units_refresh(Game *g)
{
    air_ground(g);
    for (int i = 0; i < g->unit_count; i++) {
        Unit *u = &g->units[i];
        if (!u->active) continue;
        if (unit_is_digging(u->order) || u->order == ORDER_ROUTE) dig(g, u);
        if (!u->acted) {
            int heal = at_home(g, u) || g->tiles[u->at.y][u->at.x].fort ? HEAL_CITY : HEAL_FIELD;
            if (wonder_holder(g, W_HOSPITAL) == u->owner) heal *= HOSPITAL_TIMES;
            const Tile *t = &g->tiles[u->at.y][u->at.x];
            if (t->density && g->cities[t->city].owner == u->owner && city_has(&g->cities[t->city], B_HOSPITAL)) heal = HEALTH;
            u->damage = u->damage > heal ? u->damage - heal : 0;
        }
        if (!u->damage && u->order == ORDER_SLEEP) u->order = ORDER_NONE;
        u->acted = u->strode = u->rode = 0;
        u->moves = unit_full_moves(g, u->type, u->owner);
    }
}

// --- Experience ---

int unit_wins(const Unit *u) { return u->wins + u->veteran * VETERAN_WINS; }

Rank unit_rank(const Unit *u)
{
    int wins = unit_wins(u);
    return wins >= ELITE_WINS ? RANK_ELITE : wins >= VETERAN_WINS ? RANK_VETERAN : RANK_RECRUIT;
}

int unit_rank_percent(const Unit *u)
{
    static const uint8_t PERCENT[RANKS] = {0, VETERAN_PERCENT, ELITE_PERCENT};
    return PERCENT[unit_rank(u)];
}

void unit_won(Game *g, int unit)
{
    Unit *u = &g->units[unit];
    Rank before = unit_rank(u);
    if (u->wins < ELITE_WINS) u->wins++;
    if (unit_rank(u) == before || u->owner >= MAX_PLAYERS || !g->players[u->owner].human) return;
    event_add(g, (Event){.kind = EVENT_RANK, .who = u->owner, .other = NOBODY, .what = u->type, .extra = unit_rank(u), .at = u->at});
}

// --- Squads ---

_Static_assert(SQUAD == SQUAD_MATES + 1, "a squad is a unit and its mates");

int unit_men(const Unit *u) { return u->squad ? SQUAD : 1; }

static bool may_join(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    return u->active && !u->squad && u->moves && unit_is_soldier(u->type) && !unit_aboard(g, unit);
}

int unit_mates(const Game *g, int unit, int mates[SQUAD_MATES])
{
    const Unit *u = &g->units[unit];
    int count = 0;
    for (int y = u->at.y - 1; y <= u->at.y + 1; y++)
        for (int x = u->at.x - 1; x <= u->at.x + 1 && count < SQUAD_MATES; x++) {
            int n = map_inside(x, y) ? unit_soldier_at(g, (Point){x, y}) : -1;
            if (n >= 0 && n != unit && g->units[n].type == u->type && g->units[n].owner == u->owner && may_join(g, n)) mates[count++] = n;
        }
    return count;
}

bool unit_can_join(const Game *g, int unit)
{
    int mates[SQUAD_MATES];
    const Unit *u = &g->units[unit];
    return may_join(g, unit) && u->owner < MAX_PLAYERS && tech_known(g, u->owner, SQUAD_TECH) && unit_mates(g, unit, mates) == SQUAD_MATES;
}

bool unit_join(Game *g, int unit)
{
    int mates[SQUAD_MATES];
    if (!unit_can_join(g, unit)) return false;
    unit_mates(g, unit, mates);
    Unit *u = &g->units[unit];
    int wins = unit_wins(u), damage = u->damage;
    for (int i = 0; i < SQUAD_MATES; i++) {
        wins += unit_wins(&g->units[mates[i]]);
        damage += g->units[mates[i]].damage;
        unit_remove(g, mates[i]);
    }
    u->squad = 1;                                   // as skilled and as hurt as they were on average
    u->veteran = 0;
    u->wins = wins / SQUAD;
    u->damage = damage / SQUAD;
    u->moves = 0;
    u->acted = 1;
    u->order = ORDER_NONE;
    return true;
}

// --- Upgrades ---

int unit_upgrade_type(int type, int choice)
{
    static const uint8_t ALSO[UNIT_TYPES] = ALSO_TABLE;
    if (!choice) return UNITS[type].becomes;
    return ALSO[type] ? ALSO[type] : type;
}

int unit_upgrade_price(const Game *g, const Unit *u, int to) { return BUY_FEE + (unit_info(g, u->owner, to)->cost - unit_of(g, u)->cost) * BUY_GOLD * unit_men(u); }

UpgradeState unit_upgrade_state(const Game *g, int unit, int to)
{
    const Unit *u = &g->units[unit];
    if (!u->active || to == u->type || (to != unit_upgrade_type(u->type, 0) && to != unit_upgrade_type(u->type, 1))) return UPGRADE_NEVER;
    if (!tech_known(g, u->owner, UNITS[to].tech)) return UPGRADE_TECH;
    if (!at_home(g, u)) return UPGRADE_AWAY;
    return u->moves ? UPGRADE_READY : UPGRADE_TIRED;
}

bool unit_upgrade_to(Game *g, int unit, int to)
{
    Unit *u = &g->units[unit];
    if (unit_upgrade_state(g, unit, to) != UPGRADE_READY) return false;
    int cost = unit_upgrade_price(g, u, to);
    if (g->players[u->owner].gold < cost) return false;
    g->players[u->owner].gold -= cost;
    u->type = to;
    u->moves = 0;
    u->acted = 1;
    return true;
}

int unit_upgrade_cost(const Game *g, int unit)
{
    int type = g->units[unit].type, to = unit_upgrade_type(type, 0);
    return unit_upgrade_state(g, unit, to) == UPGRADE_READY ? unit_upgrade_price(g, &g->units[unit], to) : 0;
}

bool unit_upgrade(Game *g, int unit) { return unit_upgrade_to(g, unit, unit_upgrade_type(g->units[unit].type, 0)); }
