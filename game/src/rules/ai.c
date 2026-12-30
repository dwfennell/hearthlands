// How a rival thinks. Each turn it sizes up the world, picks a stance, then runs
// its cities and units one at a time. Every ai_step call does a little of that.
// It knows only what its own units and cities have seen, plus the standings that
// the human can also look up.
#include "ai.h"

#include <stdlib.h>
#include <string.h>
#include "air.h"
#include "caravan.h"
#include "city.h"
#include "combat.h"
#include "government.h"
#include "great.h"
#include "known.h"
#include "league.h"
#include "map.h"
#include "path.h"
#include "players.h"
#include "roads.h"
#include "rules.h"
#include "space.h"
#include "ties.h"
#include "units.h"
#include "wild.h"

#define SITE_ROWS 6                 // rows of city sites weighed in one step
#define SITE_MIN 26                 // a site worth a settler
#define SITE_REACH 40               // moves that settlers would walk
#define SITE_LOOK 5                 // and how many further they look each time
#define SITE_SPACING 7              // rivals leave their cities room to spread
#define TIGHT_SPACING 5             // what settlers make do with when nothing roomier is left
#define TIGHT_MIN 16                // and how good such a place must be
#ifndef LEAGUE_ALARM
#define LEAGUE_ALARM 40             // and whoever leads the Trade League
#endif
#define LATE_TURN 65                // from here on it heads for the ship,
#define SHIP_ALARM 80              // how much more a rival wants to fight whoever has a launch site
#define WIDE_ENOUGH 14              // tiles before a rival's city is told to build up
#define SEARCHERS 6                 // most soldiers of one player that look for an enemy
#define UNIT_STEPS 8                // most actions for one unit in one turn
#define NEAR 4                      // tiles that count as gathered
#define NO_UNIT -1

// Three numbers that say how much a people cares for war, room and learning, and one
// habit that everybody can come to know it by. Tuned over many games to be about even.
Nature NATURE[PEOPLES] = {
    [ASHFOLK] = {8, 7, 9, RAIDS}, [TIDEWARDENS] = {3, 6, 5, TRADES}, [OAKHOLDERS] = {4, 8, 5, LEARNS},
    [STONEKIN] = {4, 7, 9, BUILDS}, [SUNFIELDERS] = {5, 9, 8, SPREADS}, [FROSTMERE] = {5, 8, 8, HOLDS},
    [REEDFOLK] = {3, 6, 8, GROWS}, [DUSKMARCH] = {6, 8, 7, WAITS},
};
static const Nature *nature_of(const Game *g, int player) { return &NATURE[g->players[player].nature % PEOPLES]; }
static bool habit(const Game *g, int player, Habit h) { return nature_of(g, player)->habit == h; }

#define RAID_WISH 30
#define RAID_UNTIL 110
#define RAID_NEED 60
#define RIDERS 14
#define TRADE_PEACE 30
#define SPREAD_WISH 15
#define HOLD_PEACE 10
#define GRUDGE 50
#define GROW_PEACE 10
#define GROW_WORTH 15               // more for all that makes room for people
#define WAIT_PEACE 20
#define PREY_AT 150                 // percent of the other's strength
#define PREY_WISH 35
#define WAIT_ARMY 10                // how much more it wants soldiers in peace
#define TALL_ENOUGH 9
#define SETTLERS 4                  // under way at once, at the least
#define OVERRUN 4                   // times a city's defense near it, and the army stays home
#define HOLD_WALLS 20
#define FEW_CITIES 6                // enough for the builders, and more on a large map
#define FEW_CITIES_LARGE 10
#define SIEGE_ONE_IN 3              // of its soldiers, how many shoot
#define SIEGE_BUILDS 2              // the builders bring more engines to a siege
#define SIEGE_RAIDS 5               // and the raiders would rather ride

// Units move in rounds: those who shoot, so the others find the enemy hurt, and then the
// others. On a march, soldiers who found their own people in the way try again, twice.
typedef enum { ROUND_SHOOT, ROUND_MOVE, ROUND_AGAIN, ROUND_LAST } Round;

typedef enum { AI_LOOK, AI_LANDS, AI_GUARD, AI_SITES, AI_PLAN, AI_ROUTE, AI_CITIES, AI_ROADS, AI_FORTS, AI_UNITS, AI_DONE } AiPhase;

// Rebuilt every turn, so none of it needs saving.
static struct {
    uint8_t player, phase;
    int index, steps;
    int16_t danger[MAP_MAX][MAP_MAX];     // enemy attack strength that could land here
    int8_t site[MAP_MAX][MAP_MAX];        // worth as a city, or -1
    int8_t tight[MAP_MAX][MAP_MAX];       // the same for places too near another city to be a site
    int best_site, sites;
    PathField route;                        // to the target city, or to the rally point
    uint8_t post[MAX_UNITS];                // the city this unit guards, or NO_CITY
    uint8_t guards[MAX_CITIES];
    Point taken[MAX_CITIES];                // sites already promised to a settler
    int taken_count, searchers;     // searchers: soldiers sent this turn to look for an enemy
    int threatened;                         // the city most in danger, or -1
    int16_t worry[MAX_CITIES];              // strength of soldiers in sight who stand near it, at war or not
    int wary;                               // the city with most reason to worry, or -1
    bool outarmed;                          // someone near is much stronger
    bool charge;                            // enough of the army stands before the target
    // The sea.
    uint8_t region[MAP_MAX][MAP_MAX];     // which piece of land, or 0
    bool home[256];                         // regions with a city of its own
    uint8_t region_sites[256];              // good city sites in each
    Point far_site;                         // the best one that needs a boat
    int far_sites, far_worth;
    int eyed;                               // whom it would like to attack, or -1
    bool overseas, sea_foes;                // the target needs boats; enemy boats in sight
    int boats;
    int round;                      // of the units: see Round
    Point forts[MAX_CITIES];                // where workers should build one, or a castle
    int fort_count;
    PathField *seeking;                     // the field being worked out, a piece at a time
    PathField gather, board, dock, pickup, landing, shore;      // see plan_sea
} ai;

static int far(Point a, Point b)
{
    int dx = abs(a.x - b.x), dy = abs(a.y - b.y);
    return dx > dy ? dx : dy;
}

static bool mine(const Game *g, int city) { return g->cities[city].owner == ai.player; }
static bool sees(const Game *g, Point p) { return g->tiles[p.y][p.x].visible >> ai.player & 1; }
static int region_at(Point p) { return ai.region[p.y][p.x]; }
static bool knows(const Game *g, int player, Point p) { return g->tiles[p.y][p.x].seen >> player & 1; }

static int center_defense(const Game *g, int city)
{
    return combat_defense_strength(g, U_SWORDSMAN, g->cities[city].center) / 100;
}

// --- Looking around ---

#define WARY_REACH 6                // tiles from a city where soldiers of others make it uneasy
#define WARY_LEAST 16               // and how much attack strength that takes

// Strangers' soldiers near its cities, even in peace. Those at home in their own towns do not count.
static void look_for_gathering(Game *g)
{
    Player_State *me = &g->players[ai.player];
    int seen = 0;
    memset(ai.worry, 0, sizeof ai.worry);
    ai.wary = -1;
    static int from[MAX_CITIES][MAX_PLAYERS];
    memset(from, 0, sizeof from);
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner == ai.player || u->owner >= MAX_PLAYERS || !unit_is_soldier(u->type) || !sees(g, u->at) || unit_aboard(g, i)) continue;
        const Tile *t = &g->tiles[u->at.y][u->at.x];
        if (t->density && g->cities[t->city].owner == u->owner) continue;
        for (int c = 0; c < g->city_count; c++)
            if (mine(g, c) && far(g->cities[c].center, u->at) <= WARY_REACH) from[c][u->owner] += UNITS[u->type].attack * unit_men(u) * (HEALTH - u->damage / 2) / HEALTH;
    }
    int worst = 0;
    for (int c = 0; c < g->city_count; c++) {
        if (!mine(g, c)) continue;
        int defense = center_defense(g, c);
        for (int p = 0; p < g->player_count; p++) {
            if (me->wary >> p & 1 && from[c][p] >= WARY_LEAST / 2) seen |= 1 << p;      // it takes less to stay so
            if (from[c][p] < WARY_LEAST || from[c][p] <= defense) continue;
            ai.worry[c] += from[c][p];
            seen |= 1 << p;
        }
        if (ai.worry[c] > worst) { worst = ai.worry[c]; ai.wary = c; }
    }
    for (int p = 0; p < g->player_count; p++)
        if ((seen & ~me->wary) >> p & 1 && g->players[p].human && !at_war(g, ai.player, p)) event_add(g, (Event){.kind = EVENT_WARY, .who = ai.player, .other = p});
    me->wary = (me->wary & 0xF0) | seen;             // the upper half: allies
}

static void look(const Game *g)
{
    memset(ai.danger, 0, sizeof ai.danger);
    ai.sea_foes = false;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || !at_war(g, ai.player, u->owner) || unit_is_civilian(u->type) || !sees(g, u->at) || unit_aboard(g, i) || wild_guard(g, u)) continue;
        // A galley may be full of soldiers.
        int power = unit_capacity(u->type) ? 10 : UNITS[u->type].attack * (u->squad ? 2 : 1);
        ai.sea_foes |= unit_is_boat(u->type);
        int reach = unit_full_moves(g, u->type, u->owner) + 1, attack = power * (HEALTH - u->damage / 2) / HEALTH;
        for (int y = u->at.y - reach; y <= u->at.y + reach; y++)
            for (int x = u->at.x - reach; x <= u->at.x + reach; x++)
                if (map_inside(x, y)) ai.danger[y][x] += attack;
    }
    ai.threatened = -1;
    int worst = 0;
    for (int i = 0; i < g->city_count; i++) {
        Point c = g->cities[i].center;
        if (!mine(g, i) || ai.danger[c.y][c.x] <= worst) continue;
        worst = ai.danger[c.y][c.x];
        ai.threatened = i;
    }
}

// Which lands are its own. Before the first city, wherever its people stand.
static void look_at_lands(const Game *g)
{
    map_regions(g, true, ai.region);
    memset(ai.home, 0, sizeof ai.home);
    ai.boats = 0;
    bool any = false;
    for (int i = 0; i < g->city_count; i++) if (mine(g, i)) any = ai.home[region_at(g->cities[i].center)] = true;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner != ai.player) continue;
        ai.boats += unit_is_boat(u->type);
        if (!any && !unit_is_boat(u->type)) ai.home[region_at(u->at)] = true;
    }
    ai.home[0] = false;
}

// tight: is it nearer to a city than a site should be?
static int site_worth(const Game *g, int x, int y, bool *tight)
{
    static const int8_t WORTH[] = {[T_OCEAN] = 0, [T_COAST] = 2, [T_GRASS] = 2, [T_PLAINS] = 2, [T_FOREST] = 2, [T_HILLS] = 1, [T_MOUNTAIN] = 0};
    if (!map_buildable(g, x, y) || !knows(g, ai.player, (Point){x, y}) || g->tiles[y][x].density) return -1;
    *tight = false;
    for (int i = 0; i < g->city_count; i++) {
        int d = far(g->cities[i].center, (Point){x, y});
        if (d < TIGHT_SPACING) return -1;
        *tight |= d < SITE_SPACING;
    }
    int total = 0;
    for (int v = -3; v <= 3; v++)
        for (int u = -3; u <= 3; u++) {
            if (!map_inside(x + u, y + v)) continue;
            const Tile *t = &g->tiles[y + v][x + u];
            if (t->city != NO_CITY) continue;
            total += WORTH[t->terrain] + (t->river ? 1 : 0) + (good_seen(g, ai.player, t) ? 4 : 0);
        }
    total = total * 2 / 3 + (g->tiles[y][x].river ? 5 : 0);
    return total > 127 ? 127 : total;
}

static void weigh_sites(const Game *g, int row)
{
    if (row == 0) {
        ai.best_site = ai.sites = ai.far_sites = ai.far_worth = 0;
        memset(ai.region_sites, 0, sizeof ai.region_sites);
    }
    int capital = player_capital(g, ai.player);
    for (int y = row; y < row + SITE_ROWS && y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            bool tight = false;
            int worth = site_worth(g, x, y, &tight);
            ai.site[y][x] = tight ? -1 : worth;
            ai.tight[y][x] = tight ? worth : -1;
            if (tight || worth < SITE_MIN) continue;
            int region = ai.region[y][x];
            if (ai.region_sites[region] < 255) ai.region_sites[region]++;
            if (!ai.home[region]) {
                int nice = worth * 2 - (capital >= 0 ? far(g->cities[capital].center, (Point){x, y}) : 0);
                ai.far_sites++;
                if (nice > ai.far_worth) { ai.far_worth = nice; ai.far_site = (Point){x, y}; }
                continue;
            }
            ai.sites++;
            if (worth > ai.best_site) ai.best_site = worth;
        }
}

// Starts on a field that covers the whole map; ai_step goes on with it.
static void seek(const Game *g, bool sea, const Point *goals, int count, int limit, PathField *out)
{
    path_begin(g, sea ? 0 : ai.player, sea, goals, count, limit);
    ai.seeking = out;
}

// --- Plans ---

// The least distance between two players' cities, among those `a` knows about.
static int gap_between(const Game *g, int a, int b)
{
    int best = map_size;
    for (int i = 0; i < g->city_count; i++)
        for (int j = 0; j < g->city_count; j++) {
            if (g->cities[i].owner != a || g->cities[j].owner != b || !knows(g, a, g->cities[j].center)) continue;
            int d = far(g->cities[i].center, g->cities[j].center);
            if (d < best) best = d;
        }
    return best;
}

#define CAPITAL_PRIZE 14            // how much more a capital is worth attacking

static bool is_capital(const Game *g, int city) { return player_capital(g, g->cities[city].name / 16) == city; }

#define TOO_CLOSE 50                // to winning, for anyone to sell them peace or stay their friend
// How close someone is to winning, 0 to 100. Rivals gang up on the leader.
static int menace(const Game *g, int player)
{
    int share = g->players[player].land * 100 / (g->land ? g->land : 1), m = 0;
    int near = players_dominion(g) * 2 / 3;
    if (share > near) m = (share - near) * 5;
    if (space_city(g, player) >= 0) m += space_flying(g, player) ? 100 : 40;
    if (league_leads(g, player)) m += LEAGUE_ALARM;
    int held = player_capitals(g, player);
    if (held > 1) m += held * 100 / g->player_count - 25;
    return m > 100 ? 100 : m;
}

// Whoever has a launch site is about to win.
static int race_to_stop(const Game *g, int other) { return space_city(g, other) >= 0 ? SHIP_ALARM : 0; }

// Someone besides these two has one, which matters more than their quarrel.
static bool race_elsewhere(const Game *g, int player, int from)
{
    if (race_to_stop(g, from) || race_to_stop(g, player)) return false;
    for (int o = 0; o < g->player_count; o++) if (o != player && o != from && race_to_stop(g, o)) return true;
    return false;
}

// With a second capital in hand, a rival wants them all.
#define AMBITION 40
static int ambition(const Game *g, int player, int other)
{
    if (player_capitals(g, player) < 2) return 0;
    for (int p = 0; p < g->player_count; p++) {
        int capital = player_capital(g, p);
        if (capital >= 0 && g->cities[capital].owner == other) return AMBITION;
    }
    return 0;
}

static bool can_sail(const Game *g)
{
    Point dock;
    if (!tech_known(g, ai.player, UNITS[U_GALLEY].tech) && !tech_known(g, ai.player, UNITS[U_GALLEON].tech)) return false;
    for (int i = 0; i < g->city_count; i++) if (mine(g, i) && city_dock(g, i, false, &dock)) return true;
    return false;
}

// Is any city of theirs on land it can walk to?
static bool within_walking(const Game *g, int other)
{
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == other && knows(g, ai.player, g->cities[i].center) && ai.home[region_at(g->cities[i].center)]) return true;
    return false;
}

#define SEA_REACH 36
// Gold with nothing left to buy tempts a ruler to raise an army: 0 to 40.
#define RICH_FROM 250
#define RICH_WAR 100                // percent of that which adds to the wish for war
static int riches(const Game *g, int player)
{
    int over = (g->players[player].gold - RICH_FROM) / 15;
    return over < 0 ? 0 : over > 40 ? 40 : over;
}

#define FEELING_WISH 10              // how much less it wants a war for each step of its feelings
#define RESTLESS_FROM 15            // turns of peace with everyone, after which it wants war more each turn with those it does not like
#define RESTLESS_MOST 30
static int restless(const Game *g, int player)
{
    const Player_State *p = &g->players[player];
    int calm = RESTLESS_FROM + RESTLESS_MOST;
    bool met = false;
    for (int o = 0; o < g->player_count; o++) {
        if (o == player || !g->players[o].alive || p->relation[o] == UNMET) continue;
        met = true;
        if (p->since[o] < calm) calm = p->since[o];
    }
    return met && calm > RESTLESS_FROM ? calm - RESTLESS_FROM : 0;
}

#define SEA_TEMPER 60               // percent of a people's temper that shows in wars over the sea
static bool is_army(const Game *g, int unit);
static int wish_for_war(const Game *g, int other)
{
    int me = ai.player, mine_now = player_strength(g, me), theirs = player_strength(g, other) + 10;
    int gap = gap_between(g, me, other);
    static const uint8_t GRACE[] = GRACE_TURNS;
    if (g->players[other].human && g->turn < GRACE[g->difficulty % 3]) return 0;
    int greed = ambition(g, me, other), feeling = ties_feeling(g, me, other), alarm = race_to_stop(g, other);
    if (feeling >= FRIENDLY_FROM) return 0;
    if (tech_known(g, me, LEAGUE_TECH) && league_offices(g, me) * 3 >= league_needed(g, me) * 2 && !alarm) return 0;      // it wins in peace
    bool by_sea = !within_walking(g, other);
    if (by_sea && !can_sail(g)) return 0;
    if (gap > (by_sea ? SEA_REACH : greed ? 30 : 18)) return 0;
    if (by_sea) gap = gap / 2;                      // ships are quick
    int ratio = mine_now * 100 / theirs;
    if (ratio > 250) ratio = 250;
    int fierce = nature_of(g, me)->war * 6;
    if (by_sea) fierce = (fierce * SEA_TEMPER + 30 * (100 - SEA_TEMPER)) / 100;
    int temper = 0;
    if (habit(g, me, RAIDS)) temper = g->turn < RAID_UNTIL && !by_sea ? RAID_WISH : 0;                 // strike before anyone is ready
    if (habit(g, me, TRADES)) temper = -TRADE_PEACE;
    if (habit(g, me, SPREADS)) temper = ai.sites ? 0 : SPREAD_WISH;                          // no more room of its own
    if (habit(g, me, HOLDS)) temper = -HOLD_PEACE;
    if (habit(g, me, GROWS)) temper = -GROW_PEACE;
    if (habit(g, me, WAITS)) temper = ratio >= PREY_AT ? PREY_WISH : -WAIT_PEACE;                  // the ratio picks the weakest
    return (feeling < COOL_BELOW ? restless(g, me) : 0) - feeling * FEELING_WISH + temper + fierce + riches(g, me) * RICH_WAR / 100 + (ai.sites ? 0 : 20) + (ratio - 100) / 3 - gap + g->turn / 5 + menace(g, other) + alarm + greed;
}

// Wars over the sea take longer to get going.
#define VAIN 30
#define MAKE_UP 60                  // how much readier for peace while someone else builds a ship
#define MARCH_LONG 14               // turns on the way before it looks for another target
#define SEA_TIRED 75                 // percent, where 200 is as on land
// How much more it would rather fight on than have peace; below 0 it wants peace.
static int peace_lacks(const Game *g, int player, int from)
{
    const Player_State *p = &g->players[player];
    int ratio = player_strength(g, player) * 100 / (player_strength(g, from) + 10);
    int vain = p->marching > MARCH_LONG && p->target_city != NO_CITY && g->cities[p->target_city].owner == from ? VAIN : 0;       // getting nowhere
    int tired = vain + p->since[from] * (g->world == WORLD_ISLANDS ? SEA_TIRED : 200) / 100, eager = nature_of(g, player)->war * 6;
    if (g->world == WORLD_ISLANDS) eager = (eager * SEA_TEMPER + 30 * (100 - SEA_TEMPER)) / 100;
    if (habit(g, player, TRADES)) tired += 40;
    if (habit(g, player, HOLDS)) eager += GRUDGE;
    if (race_elsewhere(g, player, from)) tired += MAKE_UP;
    return eager + menace(g, from) + ambition(g, player, from) - tired - (100 - ratio) / 2 - 20;
}

bool ai_accepts_peace(const Game *g, int player, int from)
{
    return at_war(g, player, from) && g->players[player].since[from] >= PEACE_SOONEST && peace_lacks(g, player, from) < 0;
}

#define PRICE_LEAST 30
#define PRICE_FRESH 5               // how much more it lacks for each turn before PEACE_SOONEST
#define PRICE_TURNS 40              // the price of the first turn doubles in this many
#define PRICE_MOST 9990
int ai_peace_price(const Game *g, int player, int from)
{
    if (!at_war(g, player, from)) return PEACE_NEVER;
    if (ai_accepts_peace(g, player, from)) return 0;
    if (menace(g, from) >= TOO_CLOSE || race_to_stop(g, from)) return PEACE_NEVER;
    int lacks = peace_lacks(g, player, from), fresh = PEACE_SOONEST - g->players[player].since[from];
    if (lacks < 0) lacks = 0;
    if (fresh > 0) lacks += fresh * PRICE_FRESH;
    int price = (PRICE_LEAST + lacks * (PRICE_TURNS + g->turn) / PRICE_TURNS + 9) / 10 * 10;
    return price > PRICE_MOST ? PRICE_MOST : price;
}

#define JOIN_WISH 10                // how much it must want the war itself; alone it takes 60
#define JOIN_READY 110              // percent of the enemy's strength that both friends need together
JoinAnswer ai_joins_war(const Game *g, int player, int from, int against)
{
    const Player_State *p = &g->players[player];
    if (p->relation[against] == UNMET) return JOIN_STRANGERS;
    for (int o = 0; o < g->player_count; o++) if (o != player && g->players[o].alive && at_war(g, player, o)) return JOIN_BUSY;
    if (!war_allowed(g, player, against)) return JOIN_TREATY;
    if (p->wary >> from & 1) return JOIN_WARY;
    ai.player = player;
    ai.sites = 1;                                           // as if it had room of its own
    look_at_lands(g);
    if (gap_between(g, player, against) >= map_size || (!within_walking(g, against) && !can_sail(g))) return JOIN_FAR;
    int both = player_strength(g, player) + player_strength(g, from);
    if (both * 100 < (player_strength(g, against) + 10) * JOIN_READY) return JOIN_WEAK;
    if (ties_allied(g, player, from)) return JOIN_YES;
    return wish_for_war(g, against) + ties_feeling(g, player, from) * FEELING_WISH >= JOIN_WISH ? JOIN_YES : JOIN_NO;
}

#define EASY 20                     // most that adds to the wish for war, or takes from it
#define EASY_AT 4
// Could the army it has take a city of theirs that it knows? Strong walls everywhere put it off.
static int easy_prey(const Game *g, int other, int army)
{
    int weakest = 1000;
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == other && knows(g, ai.player, g->cities[i].center) && ai.home[region_at(g->cities[i].center)]) {
            int d = center_defense(g, i);
            if (d < weakest) weakest = d;
        }
    if (weakest == 1000) return 0;
    int ease = (army * 2 / (weakest + 1) - EASY_AT) * 5;
    return ease > EASY ? EASY : ease < -EASY ? -EASY : ease;
}

#define SEA_READY 90
#define KEEP_UP 30                  // how much more it wants soldiers when a neighbor has many more
#define KEEP_UP_FROM 95             // percent of the neighbor's strength
static void compare_armies(const Game *g)
{
    int me = ai.player, mine_now = player_strength(g, me);
    ai.outarmed = false;
    for (int o = 0; o < g->player_count; o++)
        if (o != me && g->players[o].alive && g->players[me].relation[o] != UNMET && gap_between(g, me, o) <= 18)
            ai.outarmed |= mine_now * 100 < player_strength(g, o) * KEEP_UP_FROM;
}

// A ship has to be stopped, whatever other wars there are.
#define STOP_READY 60               // percent of the builder's strength that is enough
static void join_the_race(Game *g)
{
    int me = ai.player;
    for (int o = 0; o < g->player_count; o++) if (o != me && g->players[o].alive && at_war(g, me, o) && race_to_stop(g, o)) return;
    for (int o = 0; o < g->player_count; o++)
        if (g->players[o].alive && war_allowed(g, me, o) && race_to_stop(g, o) && wish_for_war(g, o) >= 60) { war_declare(g, me, o); return; }
}

// Would it be, or stay, the ally of someone?
static bool trusts(const Game *g, int player, int other, int least)
{
    return ties_feeling(g, player, other) >= least;
}

bool ai_accepts_ally(const Game *g, int player, int from) { return ties_ally_allowed(g, player, from) && trusts(g, player, from, FRIENDLY_FROM); }

static void keep_friends(Game *g)
{
    int me = ai.player, ally = ties_ally(g, me);
    if (ally >= 0) {
        if (!trusts(g, me, ally, COOL_BELOW)) ties_ally_end(g, me, ally);
        return;
    }
    for (int o = 0; o < g->player_count; o++) {
        if (!g->players[o].alive || !ai_accepts_ally(g, me, o)) continue;
        if (!g->players[o].human) { if (ai_accepts_ally(g, o, me)) { ties_ally_make(g, me, o); return; } }
        else if (!g->players[me].patience && g->players[me].since[o] >= TRUCE_TURNS) g->players[me].offers |= 1 << o;
    }
}

// Raiders do not ask. Others would rather have gold than a war with a person, unless the world is at stake.
#define STRONG_ENOUGH 25            // percent stronger than usual, to attack someone who said no
#define ASK_WISH 45                 // it takes less than a war does
#define ASK_READY 100               // percent of their strength
static bool ask_for_gold(Game *g, int target)
{
    const Player_State *p = &g->players[ai.player];
    if (!g->players[target].human || habit(g, ai.player, RAIDS) || p->patience || race_to_stop(g, target)) return false;
    if (!ties_demand_price(g, target)) return false;
    ties_demand(g, ai.player, target);
    return true;
}

static void talk(Game *g)
{
    int me = ai.player;
    compare_armies(g);
    Player_State *p = &g->players[me];
    int wars = 0;
    ai.eyed = -1;
    keep_friends(g);
    for (int o = 0; o < g->player_count; o++) if (ties_demands(g, me, o)) ties_demand_answer(g, me, o, false);      // no answer is an answer
    for (int o = 0; o < g->player_count; o++) wars += g->players[o].alive && at_war(g, me, o);
    for (int o = 0; o < g->player_count; o++) {
        if (o == me || !g->players[o].alive) continue;
        if (at_war(g, me, o)) {
            if (!ai_accepts_peace(g, me, o)) continue;
            if (g->players[o].human) { if (!p->patience) p->offers |= 1 << o; }
            else if (ai_accepts_peace(g, o, me)) { peace_make(g, me, o); wars--; }
        }
    }
    if (wars) { join_the_race(g); return; }
    int target = -1, most = 0, army = 0;
    for (int i = 0; i < g->unit_count; i++) if (is_army(g, i)) army += UNITS[g->units[i].type].attack * unit_men(&g->units[i]);
    for (int o = 0; o < g->player_count; o++) {
        if (!g->players[o].alive || !war_allowed(g, me, o)) continue;
        int wish = wish_for_war(g, o);
        wish += easy_prey(g, o, army);
        if (wish > most) { most = wish; target = o; }
    }
    if (target < 0 || most < 40) return;
    p->stance = STANCE_PREPARE;
    ai.eyed = target;
    int ready = player_strength(g, me) * 100 / (player_strength(g, target) + 10);
    int enough = g->world == WORLD_ISLANDS || (g->world == WORLD_CONTINENTS && !within_walking(g, target)) ? SEA_READY : 110;
    if (habit(g, me, RAIDS)) enough -= 25;
    if (habit(g, me, WAITS)) enough = PREY_AT;
    if (g->players[target].human && p->patience) enough += STRONG_ENOUGH;
    if (race_to_stop(g, target)) enough = STOP_READY;
    if (most >= ASK_WISH && ready >= ASK_READY && ask_for_gold(g, target)) return;
    if (most < 60 || ready < enough || player_strength(g, me) < (habit(g, me, RAIDS) ? 25 : 40)) return;
    war_declare(g, me, target);
}

// The enemy city that is worth the most for the least trouble.
static int choose_target(const Game *g)
{
    int best = NO_CITY, best_score = -1000;
    bool sail = can_sail(g);
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (!at_war(g, ai.player, c->owner) || !knows(g, ai.player, c->center)) continue;
        bool by_sea = !ai.home[region_at(c->center)];
        if (by_sea && !sail) continue;
        int gap = map_size;
        for (int j = 0; j < g->city_count; j++)
            if (mine(g, j) && far(g->cities[j].center, c->center) < gap) gap = far(g->cities[j].center, c->center);
        if (by_sea) gap = gap / 2 + 6;
        int score = c->population + 10 - gap * 3 - center_defense(g, i) * 2 + (i == g->players[ai.player].target_city ? 12 : 0)
                    + (is_capital(g, i) ? CAPITAL_PRIZE : 0) + (city_has(c, B_LAUNCH) ? SHIP_ALARM : 0);
        if (i == g->players[ai.player].target_city && g->players[ai.player].marching > MARCH_LONG) score -= 40;       // try another
        if (score > best_score) { best_score = score; best = i; }
    }
    return best;
}

static bool is_army(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    return u->active && u->owner == ai.player && unit_is_soldier(u->type) && !unit_aboard(g, unit) && ai.post[unit] == NO_CITY;
}

// What a government is worth each turn, in hundredths of a gold.
#define FIGHT_WORTH 1               // for each soldier and percent
#define WAR_WORTH 2                 // and more in a war
#define MAKE_WORTH 14               // tenths of a gold for each production
#define LEARN_WORTH 40              // tenths of a gold for each science, as it lasts
#define LEARN_LEFT 8                // technologies still to learn: with fewer, science is worth less
static int government_worth(const Game *g, int player, int government)
{
    const GovernmentInfo *t = &GOVERNMENT[government];
    const Player_State *p = &g->players[player];
    int trade = 0, made = 0, soldiers = 0, cities = 0, left = 0;
    for (int t = 0; t < TECHS && left < LEARN_LEFT; t++) left += !tech_known(g, player, t);
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == player) { cities++; trade += g->cities[i].trade; made += g->cities[i].production; }
    for (int i = 0; i < g->unit_count; i++) if (g->units[i].active && g->units[i].owner == player && !unit_is_civilian(g->units[i].type)) soldiers += unit_men(&g->units[i]);
    int unpaid = soldiers - t->free_units * cities, fight = FIGHT_WORTH + (p->stance >= STANCE_PREPARE ? WAR_WORTH : 0) + nature_of(g, player)->war / 4;
    return t->percent[EFFECT_PRODUCTION] * made * MAKE_WORTH / 10 + (t->percent[EFFECT_GOLD] + t->percent[EFFECT_SCIENCE] * LEARN_WORTH / 10 * left / LEARN_LEFT * (nature_of(g, player)->science + 4) / 10) * trade / 2 +
           t->percent[EFFECT_FIGHT] * soldiers * fight - (unpaid > 0 ? unpaid * 100 : 0);
}

#define FAVOR 10                    // percent of all it makes and earns
#define FAVOR_LATE 20
// The ways each people likes to live, when little speaks against it: at first, and in the modern age.
static const uint8_t FAVORITE[PEOPLES][2] = {
    [ASHFOLK] = {GOV_MONARCHY, GOV_FASCISM}, [TIDEWARDENS] = {GOV_REPUBLIC, GOV_DEMOCRACY}, [OAKHOLDERS] = {GOV_REPUBLIC, GOV_DEMOCRACY},
    [STONEKIN] = {GOV_COUNCIL, GOV_COMMUNISM}, [SUNFIELDERS] = {GOV_COUNCIL, GOV_COMMUNISM}, [FROSTMERE] = {GOV_MONARCHY, GOV_FASCISM},
    [REEDFOLK] = {GOV_REPUBLIC, GOV_DEMOCRACY}, [DUSKMARCH] = {GOV_MONARCHY, GOV_COMMUNISM}};
static int favor(const Game *g, int player, int government)
{
    const uint8_t *liked = FAVORITE[g->players[player].nature];
    return government == liked[1] ? FAVOR_LATE : government == liked[0] ? FAVOR : 0;
}

// Changes only for something clearly better, as it costs some turns of work.
#define CHANGE_TURNS 25             // to earn back what the unrest costs
static void choose_government(Game *g)
{
    int me = ai.player, best = GOV_CHIEFDOM, most = 0, trade = 0, made = 0;
#ifdef FORCE_GOVERNMENT              // for measuring them against each other
    government_change(g, me, (g->seed + me) % GOVERNMENTS);
    return;
#endif
#ifdef FORCE_LATE                    // the same for the last three
    if (tech_known(g, me, K_RADIO) && tech_known(g, me, K_ECONOMICS)) { government_change(g, me, GOV_DEMOCRACY + (g->seed + me) % 3); return; }
#endif
    if (ai.threatened >= 0) return;
    for (int i = 0; i < g->city_count; i++) if (mine(g, i)) { trade += g->cities[i].trade; made += g->cities[i].production; }
    int all = made * MAKE_WORTH / 10 + trade * LEARN_WORTH / 20, lost = all * 100 * (wonder_holder(g, W_HALL) == me ? 0 : UNREST_TURNS) / CHANGE_TURNS;
    int now = government_worth(g, me, g->players[me].government) + all * favor(g, me, g->players[me].government);
    for (int i = 0; i < GOVERNMENTS; i++) {
        if (!government_can_change(g, me, i)) continue;
        int gain = government_worth(g, me, i) + all * favor(g, me, i) - now - lost;
        if (gain > most) most = gain, best = i;
    }
    government_change(g, me, best);
}

static void plan(Game *g)
{
    Player_State *p = &g->players[ai.player];
    int cities = player_cities(g, ai.player);
    p->stance = ai.sites && cities < 4 + nature_of(g, ai.player)->expand ? STANCE_EXPAND : STANCE_BUILD;
    talk(g);
    int target = choose_target(g);
    if (target != p->target_city) p->marching = 0;
    p->target_city = target;
    bool war = false;
    for (int o = 0; o < g->player_count; o++) war |= g->players[o].alive && at_war(g, ai.player, o);
    if (war) p->stance = target != NO_CITY ? STANCE_ATTACK : STANCE_DEFEND;
    if (ai.threatened >= 0) {
        Point c = g->cities[ai.threatened].center;
        if (ai.danger[c.y][c.x] > center_defense(g, ai.threatened) * OVERRUN && !p->marching) p->stance = STANCE_DEFEND;
    }
    // By sea, the army leaves from wherever most of it is.
    int most = 0, base = 0;
    static int force[256];
    memset(force, 0, sizeof force);
    for (int i = 0; i < g->unit_count; i++) if (is_army(g, i)) force[region_at(g->units[i].at)] += UNITS[g->units[i].type].attack * unit_men(&g->units[i]);
    for (int j = 0; j < g->city_count; j++) {
        int r = region_at(g->cities[j].center);
        Point dock;
        if (mine(g, j) && force[r] >= most && city_dock(g, j, false, &dock)) { most = force[r] + 1; base = r; }
    }
    ai.overseas = target != NO_CITY && !ai.home[region_at(g->cities[target].center)];
    if (target != NO_CITY) {
        int nearest = map_size;
        for (int j = 0; j < g->city_count; j++) {
            Point c = g->cities[j].center, dock;
            int d = far(c, g->cities[target].center);
            bool fit = ai.overseas ? region_at(c) == base && city_dock(g, j, false, &dock) : region_at(c) == region_at(g->cities[target].center);
            if (mine(g, j) && fit && d < nearest) { nearest = d; p->rally = g->cities[j].center; }
        }
    }
    if (!war && ai.wary >= 0) p->rally = g->cities[ai.wary].center;
    p->focus = p->gold > 200 ? FOCUS_SCIENCE :             // plenty saved: learn with it
               p->gold < 25 || p->gold_rate < 0 ? FOCUS_GOLD :
               nature_of(g, ai.player)->science >= 6 && p->gold > 60 ? FOCUS_SCIENCE : FOCUS_BALANCED;
    if (p->researching == NO_TECH) p->researching = ai_pick_tech(g, ai.player);
    choose_government(g);
}

// An army that goes by sea sets out once it is aboard, or the boats are full.
#define FIRST_WAVE 2                // times the target's defense
static void set_sail(Game *g)
{
    Player_State *p = &g->players[ai.player];
    int aboard = 0, landed = 0, room = 0, boats = 0, there = region_at(g->cities[p->target_city].center);
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner != ai.player) continue;
        if (unit_capacity(u->type)) { boats++; room += unit_capacity(u->type) - unit_cargo_count(g, i); }
        if (!unit_is_soldier(u->type)) continue;
        int strength = UNITS[u->type].attack * unit_men(u) * (HEALTH - u->damage / 2) / HEALTH;
        if (unit_aboard(g, i)) aboard += strength;
        else if (region_at(u->at) == there) landed += strength;
    }
    int need = center_defense(g, p->target_city) * FIRST_WAVE;
    if (need < 24) need = 24;
    if (!p->marching && aboard && (aboard >= need || (boats && !room))) p->marching = 1;
    if (p->marching && !aboard && !landed) p->marching = 0;
}

#define MARCH_WITH 150              // percent of a city's defense that it gathers before it goes
#define FRONT_REACH 6
#define FRONT_WAIT 5
#define FRONT_ENOUGH 80
// Hold until enough of the army has gathered, then go together.
static bool raiding(const Game *g) { return habit(g, ai.player, RAIDS); }

static void set_out(Game *g)
{
    ai.charge = false;
    Player_State *p = &g->players[ai.player];
    if (ai.overseas) { set_sail(g); return; }
    int gathered = 0, total = 0;
    for (int i = 0; i < g->unit_count; i++) {
        if (!is_army(g, i)) continue;
        int strength = UNITS[g->units[i].type].attack * unit_men(&g->units[i]) * (HEALTH - g->units[i].damage / 2) / HEALTH;
        total += strength;
        if (far(g->units[i].at, p->rally) <= NEAR) gathered += strength;
    }
    int need = p->target_city == NO_CITY ? 0 : center_defense(g, p->target_city) * MARCH_WITH / 100;
    if (raiding(g)) need = need * RAID_NEED / 100;
    if (need < 12) need = 12;
    if (p->target_city == NO_CITY) { p->marching = 0; return; }
    // It counts the turns it has been on the way, to know when to give up.
    if (p->marching) p->marching = total * 3 < need || p->marching > MARCH_LONG + 10 ? 0 : p->marching + 1;
    else if (gathered >= need) p->marching = 1;
    // Those in front wait for the others, just out of reach.
    Point t = g->cities[p->target_city].center;
    int front = 0;
    for (int i = 0; i < g->unit_count; i++)
        if (is_army(g, i) && far(g->units[i].at, t) <= FRONT_REACH) front += UNITS[g->units[i].type].attack * unit_men(&g->units[i]) * (HEALTH - g->units[i].damage / 2) / HEALTH;
    ai.charge = p->marching && front * 100 >= need * FRONT_ENOUGH;
}

static void find_route(Game *g)
{
    Player_State *p = &g->players[ai.player];
    Point goal = p->rally;
    if (p->stance == STANCE_DEFEND && ai.threatened >= 0) goal = g->cities[ai.threatened].center;
    else if (p->stance == STANCE_ATTACK && (p->marching || ai.overseas)) goal = g->cities[p->target_city].center;
    static Point houses[MAP_MAX * MAP_MAX];
    int count = 0;
    if (p->stance == STANCE_ATTACK && p->marching && !ai.overseas && raiding(g) && !ai.charge) {
        // The edge of the town burns while its soldiers sit in the middle.
        const City *c = &g->cities[p->target_city];
        for (int y = c->low.y; y <= c->high.y; y++) for (int x = c->low.x; x <= c->high.x; x++) {
            Point at = {x, y};
            if (g->tiles[y][x].density && g->tiles[y][x].city == p->target_city && far(at, c->center) > 1 && unit_soldier_at(g, at) < 0) houses[count++] = at;
        }
    }
    if (!count) houses[count++] = goal;
    seek(g, false, houses, count, 120, &ai.route);
}

// One guard for each city near strangers, more where there is danger.
static void assign_guards(const Game *g)
{
    memset(ai.post, NO_CITY, sizeof ai.post);
    memset(ai.guards, 0, sizeof ai.guards);
    for (int round = 0; round < 3; round++)
        for (int i = 0; i < g->city_count; i++) {
            Point c = g->cities[i].center;
            if (!mine(g, i) || (round == 2 && !city_has(&g->cities[i], B_LAUNCH) && ai.worry[i] <= center_defense(g, i) * 2)) continue;
            if (round && !ai.worry[i] && !city_has(&g->cities[i], B_LAUNCH) && ai.danger[c.y][c.x] <= (is_capital(g, i) ? 0 : center_defense(g, i))) continue;      // two for a capital in danger
            int best = NO_UNIT, best_score = -1000;
            for (int n = 0; n < g->unit_count; n++) {
                const Unit *u = &g->units[n];
                if (!is_army(g, n) || UNITS[u->type].range > 1) continue;
                int distance = far(u->at, c);
                int score = (UNITS[u->type].defense * 2 + (u->squad ? 6 : 0)) - UNITS[u->type].attack - distance * 4 + (distance == 0 ? 8 : 0);
                if (distance > 14 || score <= best_score || region_at(u->at) != region_at(c)) continue;
                best = n;
                best_score = score;
            }
            if (best == NO_UNIT) continue;
            ai.post[best] = i;
            ai.guards[i]++;
        }
}

// --- Cities ---

// The best soldier this player can make: for holding, or for taking.
static int best_soldier(const Game *g, int city, bool attack, bool siege)
{
    int best = ITEM_NONE, best_score = 0;
    for (int u = U_WARRIOR; u < UNIT_TYPES; u++) {
        if (!unit_is_soldier(u) || !city_can_make(g, city, ITEM_UNIT(u))) continue;
        const UnitInfo *t = &UNITS[u];
        bool shoots = t->range > 1;
        if (siege != shoots) continue;
        int power = attack ? t->attack * 3 + t->defense + (t->moves > 2 ? 3 : 0) : t->defense * 3 + t->attack;
        if (habit(g, g->cities[city].owner, RAIDS) && attack && t->moves > 2) power += RIDERS;
        int score = power * 100 / (city_item_cost(g, city, ITEM_UNIT(u)) + 20);
        score = score * (40 + power) / 40;          // strong beats many
        if (score > best_score) { best_score = score; best = ITEM_UNIT(u); }
    }
    return best;
}

static int count_making(const Game *g, int player, int item)
{
    int n = 0;
    for (int i = 0; i < g->city_count; i++) n += g->cities[i].owner == player && g->cities[i].item == item;
    if (ITEM_IS_UNIT(item))
        for (int i = 0; i < g->unit_count; i++) n += g->units[i].active && g->units[i].owner == player && g->units[i].type == item - 1;
    return n;
}

static int soldier_count(const Game *g, int player)
{
    int n = 0;
    for (int i = 0; i < g->unit_count; i++) if (g->units[i].active && g->units[i].owner == player && unit_is_soldier(g->units[i].type)) n += unit_men(&g->units[i]);
    return n;
}

static int galleys_making(const Game *g, int player)
{
    return count_making(g, player, ITEM_UNIT(U_GALLEY)) + count_making(g, player, ITEM_UNIT(U_GALLEON)) + count_making(g, player, ITEM_UNIT(U_TRANSPORT));
}

// Does anyone this player is at war with know how to fly?
static bool planes_feared(const Game *g, int player)
{
    for (int o = 0; o < g->player_count; o++) if (g->players[o].alive && at_war(g, player, o) && tech_known(g, o, K_FLIGHT)) return true;
    return false;
}

// Soldiers cost gold every turn, so there must be some to spare.
static bool can_afford(const Game *g, int player)
{
    const Player_State *p = &g->players[player];
    int making = 0;
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        making += c->owner == player && ITEM_IS_UNIT(c->item) && c->item > ITEM_UNIT(U_SCOUT) && !unit_is_civilian(c->item - 1);
    }
    return p->gold_rate - making > 0 || p->gold > 60 + (making - p->gold_rate) * 10;
}

// Take land first, then build up on it. The hungry stay wide, for their farms.
static bool wants_tall(const Game *g, int city)
{
    const City *c = &g->cities[city];
    return c->tiles >= (habit(g, c->owner, BUILDS) ? TALL_ENOUGH : WIDE_ENOUGH) && (c->tall ? c->food > 0 : c->food > 2);
}

#define SHIP_WORTH 150              // more than anything but a guard for a city in danger
// How many of its owner's cities make more than this one, and are not at work on the ship already.
static int stronger_makers(const Game *g, int city)
{
    int n = 0, made = city_production(g, &g->cities[city]);
    for (int i = 0; i < g->city_count; i++)
        if (i != city && g->cities[i].owner == g->cities[city].owner && !ITEM_IS_PART(g->cities[i].item) && city_production(g, &g->cities[i]) > made) n++;
    return n;
}

// The parts go to the cities that make the most, one to each.
static int part_worth(const Game *g, int city)
{
    int player = g->cities[city].owner, left = SHIP_PARTS - space_count(g, player);
    for (int i = 0; i < g->city_count; i++) left -= g->cities[i].owner == player && ITEM_IS_PART(g->cities[i].item);
    return stronger_makers(g, city) < left ? SHIP_WORTH : 0;
}

static int plain_worth(const Game *g, int city, int b)
{
    const City *c = &g->cities[city];
    const Nature *n = nature_of(g, c->owner);
    int room = city_content_limit(g, c) - c->population;
    switch ((BuildingType)b) {
    case B_GRANARY: return c->food > 0 ? 58 - c->population : 10;
    case B_TEMPLE: return room <= 3 ? 86 : 40;
    case B_MONUMENT: return room <= 4 ? 90 : 18;
    case B_WALLS: return (room <= 4 ? 84 : 16) + (ai.player == c->owner && ai.threatened == city ? 20 : 0) + (ai.player == c->owner && ai.worry[city] ? 30 : 0);
    case B_BARRACKS: return c->production >= 6 ? 14 + n->war * 3 : 5;
    case B_LIBRARY: return 22 + c->trade * 3 + n->science * 2;
    case B_UNIVERSITY: return 20 + c->trade * 2 + n->science * 2;
    case B_MARKET: return 20 + c->trade * 3;
    case B_BANK: return 14 + c->trade * 2;
    case B_WORKSHOP: case B_FACTORY: return 20 + c->production * 3;
    case B_AQUEDUCT: return c->population >= DRY_POPULATION - 4 ? 88 : 5;
    case B_FLAK: return planes_feared(g, c->owner) ? 50 + c->population : 8;
    case B_POWER: return 24 + c->production * 3;
    case B_HOSPITAL: return c->food > 0 && room > 0 ? 34 + c->population : 12;
    case B_EXCHANGE: return 14 + c->trade * 2;
    case B_LAB: return 20 + c->trade * 2 + n->science * 2;
    case B_LAUNCH: return stronger_makers(g, city) ? 0 : SHIP_WORTH;
    case BUILDING_TYPES: break;
    }
    return 0;
}

static int building_worth(const Game *g, int city, int b)
{
    int owner = g->cities[city].owner, worth = plain_worth(g, city, b);
    if (habit(g, owner, TRADES) && (b == B_MARKET || b == B_BANK || b == B_EXCHANGE)) worth += 25;
    if (habit(g, owner, LEARNS) && (b == B_LIBRARY || b == B_UNIVERSITY || b == B_LAB)) worth += 8;
    if (habit(g, owner, GROWS) && (b == B_GRANARY || b == B_TEMPLE || b == B_MONUMENT || b == B_AQUEDUCT || b == B_HOSPITAL)) worth += GROW_WORTH;
    if (habit(g, owner, BUILDS) && (b == B_WORKSHOP || b == B_FACTORY || b == B_POWER || b == B_WALLS || b == B_MONUMENT || b == B_TEMPLE)) worth += 15;
    if (habit(g, owner, HOLDS) && b == B_WALLS) worth += HOLD_WALLS;
    return worth;
}

#define WONDER_WORTH 76             // against the scores in ai_pick_item
// One at a time, in the city that makes the most of those without one.
static int wonder_worth(const Game *g, int city, int wonder)
{
    const City *c = &g->cities[city];
    const Nature *n = nature_of(g, c->owner);
    if (c->production < 6) return 0;
    int at_once = habit(g, c->owner, BUILDS) ? 2 : 1;
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == c->owner && i != city && ((ITEM_IS_WONDER(g->cities[i].item) && --at_once <= 0) || (g->cities[i].production > c->production && !wonder_in(g, i)))) return 0;
    int worth = WONDER_WORTH + (habit(g, c->owner, BUILDS) ? 14 : 0);
    switch ((Wonder)wonder) {
    case W_WALL: return worth - n->war;
    case W_LIGHTHOUSE: return g->world != WORLD_LAND ? worth : worth - 25;
    case W_LIBRARY: return worth + n->science * 2;
    case W_GARDENS: return worth + n->expand;
    case W_ACADEMY: return worth - 8 + n->war * 2;
    case W_BAZAAR: return worth;
    case W_COLOSSUS: return worth - 10 + c->trade / 2;      // those two are for the place itself
    case W_CATHEDRAL: return city_content_limit(g, c) - c->population <= 6 ? worth + 10 : worth - 20;
    case W_THEATER: return worth + n->science;
    case W_HOSPITAL: return worth - 6 + n->war * 2;
    case W_FOUNDRY: return worth + n->expand;
    case W_ARCH: return worth - 8 + n->war * 3;
    case W_HALL: return worth - 16;                         // they rarely change
    case W_CHARTER: return g->players[c->owner].government == GOV_CHIEFDOM ? 0 : worth;
    case W_ARMORY: return worth - 10 + n->war * 2 + (!GOVERNMENT[g->players[c->owner].government % GOVERNMENTS].free_units ? 8 : 0);
    case W_CANAL: return g->world != WORLD_LAND ? worth : worth - 35;
    case W_DAM: return worth + n->expand;
    case W_BROADCAST: return worth - 20;
    case W_EXHIBITION: return worth - 10 + (habit(g, c->owner, TRADES) ? 20 : 0);
    case W_TELESCOPE: return worth + 10;
    case WONDERS: break;
    }
    return 0;
}

#define FLEET 8                     // most galleys at once
#define FLEET_LEAST 4               // for a war, and one more for each two cities
#define ESCORTS 50                  // warships for each hundred galleys, and one more
// How many galleys it could use now.
static int galleys_wanted(const Game *g, const Player_State *p, int cities)
{
    bool sea_war = ai.overseas || (p->stance == STANCE_PREPARE && ai.eyed >= 0 && !within_walking(g, ai.eyed));
    if (sea_war) return cities / 2 + FLEET_LEAST > FLEET ? FLEET : cities / 2 + FLEET_LEAST;
    return ai.far_sites || (g->world != WORLD_LAND && g->turn < 120);          // to settle, or to find someone
}

#define CARAVAN_HELP 74             // against the scores in ai_pick_item, when there is a wonder to help with
#define CARAVAN_TRADE 4             // for each ten gold it would bring
#ifndef OFFICE_SCORE
#define OFFICE_SCORE 60             // while it still needs offices for the Trade League
#endif
#define CARAVAN_LEAST 45            // gold; for less, a city has better things to do
// Only one city makes a wonder at a time, and the others can send it what they make.
static int caravan_worth(const Game *g, int city)
{
    const City *c = &g->cities[city];
    int going = 0, others = 0, gold = 0;
    for (int i = 0; i < g->city_count; i++) others += mine(g, i) && g->cities[i].item == ITEM_UNIT(U_CARAVAN);
    for (int i = 0; i < g->unit_count; i++) {
        if (!g->units[i].active || g->units[i].owner != ai.player || g->units[i].type != U_CARAVAN) continue;
        if (g->units[i].order == ORDER_SUPPLY) going++;
        else others++;
    }
    bool league = tech_known(g, ai.player, LEAGUE_TECH) || g->turn > LATE_TURN;
    int new_offices = 0;
    for (int i = 0; i < g->city_count; i++) {
        const City *o = &g->cities[i];
        if (i == city || !caravan_knows(g, ai.player, i)) continue;
        bool walks = region_at(o->center) == region_at(c->center);
        if (walks && mine(g, i) && ITEM_IS_WONDER(o->item) && city_item_cost(g, i, o->item) - o->build_store > (going + others + 1) * CARAVAN_COST) return CARAVAN_HELP;
        int pays = caravan_pays(g, ai.player, city, i);
        if (!pays || (!walks && !caravan_sails(g, ai.player, c->center, i))) continue;
        new_offices += !mine(g, i) && !league_office(g, ai.player, i);
        if (pays > gold) gold = pays;
    }
    if (league && new_offices > others && league_offices(g, ai.player) + others < league_needed(g, ai.player) + 1 + league_needed(g, ai.player) / 4) return OFFICE_SCORE + (habit(g, ai.player, TRADES) ? 15 : 0);
    return others > player_cities(g, ai.player) / (habit(g, ai.player, TRADES) ? 2 : 4) || gold < CARAVAN_LEAST ? 0 : gold * CARAVAN_TRADE / 10 + (habit(g, ai.player, TRADES) ? 15 : 0);
}

#define LEAST_WORTH 12              // below this, a city saves up instead
#define TEAMS 7                     // of workers, for each six cities
#define TEAMS_MOST 12
#define SPARE_GOLD 15               // kept when it buys something
#define IDLE_GOLD 100               // with this much and nothing left to build, a city makes soldiers
#define PLANE_CITIES 2              // cities for each plane, and one more
#define PLANE_WORTH 90
#define IDLE_ARMY 70                // until there are so many
int ai_pick_item(const Game *g, int city, bool soldiers)
{
    const City *c = &g->cities[city];
    const Player_State *p = &g->players[c->owner];
    const Nature *n = nature_of(g, c->owner);
    int best = ITEM_NONE, best_score = 0, cities = player_cities(g, c->owner);
#define OFFER(item, score) do { int i_ = (item), s_ = (score); \
    if (i_ != ITEM_NONE && city_can_make(g, city, i_)) { int t_ = city_turns_to_make(g, city, i_); s_ -= t_ > 30 ? 30 : t_; \
        if (s_ > best_score) { best_score = s_; best = i_; } } } while (0)

    for (int b = 0; b < BUILDING_TYPES; b++) OFFER(ITEM_BUILDING(b), building_worth(g, city, b));
    for (int w = 0; w < WONDERS; w++) OFFER(ITEM_WONDER(w), wonder_worth(g, city, w));
    for (int i = 0; i < SHIP_PARTS && space_city(g, c->owner) >= 0; i++) OFFER(ITEM_PART(i), part_worth(g, city));
    int workers = count_making(g, c->owner, ITEM_UNIT(U_WORKER)), wanted = cities * TEAMS / 6 + 1;
    if (workers < wanted && workers < TEAMS_MOST) OFFER(ITEM_UNIT(U_WORKER), workers ? 58 : 82);

    if (soldiers) {
        bool danger = ai.danger[c->center.y][c->center.x] > 0;
        int settlers = count_making(g, c->owner, ITEM_UNIT(U_SETTLER));
        int galleys = galleys_making(g, c->owner), fleet = galleys_wanted(g, p, cities);
        for (int boat = U_GALLEY; boat < UNIT_TYPES && galleys < fleet && !danger; boat++) if (unit_capacity(boat)) OFFER(ITEM_UNIT(boat), galleys ? 88 : 84);
        int warships = count_making(g, c->owner, ITEM_UNIT(U_WAR_GALLEY)) + count_making(g, c->owner, ITEM_UNIT(U_FRIGATE)) + count_making(g, c->owner, ITEM_UNIT(U_IRONCLAD)) +
                       count_making(g, c->owner, ITEM_UNIT(U_DESTROYER)) + count_making(g, c->owner, ITEM_UNIT(U_BATTLESHIP));
        if ((ai.overseas || ai.sea_foes) && warships < 1 + galleys * ESCORTS / 100 && can_afford(g, c->owner)) {
            OFFER(ITEM_UNIT(U_WAR_GALLEY), 80);
            OFFER(ITEM_UNIT(U_FRIGATE), 82);
            OFFER(ITEM_UNIT(U_IRONCLAD), 84);
            OFFER(ITEM_UNIT(U_DESTROYER), 86);
            OFFER(ITEM_UNIT(U_BATTLESHIP), 88);
        }
        bool room = ai.sites || (ai.far_sites && galleys);
        if ((habit(g, c->owner, BUILDS) || habit(g, c->owner, GROWS)) && cities >= (map_size > MAP_SIZE ? FEW_CITIES_LARGE : FEW_CITIES)) room = false;
        if (room && settlers < SETTLERS + (ai.sites && g->world != WORLD_ISLANDS ? cities / 3 : 0) && c->population >= SETTLER_CITY_MIN - 1 && !danger)
            OFFER(ITEM_UNIT(U_SETTLER), 78 + n->expand * 2 + (cities < 3 ? 15 : 0));
        if (g->turn < 40 && !count_making(g, c->owner, ITEM_UNIT(U_SCOUT))) OFFER(ITEM_UNIT(U_SCOUT), 45);
        if (!ai.guards[city]) OFFER(best_soldier(g, city, false, false), danger ? 140 : can_afford(g, c->owner) ? 70 : 20);
        else if (danger && ai.guards[city] < 3) OFFER(best_soldier(g, city, false, false), 105);
        else if ((ai.worry[city] || city_has(c, B_LAUNCH)) && ai.guards[city] < 3) OFFER(best_soldier(g, city, false, false), 92);
        if (!danger) OFFER(ITEM_UNIT(U_CARAVAN), caravan_worth(g, city));
        int count = soldier_count(g, c->owner), army = count - cities;
        int shooters = 0, one_in = habit(g, c->owner, BUILDS) ? SIEGE_BUILDS : habit(g, c->owner, RAIDS) ? SIEGE_RAIDS : SIEGE_ONE_IN;
        for (int i = 0; i < g->unit_count; i++) {
            const Unit *u = &g->units[i];
            if (u->active && u->owner == c->owner && unit_is_soldier(u->type) && UNITS[u->type].range > 1) shooters += unit_men(u);
        }
        bool siege = shooters * one_in < count;
        int push = p->stance == STANCE_ATTACK ? 74 + n->war : p->stance == STANCE_PREPARE ? 66 + n->war * 2 :
                   p->stance == STANCE_DEFEND ? 84 : 34 + n->war * 3;
        push -= army * (p->stance == STANCE_ATTACK || p->stance == STANCE_PREPARE ? 3 : 10);
        push += riches(g, c->owner);
        if (habit(g, c->owner, WAITS) && p->stance <= STANCE_PREPARE) push += WAIT_ARMY;
        if (ai.outarmed) push += KEEP_UP;
        if (!can_afford(g, c->owner)) push -= 60;
        int soldier = best_soldier(g, city, p->stance != STANCE_DEFEND, siege);
        if (soldier == ITEM_NONE) soldier = best_soldier(g, city, true, false);
        OFFER(soldier, push);
        // Planes go with an army; alone they win nothing.
        int fighters = count_making(g, c->owner, ITEM_UNIT(U_FIGHTER)), planes = fighters + count_making(g, c->owner, ITEM_UNIT(U_BOMBER));
        if (p->stance >= STANCE_PREPARE && ai.guards[city] && planes < 1 + cities / PLANE_CITIES && can_afford(g, c->owner) && air_count(g, c->center) < CITY_PLANES)
            OFFER(ITEM_UNIT(planes_feared(g, c->owner) && fighters * 2 <= planes ? U_FIGHTER : U_BOMBER), PLANE_WORTH);
        if (best_score < LEAST_WORTH && soldier != ITEM_NONE && p->gold > IDLE_GOLD && count < IDLE_ARMY) return soldier;
    }
#undef OFFER
    return best_score >= LEAST_WORTH ? best : ITEM_WEALTH;
}

static void run_city(Game *g, int city)
{
    City *c = &g->cities[city];
    Player_State *p = &g->players[c->owner];
    bool danger = ai.danger[c->center.y][c->center.x] > 0;
    // Plans change when the enemy is at the gate.
    if (danger && !ai.guards[city] && !ITEM_IS_UNIT(c->item)) c->item = ITEM_NONE;
    if (c->item == ITEM_WEALTH) c->item = ITEM_NONE;        // think again each turn
    if (c->item == ITEM_NONE || !city_can_make(g, city, c->item)) c->item = ai_pick_item(g, city, true);
    int cost = city_buy_cost(g, city), spare = danger || (ai.worry[city] && habit(g, c->owner, TRADES)) ? 0 : SPARE_GOLD;
    bool wanted = danger ? ITEM_IS_UNIT(c->item) : true;
    if (c->item == ITEM_UNIT(U_CARAVAN)) wanted = false;    // that would cost more than it brings
    if (cost && wanted && p->gold - cost >= spare && city_turns_to_make(g, city, c->item) > 1) city_buy(g, city);
}

#define TECH_PATIENCE 200
#define PRIZE_PULL 25               // more for being the first
#define FIGHT_LONGER 30             // but those who live by taking land do so this much later
int ai_pick_tech(const Game *g, int player)
{
    // How much each helps in war, for growth and for learning.
    static const uint8_t HELPS[TECHS][3] = {
        [K_POTTERY] = {0, 9, 4}, [K_BRONZE] = {6, 4, 2}, [K_ARCHERY] = {7, 1, 0}, [K_RIDING] = {9, 0, 0},
        [K_MASONRY] = {4, 6, 2}, [K_WRITING] = {0, 3, 9}, [K_CURRENCY] = {1, 7, 4}, [K_IRON] = {9, 2, 1},
        [K_PHILOSOPHY] = {0, 8, 7}, [K_MATHEMATICS] = {5, 9, 4}, [K_FEUDALISM] = {7, 1, 1}, [K_GUILDS] = {3, 9, 4},
        [K_CHIVALRY] = {8, 0, 0}, [K_LEARNING] = {1, 3, 9}, [K_BANKING] = {1, 6, 5}, [K_GUNPOWDER] = {9, 1, 3},
        [K_METALLURGY] = {8, 1, 3}, [K_TACTICS] = {8, 0, 0}, [K_INDUSTRY] = {0, 6, 12},
        [K_SAILING] = {1, 1, 0}, [K_NAVIGATION] = {1, 0, 0}, [K_ENGINEERING] = {1, 8, 2}, [K_AGRICULTURE] = {0, 8, 1},
        [K_PRINTING] = {0, 2, 7}, [K_STEAM] = {2, 5, 5}, [K_RIFLING] = {10, 0, 0}, [K_COMBUSTION] = {11, 1, 0}, [K_ELECTRICITY] = {1, 9, 3},
        [K_FLIGHT] = {11, 0, 0}, [K_RADIO] = {4, 3, 3}, [K_MEDICINE] = {2, 8, 2}, [K_ECONOMICS] = {0, 7, 4}, [K_COMPUTERS] = {0, 2, 12}, [K_ROCKETRY] = {0, 1, 2}};
    static const uint8_t FOR_THE_SHIP[] = {K_ROCKETRY, K_COMPUTERS, K_MEDICINE};
    static const uint8_t AT_SEA[TECHS][3] = {[K_SAILING] = {7, 12, 5}, [K_NAVIGATION] = {6, 0, 0}};      // more, where there is a sea to cross
    const Player_State *p = &g->players[player];
    const Nature *nature = nature_of(g, player);
    int best = NO_TECH, best_score = -1;
    int war = nature->war + (p->stance >= STANCE_PREPARE ? 4 : 0), goal = NO_TECH;
    if (g->turn >= LATE_TURN + (habit(g, player, RAIDS) || habit(g, player, SPREADS) ? FIGHT_LONGER : 0))
        for (unsigned i = 0; i < sizeof FOR_THE_SHIP && goal == NO_TECH; i++) if (!tech_known(g, player, FOR_THE_SHIP[i])) goal = FOR_THE_SHIP[i];
    // Each is worth what it brings together with all it needs first.
    for (int t = 0; t < TECHS; t++) {
        if (tech_known(g, player, t)) continue;
        uint64_t needs = 1ull << t;
        for (int again = 0; again < TECHS; again++)
            for (int n = 0; n < TECHS; n++)
                for (int k = 0; k < 2 && needs >> n & 1; k++) if (!tech_known(g, player, TECHNOLOGIES[n].needs[k])) needs |= 1ull << TECHNOLOGIES[n].needs[k];
        int total = 0, cost = 0, first = NO_TECH, first_score = -1;
        for (int n = 0; n < TECHS; n++) {
            if (!(needs >> n & 1)) continue;
            const uint8_t *helps = g->world != WORLD_LAND && AT_SEA[n][0] ? AT_SEA[n] : HELPS[n];
            int worth = helps[0] * war + helps[1] * (nature->expand + 3) + helps[2] * (nature->science + 4), score = worth * 1000 / (tech_cost(g, n) + TECH_PATIENCE);
            if (tech_prize(g, n).kind) worth += PRIZE_PULL;
            total += worth; cost += tech_cost(g, n);
            if (tech_available(g, player, n) && score > first_score) first_score = score, first = n;
        }
        int score = total * 1000 / (cost + TECH_PATIENCE);
        if (t == goal) return first;
        if (score > best_score) { best_score = score; best = first; }
    }
    return best;
}

// --- Units ---

#define FINDS 256                   // most villages, camps or forts to keep in mind

static bool walk(Game *g, int unit, PathField field) { return unit_walk(g, unit, field); }

// Where workers and settlers are going this turn, so that only their first step has to be planned.
static struct { int unit; PathField field; } trail = {.unit = -1};

static bool set_out_for(Game *g, int unit, const Point *goals, int count, int limit)
{
    trail.unit = unit;
    path_for(g, unit, goals, count, limit, trail.field);
    if (walk(g, unit, trail.field)) return true;
    trail.unit = -1;
    return false;
}

static bool go_on(Game *g, int unit)
{
    if (trail.unit == unit && walk(g, unit, trail.field)) return true;
    trail.unit = -1;
    return false;
}

// Someone stands in the way: a step to the side, if the way goes on from there.
static void walk_around(Game *g, int unit, PathField field)
{
    const Unit *u = &g->units[unit];
    int here = field[u->at.y][u->at.x], best = 0, bx = 0, by = 0;
    for (int v = -1; v <= 1; v++)
        for (int w = -1; w <= 1; w++) {
            Point to = {u->at.x + w, u->at.y + v};
            if ((!v && !w) || !map_inside(to.x, to.y) || field[to.y][to.x] > here + 1 || !unit_can_step(g, unit, to)) continue;
            int open = 0;
            for (int b = to.y - 1; b <= to.y + 1; b++)
                for (int a = to.x - 1; a <= to.x + 1; a++)
                    open += map_inside(a, b) && field[b][a] < here && unit_soldier_at(g, (Point){a, b}) < 0;
            if (open > best) best = open, bx = w, by = v;
        }
    if (best) unit_move(g, unit, bx, by);
}

// Soldiers of whoever this player is at war with, listed once a turn. They may fall or come into
// sight under way, but there will be no more of them.
static int16_t foes[MAX_UNITS];
static int foe_count;

static void list_foes(const Game *g, int player)
{
    foe_count = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->active && at_war(g, player, u->owner) && unit_is_soldier(u->type)) foes[foe_count++] = i;
    }
}

static bool enemy_near(const Game *g, int player, Point at, int range)
{
    for (int f = 0; f < foe_count; f++) {
        int i = foes[f];
        const Unit *u = &g->units[i];
        if (u->active && far(u->at, at) <= range && at_war(g, player, u->owner) && unit_is_soldier(u->type) &&
            (g->tiles[u->at.y][u->at.x].visible >> player & 1) && !unit_aboard(g, i) && !wild_guard(g, u)) return true;
    }
    return false;
}

static bool go_home(Game *g, int unit)
{
    static PathField field;
    static Point goals[MAX_CITIES];
    int count = 0;
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == g->units[unit].owner) goals[count++] = g->cities[i].center;
    if (!count) return false;
    path_for(g, unit, goals, count, 60, field);
    return walk(g, unit, field);
}

// Nothing to build: lend a hand in town, each team in a city of its own.
static bool help_out(Game *g, int unit)
{
    static PathField field;
    static bool helped[MAX_CITIES];
    Point goals[MAX_CITIES];
    Unit *u = &g->units[unit];
    const Tile *here = &g->tiles[u->at.y][u->at.x];
    int count = 0;
    bool active = u->active, home = here->density && g->cities[here->city].owner == u->owner;
    u->active = false;                              // everyone but this one
    city_helpers(g, helped);
    u->active = active;
    if (home && !helped[here->city]) return false;
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == u->owner && !helped[i]) goals[count++] = g->cities[i].center;
    if (!count) return home ? false : go_home(g, unit);
    path_for(g, unit, goals, count, 40, field);
    return walk(g, unit, field);
}

// --- Forts ---

#define FORT_REACH 12               // a city with strangers this near gets one
#define FORT_LAND 4                 // and it stands no further away than this

// A fort beside one of its own cities.
static bool own_fort(const Game *g, Point p)
{
    if (!g->tiles[p.y][p.x].fort) return false;
    for (int i = 0; i < g->city_count; i++) if (mine(g, i) && far(g->cities[i].center, p) <= FORT_LAND) return true;
    return false;
}

// One for each city that has a neighbor, on good ground on the way there.
static void plan_forts(const Game *g)
{
    ai.fort_count = 0;
    if (!tech_known(g, ai.player, FORT_TECH)) return;
    for (int i = 0; i < g->city_count; i++) {
        if (!mine(g, i)) continue;
        Point c = g->cities[i].center, foe = c, best = c;
        int nearest = FORT_REACH + 1, best_score = -1000;
        for (int j = 0; j < g->city_count; j++) {
            Point o = g->cities[j].center;
            if (!mine(g, j) && knows(g, ai.player, o) && region_at(o) == region_at(c) && far(o, c) < nearest) nearest = far(o, c), foe = o;
        }
        if (nearest > FORT_REACH) continue;
        for (int y = c.y - FORT_LAND; y <= c.y + FORT_LAND; y++)
            for (int x = c.x - FORT_LAND; x <= c.x + FORT_LAND; x++) {
                Point at = {x, y};
                if (!map_buildable(g, x, y) || far(at, foe) >= nearest || far(at, c) < 2) continue;
                const Tile *t = &g->tiles[y][x];
                if (t->density || city_middle(&g->cities[i], x, y)) continue;
                if (t->city != NO_CITY && !mine(g, t->city)) continue;
                int score = t->fort ? 100 : combat_cover(t) / 10 + (t->road ? 2 : 0) - (t->worked ? 2 : 0) - (t->improved ? 4 : 0) + (!t->worked && good_seen(g, ai.player, t) ? 4 : 0) - far(at, foe) - far(at, c);
                if (score > best_score) best_score = score, best = at;
            }
        const Tile *t = &g->tiles[best.y][best.x];
        if (best_score > -1000 && !t->castle && (!t->fort || tech_known(g, ai.player, CASTLE_TECH))) ai.forts[ai.fort_count++] = best;
    }
}

static bool fort_wanted(Point at)
{
    for (int i = 0; i < ai.fort_count; i++) if (ai.forts[i].x == at.x && ai.forts[i].y == at.y) return true;
    return false;
}

// Goes to the nearest fort that nobody holds.
static bool go_find(Game *g, int unit, bool camps, int range);

// Every fort, listed once a turn. Whose it is has to be asked again.
static Point stands[FINDS];
static int stand_count;

static bool man_fort(Game *g, int unit)
{
    static PathField field;
    Point goals[MAX_CITIES], from = g->units[unit].at;
    int count = 0;
    for (int i = 0; i < stand_count; i++) if (count < MAX_CITIES && far(from, stands[i]) <= 8 && own_fort(g, stands[i]) && unit_soldier_at(g, stands[i]) < 0) goals[count++] = stands[i];
    if (!count) return false;
    path_for(g, unit, goals, count, 24, field);
    return walk(g, unit, field);
}

#define FED 2                       // spare food that is enough to trade instead

// A trading post rather than a farm or a mine: on rivers, unless the city is short of food,
// and where more food could not make it grow.
static bool wants_post(const Game *g, const Tile *t)
{
    const City *c = &g->cities[t->city];
    bool farm = t->terrain == T_GRASS || t->terrain == T_PLAINS;
    return land_takes_post(t->terrain) && ((t->river && c->food >= FED) || (farm && city_limit(g, c) != LIMIT_NONE));
}

// Worked land with no farm, mine or fort yet.
static bool wants_work(const Game *g, int player, int x, int y)
{
    const Tile *t = &g->tiles[y][x];
    return t->worked && !(t->improved || t->fort) && g->cities[t->city].owner == player && !city_middle(&g->cities[t->city], x, y);
}

#define WORK_FARM 8
#define WORK_WOOD 10
#define WORK_MINE 14
#define WORK_FAR 3                  // what each tile of walking takes off
#define WORK_NEAR 8                 // tiles further than this score less than 0, whatever they gain

#define WORK_LOOK 3                 // moves further to look each time

// Land that somebody works and nobody has improved, listed once for all the workers of a turn.
// Whose it is can change under way, so wants_work has the last word.
static Point idle_land[MAP_MAX * MAP_MAX];
static int idle_count;
static unsigned idle_as_of;         // workers_times when it was

static void list_idle_land(const Game *g, int player)
{
    idle_count = 0;
    idle_as_of = workers_times();
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            const Tile *t = &g->tiles[y][x];
            if (t->worked && !(t->improved || t->fort) && g->cities[t->city].owner == player) idle_land[idle_count++] = (Point){x, y};
        }
}

static const uint8_t WORK_GAIN[] = {[T_GRASS] = WORK_FARM, [T_PLAINS] = WORK_FARM, [T_FOREST] = WORK_WOOD, [T_HILLS] = WORK_MINE, [T_MOUNTAIN] = 0};
#define WORK_HUNGRY 6               // more for a farm where food is short
#define WORK_EXTRA (9 + WORK_HUNGRY)        // the most that is added to the gain, with 9 for more to do around it

static int work_worth(const Game *g, int player, Point at, int away)
{
    const Tile *t = &g->tiles[at.y][at.x];
    int score = WORK_GAIN[t->terrain] - away * WORK_FAR / PATH_MOVE;
    for (int v = -1; v <= 1; v++) for (int w = -1; w <= 1; w++) score += map_inside(at.x + w, at.y + v) && wants_work(g, player, at.x + w, at.y + v);     // more to do beside it
    return score + (g->cities[t->city].food < 2 && (t->terrain == T_GRASS || t->terrain == T_PLAINS) ? WORK_HUNGRY : 0);
}

static int most_worth(const Game *g, Point at, int away) { return WORK_GAIN[g->tiles[at.y][at.x].terrain] + WORK_EXTRA - away * WORK_FAR / PATH_MOVE; }

static int8_t gains[MAP_MAX * MAP_MAX];     // what each is worth without the walk, once best_within has had to know
#define GAIN_UNKNOWN -128

static int worth_at(const Game *g, int player, const Point *open, int i, int away)
{
    if (gains[i] == GAIN_UNKNOWN) gains[i] = work_worth(g, player, open[i], 0);
    return gains[i] - away * WORK_FAR / PATH_MOVE;
}

// The tile that gains the most for the walk, among those no further than `reach`. It looks a
// little further at a time, and stops when nothing out there could be worth more.
static bool best_within(const Game *g, int unit, const Point *open, int count, int reach, int least, Point *out)
{
    const Unit *u = &g->units[unit];
    int best = least - 1, winner = count, seen = -1;
    memset(gains, GAIN_UNKNOWN, count);
    path_begin(g, u->owner, false, &u->at, 1, reach);
    for (int look = WORK_LOOK; ; look += WORK_LOOK) {
        int edge = look < reach ? look * PATH_MOVE : PATH_FAR - 1;
        bool more = false;                          // something further away could still be worth as much
        path_reach(look);
        for (int i = 0; i < count; i++) {
            int away = path_away(open[i]);
            if (away <= seen) continue;
            if (away > edge) {
                int least_away = far(u->at, open[i]);           // a step costs half a move or more
                if (least_away <= edge) least_away = edge + 1;
                if (!more && least_away <= reach * PATH_MOVE && most_worth(g, open[i], least_away) >= best) more = worth_at(g, u->owner, open, i, least_away) >= best;
                continue;
            }
            if (most_worth(g, open[i], away) < best) continue;
            int score = worth_at(g, u->owner, open, i, away);
            // What takes long to find out is only asked about a tile that would win.
            if (score < best || score < least || (score == best && i > winner) || unit_civilian_at(g, open[i]) >= 0 || enemy_near(g, u->owner, open[i], 2)) continue;
            best = score;
            winner = i;
        }
        seen = edge;
        if (look >= reach || !more) break;
    }
    if (winner < count) *out = open[winner];
    return winner < count;
}

// Which tile each worker is on its way to this turn, so that they do not all walk to the same one.
static struct {
    uint32_t seed;
    int turn, player, count;
    struct { Point at; int16_t unit; } list[UNIT_LIMIT];
} claims;

static bool claimed(int unit, Point at)
{
    for (int i = 0; i < claims.count; i++) if (claims.list[i].unit != unit && claims.list[i].at.x == at.x && claims.list[i].at.y == at.y) return true;
    return false;
}

static void claim(int unit, Point at)
{
    int i = 0;
    while (i < claims.count && claims.list[i].unit != unit) i++;
    if (i == UNIT_LIMIT) return;
    if (i == claims.count) claims.count++;
    claims.list[i].at = at;
    claims.list[i].unit = unit;
}

static bool best_work(const Game *g, int unit, Point *out)
{
    static Point open[MAP_MAX * MAP_MAX];
    const Unit *u = &g->units[unit];
    int count = 0;
    bool near = false;
    if (idle_as_of != workers_times()) list_idle_land(g, u->owner);       // a city was founded or taken
    if (claims.turn != g->turn || claims.player != u->owner || claims.seed != g->seed) {
        claims.turn = g->turn;
        claims.player = u->owner;
        claims.seed = g->seed;
        claims.count = 0;
    }
    for (int i = 0; i < idle_count; i++) {
        Point at = idle_land[i];
        if (!wants_work(g, u->owner, at.x, at.y) || claimed(unit, at)) continue;
        near = near || (far(u->at, at) <= WORK_NEAR / 2 && unit_civilian_at(g, at) < 0);
        open[count++] = at;
    }
    // Most have something good nearby, and looking for that is quick.
    return count && ((near && best_within(g, unit, open, count, WORK_NEAR, 0, out)) || best_within(g, unit, open, count, 24, -999, out));
}

// Lays the next piece of the road that roads_plan has picked, or improves the nearest
// worked tile that needs it.
static bool work(Game *g, int unit)
{
    static Point goals[MAP_MAX * MAP_MAX];
    Unit *u = &g->units[unit];
    if (u->order == ORDER_IMPROVE || u->order == ORDER_POST || u->order == ORDER_ROAD || u->order == ORDER_RAIL || u->order == ORDER_FORT || !u->moves) return false;
    if (enemy_near(g, u->owner, u->at, 3)) return go_home(g, unit);
    if (road_wanted(u->at.x, u->at.y) && (roads_want_rail() ? unit_can_rail(g, unit) : unit_can_road(g, unit))) {
        unit_order(g, unit, roads_want_rail() ? ORDER_RAIL : ORDER_ROAD);
        return false;
    }
    if (wants_work(g, u->owner, u->at.x, u->at.y) && unit_can_improve(g, unit)) {
        unit_order(g, unit, wants_post(g, &g->tiles[u->at.y][u->at.x]) ? ORDER_POST : ORDER_IMPROVE);
        return false;
    }
    if (fort_wanted(u->at) && unit_can_fort(g, unit)) {
        unit_order(g, unit, ORDER_FORT);
        return false;
    }
    if (go_on(g, unit)) return true;
    enum { ROADS, LAND, FORTS };
    for (int job = ROADS; job <= FORTS; job++) {            // joining cities comes first
        if (job == LAND) {
            Point best;
            if (!best_work(g, unit, &best)) continue;
            claim(unit, best);
            if (set_out_for(g, unit, &best, 1, 40)) return true;
            continue;
        }
        int count = 0, places = ai.fort_count;
        const Point *place = job == ROADS ? roads_wanted(&places) : ai.forts;
        for (int i = 0; i < places; i++) if (unit_civilian_at(g, place[i]) < 0 && !enemy_near(g, u->owner, place[i], 2)) goals[count++] = place[i];
        if (!count) continue;
        if (set_out_for(g, unit, goals, count, 40)) return true;
    }
    return help_out(g, unit);
}

void ai_worker(Game *g, int unit)
{
    roads_plan(g, g->units[unit].owner);
    ai.fort_count = 0;                              // people choose their own places for those
    list_idle_land(g, g->units[unit].owner);
    list_foes(g, g->units[unit].owner);
    units_index(g);
    trail.unit = -1;
    for (int i = 0; i < UNIT_STEPS && work(g, unit); i++) {}
    units_index_end();
}

// --- At sea ---

static bool find_attack(const Game *g, int unit, Point *out);

// Somebody who needs a boat: settlers with no room left at home, an army whose
// target is over the sea, and soldiers left behind on foreign land.
static bool wants_ride(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!u->active || u->owner != ai.player || unit_aboard(g, unit)) return false;
    int here = region_at(u->at);
    if (u->type == U_SETTLER) return ai.far_sites && !ai.region_sites[here];
    if (!is_army(g, unit) || u->damage >= 5) return false;
    bool attacking = g->players[ai.player].stance == STANCE_ATTACK && ai.overseas;
    if (attacking) return here != region_at(g->cities[g->players[ai.player].target_city].center);
    return !ai.home[here] && g->players[ai.player].stance != STANCE_ATTACK;
}

#define LANDING_RANGE 4             // moves from the target when going ashore
static bool sails(const Unit *u) { return u->order == ORDER_GOTO; }     // a rival's galley that is under way

// Sea tiles beside land that `fits`.
static int waters_off(const Game *g, bool (*fits)(const Game *, Point), Point *out)
{
    static bool good[MAP_MAX][MAP_MAX];           // sea beside land that fits
    int count = 0;
    memset(good, 0, sizeof good);
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            if (!ai.region[y][x]) continue;
            bool shore = false;
            for (int v = y - 1; v <= y + 1; v++)
                for (int u = x - 1; u <= x + 1; u++) shore |= map_inside(u, v) && g->tiles[v][u].sea;
            if (!shore || !fits(g, (Point){x, y})) continue;
            for (int v = y - 1; v <= y + 1; v++)
                for (int u = x - 1; u <= x + 1; u++) if (map_inside(u, v)) good[v][u] = true;
        }
    for (int y = 1; y < map_size - 1; y++)
        for (int x = 1; x < map_size - 1; x++) if (good[y][x] && g->tiles[y][x].sea) out[count++] = (Point){x, y};
    return count;
}

static bool open_ground(const Game *g, Point p) { return !g->tiles[p.y][p.x].density && unit_soldier_at(g, p) < 0; }
static bool own_street(const Game *g, Point p) { const Tile *t = &g->tiles[p.y][p.x]; return t->density && mine(g, t->city); }
static bool near_rally(const Game *g, Point p) { return ai.home[region_at(p)] && far(p, g->players[ai.player].rally) <= 3 && ai.gather[p.y][p.x] != PATH_FAR; }
static bool near_far_site(const Game *g, Point p) { return region_at(p) == region_at(ai.far_site) && far(p, ai.far_site) <= 4 && open_ground(g, p); }
static bool on_far_land(const Game *g, Point p) { return region_at(p) == region_at(ai.far_site) && open_ground(g, p); }
static bool near_target(const Game *g, Point p)
{
    return region_at(p) == region_at(g->cities[g->players[ai.player].target_city].center) && ai.route[p.y][p.x] <= LANDING_RANGE * PATH_MOVE && open_ground(g, p);
}
static bool on_target_land(const Game *g, Point p)
{
    return region_at(p) == region_at(g->cities[g->players[ai.player].target_city].center) && open_ground(g, p);
}

static bool lone_passenger(const Game *g, Point p)
{
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->active && u->owner == ai.player && far(u->at, p) <= 2 && region_at(u->at) == region_at(p) && wants_ride(g, i)) return true;
    }
    return false;
}

#define BOATLOAD 3                  // soldiers worth a crossing, once the first wave has gone
#define SEA_PLANS 6
#define PATH_PIECE 600              // tiles of a search in one step
// The fields for boats and passengers, one in each step.
static void plan_sea(const Game *g, int part)
{
    static Point goals[MAP_MAX * MAP_MAX];
    const Player_State *p = &g->players[ai.player];
    bool war = p->stance == STANCE_ATTACK && ai.overseas;
    int count = 0;
    switch (part) {
    case 0:                                         // on foot, to where the army embarks
        if (war) seek(g, false, &p->rally, 1, 120, &ai.gather);
        else memset(ai.gather, PATH_FAR, sizeof ai.gather);
        break;
    case 1:                                         // on foot, to a galley that waits
        for (int i = 0; i < g->unit_count; i++) {
            const Unit *u = &g->units[i];
            if (u->active && u->owner == ai.player && unit_capacity(u->type) && !sails(u) && unit_cargo_count(g, i) < unit_capacity(u->type)) goals[count++] = u->at;
        }
        seek(g, false, goals, count, 60, &ai.board);
        break;
    case 2: count = waters_off(g, own_street, goals), seek(g, true, goals, count, 120, &ai.dock); break;
    case 3:                                         // to whoever waits for a galley
        count = war ? waters_off(g, near_rally, goals) : waters_off(g, lone_passenger, goals);
        seek(g, true, goals, count, 120, &ai.pickup);
        break;
    case 4:                                         // to the enemy's shore
        if (war) count = waters_off(g, near_target, goals);
        if (war && !count) count = waters_off(g, on_target_land, goals);
        seek(g, true, goals, count, 120, &ai.landing);
        break;
    case 5:                                         // to new land
        if (ai.far_sites) count = waters_off(g, near_far_site, goals);
        if (ai.far_sites && !count) count = waters_off(g, on_far_land, goals);
        seek(g, true, goals, count, 120, &ai.shore);
        break;
    }
}

// Goes to a waiting galley and gets on.
static bool ride(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!ai.boats) return false;
    if (walk(g, unit, ai.board)) return true;
    return u->type != U_SETTLER && ai.gather[u->at.y][u->at.x] > 3 * PATH_MOVE && walk(g, unit, ai.gather);
}

// Puts everyone ashore, each on the best tile it can reach. True if anyone is still aboard.
static bool unload(Game *g, int boat, bool settling)
{
    for (int i = unit_cargo(g, boat, -1), next; i >= 0; i = next) {
        next = unit_cargo(g, boat, i);
        const Unit *u = &g->units[i];
        int best = -1000;
        Point to = u->at;
        for (int y = u->at.y - 1; y <= u->at.y + 1; y++)
            for (int x = u->at.x - 1; x <= u->at.x + 1; x++) {
                Point at = {x, y};
                if (!map_inside(x, y) || g->tiles[y][x].sea || !unit_can_step(g, i, at)) continue;
                int score = settling ? ai.site[y][x] - ai.danger[y][x] : ai.overseas && ai.route[y][x] != PATH_FAR ? 100 - ai.route[y][x] / PATH_MOVE : ai.home[region_at(at)];
                if (score > best) { best = score; to = at; }
            }
        if (best > -1000) unit_move(g, i, to.x - u->at.x, to.y - u->at.y);
    }
    return unit_cargo_count(g, boat) > 0;
}

// Explorers split up: each leaves alone what another is closer to.
static Point fellows[MAX_UNITS];        // others who could go and look
static bool goes_first[MAX_UNITS];      // when as near as this one

static int find_fellows(const Game *g, int unit)
{
    int count = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (i == unit || !u->active || u->owner != ai.player || unit_is_civilian(u->type) || unit_is_boat(u->type) || unit_aboard(g, i) || ai.post[i] != NO_CITY) continue;
        fellows[count] = u->at;
        goes_first[count++] = i < unit;
    }
    return count;
}

static bool someone_closer(Point from, Point at, int count)
{
    int d = far(from, at);
    for (int i = 0; i < count; i++) {
        int other = far(fellows[i], at);
        if (other < d || (other == d && goes_first[i])) return true;
    }
    return false;
}

#define SCOUT_LOOK 4                 // moves further to look each time
#define SCOUT_ALSO (2 * PATH_MOVE)   // places this much further may still be nearer by the way back

// To the nearest of these places, or with `split` of those that no fellow is closer to. There are
// often hundreds, so it looks from the explorer outward first, to leave out all that are far away.
static bool go_look(Game *g, int unit, Point *goals, int count, int reach, bool split)
{
    static PathField field;
    const Unit *u = &g->units[unit];
    int others = split ? find_fellows(g, unit) : 0, nearest = PATH_FAR, seen = -1;
    if (!count) return false;
    path_begin(g, u->owner, unit_is_boat(u->type), &u->at, 1, reach);
    for (int look = SCOUT_LOOK; seen < reach * PATH_MOVE; look += SCOUT_LOOK) {
        int edge = look < reach ? look * PATH_MOVE : PATH_FAR - 1;
        path_reach(look);
        for (int i = 0; i < count; i++) {
            int away = path_away(goals[i]);
            if (away > seen && away <= edge && away < nearest && !someone_closer(u->at, goals[i], others)) nearest = away;
        }
        seen = edge;
        if (nearest + SCOUT_ALSO <= edge) break;
    }
    int kept = 0;
    for (int i = 0; i < count; i++) if (path_away(goals[i]) <= nearest + SCOUT_ALSO && !someone_closer(u->at, goals[i], others)) goals[kept++] = goals[i];
    path_for(g, unit, goals, kept ? kept : count, reach, field);           // nothing of its own: help the others
    return walk(g, unit, field);
}

static bool explore_sea(Game *g, int unit)
{
    static Point goals[MAP_MAX * MAP_MAX];
    int count = 0, edges;
    const Point *edge = known_edge(g, g->units[unit].owner, &edges);
    for (int i = 0; i < edges; i++) if (g->tiles[edge[i].y][edge[i].x].sea) goals[count++] = edge[i];
    return go_look(g, unit, goals, count, 120, false);
}

// Fetch, carry, put ashore; with nobody to carry, look around.
static bool run_galley(Game *g, int unit)
{
    Unit *u = &g->units[unit];
    const Player_State *p = &g->players[ai.player];
    bool war = p->stance == STANCE_ATTACK && ai.overseas, settling = false;
    int count = 0;
    for (int i = unit_cargo(g, unit, -1); i >= 0; i = unit_cargo(g, unit, i)) { count++; settling |= g->units[i].type == U_SETTLER; }
    if (!count) {
        u->order = ORDER_NONE;
        int cost = unit_upgrade_cost(g, unit);
        if (cost && p->gold >= cost) { unit_upgrade(g, unit); return false; }
        if (ai.pickup[u->at.y][u->at.x] == 0) return false;
        if (walk(g, unit, ai.pickup)) return true;
        if (ai.pickup[u->at.y][u->at.x] != PATH_FAR) return false;
        return explore_sea(g, unit) || walk(g, unit, ai.dock);
    }
    if (settling && !ai.far_sites) settling = false;                    // somebody else got there first
    if (!sails(u)) {
        bool full = count == unit_capacity(u->type);
        if (war && !settling && !full && !(p->marching && count >= BOATLOAD)) return false;
        if (war && !settling && !p->marching) return false;
        u->order = ORDER_GOTO;
    }
    uint8_t (*way)[MAP_MAX] = settling ? ai.shore : war ? ai.landing : ai.dock;
    if (way[u->at.y][u->at.x] && walk(g, unit, way)) return u->moves;
    if (way[u->at.y][u->at.x] <= 1 && !unload(g, unit, settling)) u->order = ORDER_NONE;
    return false;
}

static bool run_warship(Game *g, int unit)
{
    static PathField field;
    static Point goals[MAX_UNITS];
    const Unit *u = &g->units[unit];
    Point at;
    if (find_attack(g, unit, &at)) { combat_attack(g, unit, at); return false; }
    int cost = unit_upgrade_cost(g, unit);
    if (cost && g->players[ai.player].gold >= cost + 30) { unit_upgrade(g, unit); return false; }
    if (u->damage >= 4) return walk(g, unit, ai.dock);
    int count = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *o = &g->units[i];
        if (o->active && unit_is_boat(o->type) && at_war(g, ai.player, o->owner) && sees(g, o->at)) goals[count++] = o->at;
    }
    if (count) {
        path_for(g, unit, goals, count, 20, field);
        if (walk(g, unit, field)) return true;
    }
    if (g->players[ai.player].marching && ai.overseas) return walk(g, unit, ai.landing);
    return walk(g, unit, ai.dock);
}

static bool near_city(const Game *g, Point p, int range)
{
    for (int i = 0; i < ai.taken_count; i++) if (far(ai.taken[i], p) < range) return true;
    for (int i = 0; i < g->city_count; i++) if (far(g->cities[i].center, p) < range) return true;
    return false;
}

// Settlers that nobody has land for go back to live in the nearest city.
static bool give_up(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!player_cities(g, ai.player)) { unit_found(g, unit); return false; }        // the first city may stand anywhere
    if (ai.far_sites && galleys_making(g, ai.player)) return false;   // a boat is coming
    const Tile *t = &g->tiles[u->at.y][u->at.x];
    if (t->density && mine(g, t->city)) { city_join(g, t->city, unit); return false; }
    return go_home(g, unit) && u->moves;
}

// The best site for the walk, looking a little further at a time until nothing out there could be better.
static bool best_site(const Game *g, Point from, Point *out)
{
    static struct { Point at; int16_t score; bool tight; } open[MAP_MAX * MAP_MAX];
    int count = 0, most = -1000, best = -1000, winner = 0, seen = -1;
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            bool tight = ai.site[y][x] < 0;
            int worth = tight ? ai.tight[y][x] : ai.site[y][x];
            if (worth < (tight ? TIGHT_MIN : 0) || ai.danger[y][x]) continue;
            int score = worth * 2 - (tight || worth < SITE_MIN ? 40 : 0);       // for one right here
            if (score > most) most = score;
            open[count].at = (Point){x, y};
            open[count].score = score;
            open[count++].tight = tight;
        }
    path_begin(g, ai.player, false, &from, 1, SITE_REACH);
    for (int look = SITE_LOOK; count && seen < SITE_REACH * PATH_MOVE && most - (seen + 1) * 3 / PATH_MOVE >= best; look += SITE_LOOK) {
        int edge = look < SITE_REACH ? look * PATH_MOVE : PATH_FAR - 1;
        path_reach(look);
        for (int i = 0; i < count; i++) {
            int away = path_away(open[i].at), score = open[i].score - away * 3 / PATH_MOVE;
            if (away <= seen || away > edge || score < best || (score == best && i > winner)) continue;
            if (near_city(g, open[i].at, open[i].tight ? TIGHT_SPACING : SITE_SPACING)) continue;
            best = score;
            winner = i;
        }
        seen = edge;
    }
    if (best > -1000) *out = open[winner].at;
    return best > -1000;
}

static bool settle(Game *g, int unit)
{
    static Point best;
    const Unit *u = &g->units[unit];
    bool moved = go_on(g, unit);
    if (!moved) {
        if (wants_ride(g, unit) && ai.boats) return ride(g, unit);
        if (!best_site(g, u->at, &best)) return give_up(g, unit);
        if (best.x == u->at.x && best.y == u->at.y) { unit_found(g, unit); return false; }
        moved = set_out_for(g, unit, &best, 1, 60);
    }
    bool there = u->at.x == best.x && u->at.y == best.y;
    if (there) { unit_found(g, unit); return false; }
    if ((!moved || !u->moves) && ai.taken_count < MAX_CITIES) ai.taken[ai.taken_count++] = best;
    return moved && u->moves;
}

// Every village and camp there is, listed once a turn. New ones never come, but old ones go.
static Point finds[FINDS];
static int find_count;

static void list_finds(const Game *g)
{
    find_count = stand_count = 0;
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++)
            {
                const Tile *t = &g->tiles[y][x];
                if ((t->hut || t->camp) && find_count < FINDS) finds[find_count++] = (Point){x, y};
                if (t->fort && stand_count < FINDS) stands[stand_count++] = (Point){x, y};
            }
}

// Toward the nearest village or, for soldiers, a camp they could take.
static bool go_find(Game *g, int unit, bool camps, int range)
{
    static PathField field;
    Point goals[FINDS], from = g->units[unit].at;
    int count = 0;
    for (int i = 0; i < find_count; i++) {
        Point at = finds[i];
        const Tile *t = &g->tiles[at.y][at.x];
        if (far(from, at) > range || !(camps ? t->camp : t->hut) || !knows(g, ai.player, at)) continue;
        int guard = camps ? unit_soldier_at(g, at) : -1;
        if (guard < 0 || UNITS[g->units[unit].type].attack > UNITS[g->units[guard].type].defense) goals[count++] = at;
    }
    if (!count) return false;
    path_for(g, unit, goals, count, range * 2, field);
    return walk(g, unit, field);
}

static bool explore(Game *g, int unit)
{
    static Point goals[MAP_MAX * MAP_MAX];
    if (!unit_is_boat(g->units[unit].type) && go_find(g, unit, false, 8)) return true;
    int count = 0;
    int edges;
    const Point *edge = known_edge(g, ai.player, &edges);
    for (int i = 0; i < edges; i++) if (path_open(g, ai.player, edge[i].x, edge[i].y)) goals[count++] = edge[i];
    return go_look(g, unit, goals, count, 80, true);
}

void ai_scout(Game *g, int unit)
{
    ai.player = g->units[unit].owner;
    list_finds(g);
    list_foes(g, ai.player);
    known_forget();
    memset(ai.post, NO_CITY, sizeof ai.post);
    for (int i = 0; i < UNIT_STEPS && g->units[unit].moves; i++)
        if (!(unit_is_boat(g->units[unit].type) ? explore_sea(g, unit) : explore(g, unit))) break;
}

#define CHARGE_NERVE 120
// The best target in reach, or false if nothing is worth it.
static bool find_attack(const Game *g, int unit, Point *out)
{
    const Unit *u = &g->units[unit];
    int range = UNITS[u->type].range, best = 0;
    for (int y = u->at.y - range; y <= u->at.y + range; y++)
        for (int x = u->at.x - range; x <= u->at.x + range; x++) {
            Point at = {x, y};
            if (!combat_can_attack(g, unit, at)) continue;
            int soldier = unit_soldier_at(g, at), odds = combat_odds(g, unit, at), score;
            const Tile *t = &g->tiles[y][x];
            bool in_city = t->density && g->cities[t->city].center.x == x && g->cities[t->city].center.y == y;
            int prize = soldier >= 0 ? UNITS[g->units[soldier].type].cost : 0;
            if (in_city) prize += soldier >= 0 ? 30 : 60 + g->cities[t->city].population * 3;
            // Driving off someone who is burning houses is worth more.
            if (t->density && mine(g, t->city)) prize += 30;
            if (range > 1) {
                int hurt = soldier >= 0 ? g->units[soldier].damage : g->cities[t->city].damage;
                if (soldier < 0 && hurt >= HEALTH - 1) continue;        // nothing left to shoot at
                score = prize + odds * 2;
            } else {
                int nerve = 45 + nature_of(g, ai.player)->war * 2;
                // Together they wear a city down, even if the first of them fall.
                if (ai.charge && in_city && t->city == g->players[ai.player].target_city) nerve += CHARGE_NERVE;
                score = odds * prize - (100 - odds) * UNITS[u->type].cost * unit_men(u) * 100 / (nerve + 60);
            }
            if (score > best) { best = score; *out = at; }
        }
    return best > 0;
}

// The soldier in the middle of a city is what keeps it. It only goes out to fight when that
// leaves nobody near who could walk in.
static bool holds_city(const Game *g, int unit)
{
    Point at = g->units[unit].at;
    const Tile *t = &g->tiles[at.y][at.x];
    return t->density && mine(g, t->city) && !far(at, g->cities[t->city].center) && ai.danger[at.y][at.x] > 0;
}

static bool safe_to_leave(const Game *g, int unit, Point enemy)
{
    if (!holds_city(g, unit) || UNITS[g->units[unit].type].range > 1) return true;
    int foe = unit_soldier_at(g, enemy), danger = ai.danger[g->units[unit].at.y][g->units[unit].at.x];
    return foe >= 0 && danger <= UNITS[g->units[foe].type].attack * (HEALTH - g->units[foe].damage / 2) / HEALTH;
}

// With two of its kind beside it. A guard may take in others, but never leaves its post for them.
static bool join_up(Game *g, int unit)
{
    int mates[SQUAD_MATES];
    if (!unit_can_join(g, unit)) return false;
    unit_mates(g, unit, mates);
    for (int i = 0; i < SQUAD_MATES; i++) if (!is_army(g, mates[i])) return false;
    return unit_join(g, unit);
}

#define MATES_REACH 8               // tiles an idle soldier walks to form a squad

// Idle soldiers of a kind gather around the first of them. True while this one is still on its way.
static bool find_mates(Game *g, int unit)
{
    static PathField field;
    const Unit *u = &g->units[unit];
    if (u->squad || !tech_known(g, u->owner, SQUAD_TECH)) return false;
    int first = NO_UNIT, count = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *o = &g->units[i];
        if (!o->active || o->type != u->type || o->owner != u->owner || o->squad || far(o->at, u->at) > MATES_REACH) continue;
        if (!is_army(g, i) || region_at(o->at) != region_at(u->at)) continue;
        if (first == NO_UNIT) first = i;
        count++;
    }
    if (count < SQUAD || first == unit || far(g->units[first].at, u->at) <= 1) return false;
    path_for(g, unit, &g->units[first].at, 1, 40, field);
    return walk(g, unit, field);
}

// Returns true while the unit may still do something this turn.
static bool fight(Game *g, int unit)
{
    Unit *u = &g->units[unit];
    Player_State *p = &g->players[ai.player];
    Point at;
    if (find_attack(g, unit, &at) && safe_to_leave(g, unit, at)) { combat_attack(g, unit, at); return false; }
    if (holds_city(g, unit)) { unit_order(g, unit, ORDER_FORTIFY); return false; }

    if (join_up(g, unit)) return false;
    int cost = unit_upgrade_cost(g, unit);
    if (cost && p->gold >= cost) { unit_upgrade(g, unit); return false; }

    const Tile *t = &g->tiles[u->at.y][u->at.x];
    bool in_fort = own_fort(g, u->at), home = in_fort || (t->density && mine(g, t->city));
    if (u->damage >= 5 && !home) return go_home(g, unit);
    if (u->damage >= 3 && home && !p->marching) return false;

    int post = ai.post[unit];
    if (post != NO_CITY) {
        static PathField field;
        Point center = g->cities[post].center;
        if (far(u->at, center) == 0 || (far(u->at, center) == 1 && unit_soldier_at(g, center) >= 0)) {
            unit_order(g, unit, ORDER_FORTIFY);
            return false;
        }
        path_for(g, unit, &center, 1, 40, field);
        return walk(g, unit, field);
    }
    if (wants_ride(g, unit) && !(p->stance == STANCE_ATTACK && !ai.overseas)) return ride(g, unit);
    // At war with someone it cannot find: a few go and look, and the rest guard what there is.
    if (p->stance == STANCE_DEFEND && ai.threatened < 0 && p->target_city == NO_CITY) {
        if (!ai.steps) ai.searchers++;
        return ai.searchers <= SEARCHERS ? explore(g, unit) : !home && go_home(g, unit);
    }
    if (p->stance == STANCE_ATTACK || p->stance == STANCE_DEFEND) {
        bool gathering = !p->marching && !ai.overseas && ai.route[u->at.y][u->at.x] <= 3 * PATH_MOVE;
        // The first to come wait for the rest.
        if (p->stance == STANCE_ATTACK && p->marching && !ai.overseas && !ai.charge && !raiding(g) && ai.route[u->at.y][u->at.x] <= FRONT_WAIT * PATH_MOVE) return false;
        // Shooters stop at range rather than walking up to the walls.
        bool in_place = (p->marching || ai.overseas) && UNITS[u->type].range > 1 && ai.route[u->at.y][u->at.x] <= 2 * PATH_MOVE;
        if (gathering || in_place) return false;
        if (walk(g, unit, ai.route)) return true;
        if (ai.round >= ROUND_AGAIN) walk_around(g, unit, ai.route);
        return false;
    }
    if (ai.wary >= 0 && ai.route[u->at.y][u->at.x] > 2 * PATH_MOVE) return walk(g, unit, ai.route);       // to where strangers gather
    if (u->damage < 3 && (go_find(g, unit, false, 6) || go_find(g, unit, true, 8))) return true;
    if (!in_fort && man_fort(g, unit)) return true;
    if (find_mates(g, unit)) return true;
    if (!home) return go_home(g, unit);
    unit_order(g, unit, ORDER_FORTIFY);
    return false;
}

// A wonder if one is under way there, or else learning. Captured ones have to be brought home.
static bool do_great_things(Game *g, int unit)
{
    const Tile *t = &g->tiles[g->units[unit].at.y][g->units[unit].at.x];
    int item = t->density ? g->cities[t->city].item : ITEM_NONE;
    if (ITEM_IS_WONDER(item) && great_can(g, unit, GREAT_BUILD)) great_use(g, unit, GREAT_BUILD);
    else if (great_can(g, unit, GREAT_STUDY)) great_use(g, unit, GREAT_STUDY);
    else if (great_can(g, unit, GREAT_TRADE)) great_use(g, unit, GREAT_TRADE);
    else return go_home(g, unit);
    return false;
}

// Out of the way of soldiers, and otherwise wherever it does the most good.
static bool run_caravan(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    Trip trip;
    if (enemy_near(g, ai.player, u->at, 3)) return go_home(g, unit);
    if (u->order == ORDER_TRADE || u->order == ORDER_SUPPLY) caravan_go(g, unit);
    else if (caravan_trips(g, unit, &trip, 1)) caravan_send(g, unit, trip.city, trip.help);
    return false;
}

#define PLANE_HURT 5                // worse than this, a plane stays home until it is mended
// It strikes what is in reach, or else moves up to where the army is going, or has a look there.
static bool run_plane(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    const Player_State *p = &g->players[ai.player];
    Point at, front;
    if (u->damage >= PLANE_HURT) return false;
    if (find_attack(g, unit, &at)) { air_fly(g, unit, at); return false; }
    if (p->target_city >= g->city_count || mine(g, p->target_city)) return false;
    front = g->cities[p->target_city].center;
    int best = -1, nearest = far(u->at, front);
    if (nearest <= UNITS[u->type].range) { if (at_war(g, ai.player, g->cities[p->target_city].owner)) air_fly(g, unit, front); return false; }
    for (int i = 0; i < g->city_count; i++) {
        if (!mine(g, i) || far(g->cities[i].center, front) >= nearest || air_trip(g, unit, g->cities[i].center) != AIR_LAND) continue;
        nearest = far(g->cities[i].center, front), best = i;
    }
    if (best >= 0) air_fly(g, unit, g->cities[best].center);
    return false;
}

static bool run_unit(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!u->active || u->owner != ai.player || !u->moves) return false;
    if (unit_is_plane(u->type)) return run_plane(g, unit);
    if (unit_aboard(g, unit)) return false;
    if (unit_capacity(u->type)) return run_galley(g, unit);
    if (unit_is_boat(u->type)) return run_warship(g, unit);
    if (u->type == U_SETTLER) return settle(g, unit);
    if (u->type == U_WORKER) return work(g, unit);
    if (u->type == U_SCOUT) return explore(g, unit);
    if (u->type == U_GREAT) return do_great_things(g, unit);
    if (u->type == U_CARAVAN) return run_caravan(g, unit);
    return fight(g, unit);
}

// --- One turn ---

static bool in_round(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!u->active || u->owner != ai.player) return false;
    if (ai.round <= ROUND_MOVE) return (UNITS[u->type].range > 1) == (ai.round == ROUND_SHOOT);
    return u->moves && is_army(g, unit) && ai.route[u->at.y][u->at.x] != PATH_FAR;
}

static bool next_round(const Game *g)
{
    if (ai.round == ROUND_LAST || (ai.round == ROUND_MOVE && (!g->players[ai.player].marching || ai.overseas))) return false;
    ai.round++;
    ai.index = ai.steps = 0;
    return true;
}

void ai_start(Game *g, int player)
{
    (void)g;
    ai.player = player;
    ai.phase = AI_LOOK;
    ai.index = ai.steps = ai.taken_count = ai.searchers = 0;
    ai.seeking = NULL;
    ai.round = ROUND_SHOOT;
}

int ai_phase(void) { return ai.phase; }
static void next_phase(void) { ai.phase++; ai.index = ai.steps = 0; }

static bool one_step(Game *g)
{
    switch ((AiPhase)ai.phase) {
    case AI_LOOK: look(g); look_for_gathering(g); next_phase(); return true;
    case AI_LANDS: look_at_lands(g); next_phase(); return true;
    case AI_GUARD: assign_guards(g); next_phase(); return true;
    case AI_SITES:
        weigh_sites(g, ai.index);
        ai.index += SITE_ROWS;
        if (ai.index >= map_size) next_phase();
        return true;
    case AI_PLAN: plan(g); next_phase(); return true;
    case AI_ROUTE:
        if (ai.seeking) {
            if (path_continue(PATH_PIECE, *ai.seeking)) ai.seeking = NULL;
            return true;
        }
        if (ai.index > (ai.boats ? SEA_PLANS : 0)) { next_phase(); return true; }
        if (!ai.index) { set_out(g); find_route(g); }
        else plan_sea(g, ai.index - 1);
        ai.index++;
        return true;
    case AI_CITIES:
        while (ai.index < g->city_count && !mine(g, ai.index)) ai.index++;
        if (ai.index >= g->city_count) { next_phase(); return true; }
        city_set_tall(g, ai.index, wants_tall(g, ai.index));
        run_city(g, ai.index++);
        return true;
    case AI_ROADS: roads_plan(g, ai.player); next_phase(); return true;
    case AI_FORTS: plan_forts(g); list_idle_land(g, ai.player); list_finds(g); list_foes(g, ai.player); known_forget(); next_phase(); return true;
    case AI_UNITS:
        while (ai.index < g->unit_count && !in_round(g, ai.index)) ai.index++;
        if (ai.index >= g->unit_count) { if (!next_round(g)) next_phase(); return true; }
        if (!ai.steps) trail.unit = -1;
        if (!run_unit(g, ai.index) || ++ai.steps >= UNIT_STEPS) { ai.index++; ai.steps = 0; }
        return true;
    case AI_DONE: break;
    }
    return false;
}

bool ai_step(Game *g)
{
    units_index(g);
    bool more = one_step(g);
    units_index_end();
    return more;
}
