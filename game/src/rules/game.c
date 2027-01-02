#include "game.h"

#include <stdlib.h>
#include <string.h>
#include "ai.h"
#include "caravan.h"
#include "city.h"
#include "combat.h"
#include "great.h"
#include "history.h"
#include "map.h"
#include "players.h"
#include "roads.h"
#include "rules.h"
#include "units.h"
#include "wild.h"

// The closest free tile to a point. A good start always has some.
static Point nearby(const Game *g, Point at)
{
    for (int range = 1; range <= START_ROOM_RANGE + 1; range++)
        for (int y = at.y - range; y <= at.y + range; y++)
            for (int x = at.x - range; x <= at.x + range; x++)
                if ((x != at.x || y != at.y) && unit_move_cost(g, NOBODY, (Point){x, y}) && unit_at(g, (Point){x, y}) < 0)
                    return (Point){x, y};
    return at;
}

// Two steps away, to the side if possible, so the two groups are easy to tell apart.
static Point beside(const Game *g, Point at)
{
    static const Point AWAY[] = {{2, -2}, {-2, 2}, {2, 0}, {0, 2}, {-2, 0}, {0, -2}, {2, 2}, {-2, -2}};
    for (int i = 0; i < 8; i++) {
        Point half = {at.x + AWAY[i].x / 2, at.y + AWAY[i].y / 2}, to = {at.x + AWAY[i].x, at.y + AWAY[i].y};
        if (unit_move_cost(g, NOBODY, half) && unit_move_cost(g, NOBODY, to) && unit_at(g, to) < 0) return to;
    }
    return nearby(g, at);
}

static void add_player(Game *g, int player, Point start)
{
    unit_add(g, U_SETTLER, player, start);
    unit_reveal(g, player, start, SIGHT + 1);
    Point second = beside(g, start);
    unit_add(g, U_SETTLER, player, second);
    unit_reveal(g, player, second, SIGHT + 1);
}

static void count_land(Game *g)
{
    g->land = 0;
    for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) g->land += map_buildable(g, x, y);
}

void game_new(Game *g, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    g->player_count = 1;
    g->players[0] = (Player_State){.alive = 1, .human = 1, .researching = NO_TECH, .target_city = NO_CITY, .gold = START_GOLD};
    map_generate(g, seed);
    count_land(g);
    g->turn = 1;
    add_player(g, 0, map_start(g));
}

// Picks starts one by one, each good and far from the ones before.
// Among islands, each on one of its own; of two continents, half of them on each.
static void pick_starts(const Game *g, int count, Point *starts)
{
    static uint8_t land[MAP_MAX][MAP_MAX];
    bool apart = g->world != WORLD_LAND, islands = g->world == WORLD_ISLANDS;
    int share = islands ? 1 : (count + 1) / 2, least = islands ? ISLAND_HOME_MIN : CONTINENT_MIN;
    int size[256] = {0};
    if (apart) {
        map_regions(g, false, land);
        for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) size[land[y][x]]++;
    } else starts[0] = map_start(g);
    for (int n = apart ? 0 : 1; n < count; n++) {
        int best = -1;
        starts[n] = n ? starts[0] : map_start(g);
        for (int y = 0; y < map_size; y++)
            for (int x = 0; x < map_size; x++) {
                int site = map_site_score(g, x, y), nearest = map_size;
                if (site < 0) continue;
                int there = 0;
                for (int i = 0; i < n && apart; i++) there += land[starts[i].y][starts[i].x] == land[y][x];
                if (apart && (size[land[y][x]] < least || there >= share)) continue;
                for (int i = 0; i < n; i++) {
                    int dx = abs(x - starts[i].x), dy = abs(y - starts[i].y), d = dx > dy ? dx : dy;
                    if (d < nearest) nearest = d;
                }
                int score = (nearest > map_size * 5 / 12 ? map_size * 5 / 12 : nearest) * 12 + site;
                if (score > best) { best = score; starts[n] = (Point){x, y}; }
            }
    }
}

void game_setup(Game *g, uint32_t seed, int players, int difficulty) { game_setup_world(g, seed, players, difficulty, WORLD_LAND); }

void game_setup_world(Game *g, uint32_t seed, int players, int difficulty, World world)
{
    game_setup_with(g, &(GameSetup){seed, players, difficulty, world, {ANYONE, ANYONE, ANYONE, ANYONE}});
}

// Fills in whoever was not chosen, with nobody twice.
static void pick_peoples(Game *g, const GameSetup *s, int next)
{
    int taken = 0;
    for (int p = 0; p < s->players; p++) if (s->people[p] < PEOPLES) taken |= 1 << s->people[p];
    for (int p = 0; p < s->players; p++) {
        int people = s->people[p];
        if (people >= PEOPLES) {
            while (taken >> next & 1) next = (next + 1) % PEOPLES;
            taken |= 1 << (people = next);
        }
        g->players[p].people = 1 + people;
        g->players[p].nature = people;
    }
}

void game_setup_with(Game *g, const GameSetup *s)
{
    int players = s->players;
    Point starts[MAX_PLAYERS];
    memset(g, 0, sizeof *g);
    g->player_count = players;
    g->difficulty = s->difficulty;
    g->world = s->world;
    g->size = s->size;
    g->winner = NOBODY;
    map_generate(g, s->seed);
    count_land(g);
    g->turn = 1;
    pick_starts(g, players, starts);
    // Nobody always gets the best start.
    for (int i = players - 1; i > 0; i--) {
        int j = rng_next(&g->rng) % (i + 1);
        Point t = starts[i]; starts[i] = starts[j]; starts[j] = t;
    }
    int first = rng_next(&g->rng) % PEOPLES;
    for (int p = 0; p < players; p++) {
        g->players[p] = (Player_State){.alive = 1, .human = p < (s->humans ? s->humans : 1), .researching = NO_TECH, .target_city = NO_CITY, .gold = START_GOLD};
        add_player(g, p, starts[p]);
        unit_add(g, U_WARRIOR, p, nearby(g, starts[p]));
        unit_add(g, U_SCOUT, p, nearby(g, starts[p]));
    }
    pick_peoples(g, s, first);
    wild_place(g, starts, players);
    units_see(g);
}

static void clear_old_ruins(Game *g)
{
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            Tile *t = &g->tiles[y][x];
            if (t->ruins && g->turn + 1 - t->claimed >= RUINS_TURNS) t->ruins = t->claimed = 0;
        }
}

// Units the human has given a standing order, one at a time. False when all are done.
static bool run_order(Game *g, TurnWork *w)
{
    while (w->index < g->unit_count) {
        int i = w->index++;
        const Unit *u = &g->units[i];
        if (!u->active || !g->players[u->owner].human || (u->order != ORDER_GOTO && u->order != ORDER_AUTO && !(u->automatic && unit_is_digging(u->order)) && u->order != ORDER_ROUTE && u->order != ORDER_TRADE && u->order != ORDER_SUPPLY)) continue;
        if (u->order == ORDER_GOTO) unit_keep_going(g, i);
        else if (u->order == ORDER_ROUTE) unit_route(g, i);
        else if (u->type == U_WORKER) ai_worker(g, i);
        else if (u->order != ORDER_AUTO) caravan_go(g, i);
        else ai_scout(g, i);
        return true;
    }
    return false;
}

static void run_automatic_cities(Game *g)
{
    for (int i = 0; i < g->city_count; i++) {
        City *c = &g->cities[i];
        if (g->players[c->owner].human && c->automatic && (c->item == ITEM_NONE || c->item == ITEM_WEALTH)) city_set_item(g, i, ai_pick_item(g, i, false));
    }
}

// --- Turns ---

bool game_next_person(Game *g)
{
    for (int p = 0; p < g->player_count; p++)
        if (g->players[p].human && !g->players[p].moved) { g->now = p; return true; }
    return false;
}

int game_people(const Game *g)
{
    int n = 0;
    for (int p = 0; p < g->player_count; p++) n += g->players[p].human && (g->players[p].alive || !g->players[p].moved);
    return n;
}

// The fallen sit out, but someone has to keep watching.
static void new_round(Game *g)
{
    for (int p = 0; p < g->player_count; p++) if (g->players[p].alive) g->players[p].moved = 0;
    for (int p = 0; p < g->player_count && !game_people(g); p++) if (g->players[p].human) g->players[p].moved = 0;
}

void turn_start(Game *g, TurnWork *w)
{
    *w = (TurnWork){0};
    g->change_count = 0;
    g->event_count = 0;
    ai_workers_start();
}

static bool next_index(TurnWork *w, int count)
{
    if (++w->index < count) return true;
    w->index = 0;
    w->phase++;
    return true;
}

bool turn_step(Game *g, TurnWork *w)
{
    switch ((TurnPhase)w->phase) {
    case TURN_ORDERS:
        if (run_order(g, w)) return true;
        run_automatic_cities(g);
        w->phase++;
        w->index = 0;
        return true;
    case TURN_RIVALS:
        if (w->index == g->player_count) {          // then the raiders
            if (!wild_step(g, &w->ready, &w->unit)) { w->ready = false; w->unit = 0; w->index++; }
            return true;
        }
        if (w->index > g->player_count) {
            g->change_count = 0;            // from here on, only what the cities do
            w->phase++;
            w->index = 0;
            return true;
        }
        if (!g->players[w->index].alive || g->players[w->index].human) { w->index++; return true; }
        if (!w->ready) { ai_start(g, w->index); w->ready = true; return true; }
        if (!ai_step(g)) { w->ready = false; w->index++; }
        return true;
    case TURN_CITIES:
        if (w->index == 0) combat_burn(g);
        if (w->index < g->city_count) {
            city_take_turn(g, w->index);
            city_produce(g, w->index);
        }
        return next_index(w, g->city_count);
    case TURN_PLAYERS:
        if (w->index < g->player_count && g->players[w->index].alive) { player_take_turn(g, w->index); great_take_turn(g, w->index); }
        return next_index(w, g->player_count);
    case TURN_ROADS:
        roads_update(g);
        units_leave_shut_land(g);
        clear_old_ruins(g);
        w->phase++;
        return true;
    case TURN_WORKERS:
        if (!w->unit) { units_refresh(g); w->unit = 1; return true; }
        if (!w->ready) { workers_prepare(g); w->ready = true; return true; }
        if (w->index < g->city_count) {
            units_index(g);
            workers_city(g, w->index);
            units_index_end();
        }
        next_index(w, g->city_count);
        if (w->phase != TURN_WORKERS) w->ready = false;
        return true;
    case TURN_FINISH:
        if (!w->ready) { units_see(g); w->ready = true; return true; }
        players_count_land(g);
        players_check_alive(g);
        dominion_take_turn(g);
        players_check_win(g);
        new_round(g);
        g->turn++;
        history_take(g);
        w->phase++;
        return false;
    case TURN_DONE: break;
    }
    return false;
}

void game_end_turn(Game *g)
{
    TurnWork w;
    turn_start(g, &w);
    while (turn_step(g, &w)) {}
}
