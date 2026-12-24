// How a rival thinks. Each turn it sizes up the world, picks a stance, then runs
// its cities and units one at a time. Every ai_step call does a little of that.
// It knows only what its own units and cities have seen, plus the standings that
// the human can also look up.
#include "ai.h"

#include <stdlib.h>
#include <string.h>
#include "city.h"
#include "combat.h"
#include "map.h"
#include "path.h"
#include "players.h"
#include "rules.h"
#include "units.h"

#define SITE_ROWS 6                 // rows of city sites weighed in one step
#ifndef SITE_MIN
#define SITE_MIN 26                 // a site worth a settler
#endif
#ifndef SITE_SPACING
#define SITE_SPACING 7              // rivals leave their cities room to spread
#endif
#ifndef EXHIBITION_ALARM
#define EXHIBITION_ALARM 80        // how much more a rival wants to fight whoever builds it
#endif
#define UNIT_STEPS 6                // most actions for one unit in one turn
#define NEAR 4                      // tiles that count as gathered
#define NO_UNIT -1

Nature NATURE[NATURES] = {
    {"Ashfolk", "Maren", 8, 5, 3},
    {"Tidewardens", "Oswin", 5, 8, 5},
    {"Oakholders", "Brannoc", 5, 8, 3},
    {"Stonekin", "Hild", 6, 4, 6},
    {"Sunfielders", "Ysolde", 2, 6, 9},
    {"Frostmere", "Torvald", 7, 6, 4},
};

typedef enum { AI_LOOK, AI_SITES, AI_PLAN, AI_ROUTE, AI_CITIES, AI_UNITS, AI_DONE } AiPhase;

// Rebuilt every turn, so none of it needs saving.
static struct {
    uint8_t player, phase;
    int index, steps;
    int16_t danger[MAP_SIZE][MAP_SIZE];     // enemy attack strength that could land here
    int8_t site[MAP_SIZE][MAP_SIZE];        // worth as a city, or -1
    int best_site, sites;
    PathField route;                        // to the target city, or to the rally point
    uint8_t post[MAX_UNITS];                // the city this unit guards, or NO_CITY
    uint8_t guards[MAX_CITIES];
    Point taken[MAX_CITIES];                // sites already promised to a settler
    int taken_count;
    int threatened;                         // the city most in danger, or -1
} ai;

static int far(Point a, Point b)
{
    int dx = abs(a.x - b.x), dy = abs(a.y - b.y);
    return dx > dy ? dx : dy;
}

static bool mine(const Game *g, int city) { return g->cities[city].owner == ai.player; }
static bool sees(const Game *g, Point p) { return g->tiles[p.y][p.x].visible >> ai.player & 1; }
static bool knows(const Game *g, int player, Point p) { return g->tiles[p.y][p.x].seen >> player & 1; }

// --- Looking around ---

static void look(const Game *g)
{
    memset(ai.danger, 0, sizeof ai.danger);
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || !at_war(g, ai.player, u->owner) || unit_is_civilian(u->type) || !sees(g, u->at)) continue;
        int reach = UNITS[u->type].moves + 1, attack = UNITS[u->type].attack * (HEALTH - u->damage / 2) / HEALTH;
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

static int site_worth(const Game *g, int x, int y)
{
    static const int8_t WORTH[] = {[T_OCEAN] = 0, [T_COAST] = 2, [T_GRASS] = 2, [T_PLAINS] = 2, [T_FOREST] = 2, [T_HILLS] = 1, [T_MOUNTAIN] = 0};
    if (!map_buildable(g, x, y) || !knows(g, ai.player, (Point){x, y}) || g->tiles[y][x].density) return -1;
    for (int i = 0; i < g->city_count; i++)
        if (far(g->cities[i].center, (Point){x, y}) < SITE_SPACING) return -1;
    int total = 0;
    for (int v = -3; v <= 3; v++)
        for (int u = -3; u <= 3; u++) {
            if (!map_inside(x + u, y + v)) continue;
            const Tile *t = &g->tiles[y + v][x + u];
            if (t->city != NO_CITY) continue;
            total += WORTH[t->terrain] + (t->river ? 1 : 0);
        }
    total = total * 2 / 3 + (g->tiles[y][x].river ? 5 : 0);
    return total > 127 ? 127 : total;
}

static void weigh_sites(const Game *g, int row)
{
    if (row == 0) ai.best_site = ai.sites = 0;
    for (int y = row; y < row + SITE_ROWS && y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) {
            int worth = ai.site[y][x] = site_worth(g, x, y);
            if (worth >= SITE_MIN) ai.sites++;
            if (worth > ai.best_site) ai.best_site = worth;
        }
}

// --- Plans ---

// The least distance between two players' cities, among those `a` knows about.
static int gap_between(const Game *g, int a, int b)
{
    int best = MAP_SIZE;
    for (int i = 0; i < g->city_count; i++)
        for (int j = 0; j < g->city_count; j++) {
            if (g->cities[i].owner != a || g->cities[j].owner != b || !knows(g, a, g->cities[j].center)) continue;
            int d = far(g->cities[i].center, g->cities[j].center);
            if (d < best) best = d;
        }
    return best;
}

static bool building_exhibition(const Game *g, int player)
{
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == player && g->cities[i].item == ITEM_BUILDING(B_EXHIBITION)) return true;
    return false;
}

#ifndef CAPITAL_PRIZE
#define CAPITAL_PRIZE 14            // how much more a capital is worth attacking
#endif

static bool is_capital(const Game *g, int city) { return player_capital(g, g->cities[city].name / 16) == city; }

// How close someone is to winning, 0 to 100. Rivals gang up on the leader.
static int menace(const Game *g, int player)
{
    int share = g->players[player].land * 100 / (g->land ? g->land : 1), m = 0;
    if (share > DOMINION_PERCENT * 2 / 3) m = (share - DOMINION_PERCENT * 2 / 3) * 5;
    if (building_exhibition(g, player)) m += 40;
    int held = player_capitals(g, player);
    if (held > 1) m += held * 100 / g->player_count - 25;
    return m > 100 ? 100 : m;
}

// Whoever is building the Great Exhibition is about to win.
static bool exhibition_at(const Game *g, int city) { return g->cities[city].item == ITEM_BUILDING(B_EXHIBITION); }

static int race_to_stop(const Game *g, int other)
{
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == other && exhibition_at(g, i)) return EXHIBITION_ALARM;
    return 0;
}

// With a second capital in hand, a rival wants them all.
#ifndef AMBITION
#define AMBITION 40
#endif
static int ambition(const Game *g, int player, int other)
{
    if (player_capitals(g, player) < 2) return 0;
    for (int p = 0; p < g->player_count; p++) {
        int capital = player_capital(g, p);
        if (capital >= 0 && g->cities[capital].owner == other) return AMBITION;
    }
    return 0;
}

static int wish_for_war(const Game *g, int other)
{
    int me = ai.player, mine_now = player_strength(g, me), theirs = player_strength(g, other) + 10;
    int gap = gap_between(g, me, other);
    static const uint8_t GRACE[] = GRACE_TURNS;
    if (g->players[other].human && g->turn < GRACE[g->difficulty % 3]) return 0;
    int greed = ambition(g, me, other);
    if (gap > (greed ? 30 : 18)) return 0;
    int ratio = mine_now * 100 / theirs;
    if (ratio > 250) ratio = 250;
    return NATURE[g->players[me].nature].war * 6 + (ai.sites ? 0 : 20) + (ratio - 100) / 3 - gap + g->turn / 5 + menace(g, other) + race_to_stop(g, other) + greed;
}

bool ai_accepts_peace(const Game *g, int player, int from)
{
    const Player_State *p = &g->players[player];
    if (!at_war(g, player, from) || p->since[from] < 8) return false;
    int ratio = player_strength(g, player) * 100 / (player_strength(g, from) + 10);
    int tired = p->since[from] * 2, eager = NATURE[p->nature].war * 6;
    return tired + (100 - ratio) / 2 + 20 > eager + menace(g, from) + ambition(g, player, from);
}

static void talk(Game *g)
{
    int me = ai.player;
    Player_State *p = &g->players[me];
    int wars = 0;
    for (int o = 0; o < g->player_count; o++) wars += g->players[o].alive && at_war(g, me, o);
    for (int o = 0; o < g->player_count; o++) {
        if (o == me || !g->players[o].alive) continue;
        if (at_war(g, me, o)) {
            if (!ai_accepts_peace(g, me, o)) continue;
            if (g->players[o].human) { if (!p->patience) p->offers |= 1 << o; }
            else if (ai_accepts_peace(g, o, me)) { peace_make(g, me, o); wars--; }
        }
    }
    if (wars) return;
    int target = -1, most = 0;
    for (int o = 0; o < g->player_count; o++) {
        if (!g->players[o].alive || !war_allowed(g, me, o)) continue;
        int wish = wish_for_war(g, o);
        if (wish > most) { most = wish; target = o; }
    }
    if (target < 0 || most < 40) return;
    p->stance = STANCE_PREPARE;
    int ready = player_strength(g, me) * 100 / (player_strength(g, target) + 10);
    if (most >= 60 && ready >= 110 && player_strength(g, me) >= 40) war_declare(g, me, target);
}

static int center_defense(const Game *g, int city)
{
    return combat_defense_strength(g, U_SWORDSMAN, g->cities[city].center) / 100;
}

// The enemy city that is worth the most for the least trouble.
static int choose_target(const Game *g)
{
    int best = NO_CITY, best_score = -1000;
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (!at_war(g, ai.player, c->owner) || !knows(g, ai.player, c->center)) continue;
        int gap = MAP_SIZE;
        for (int j = 0; j < g->city_count; j++)
            if (mine(g, j) && far(g->cities[j].center, c->center) < gap) gap = far(g->cities[j].center, c->center);
        int score = c->population + 10 - gap * 3 - center_defense(g, i) + (i == g->players[ai.player].target_city ? 12 : 0)
                    + (is_capital(g, i) ? CAPITAL_PRIZE : 0) + (exhibition_at(g, i) ? EXHIBITION_ALARM : 0);
        if (score > best_score) { best_score = score; best = i; }
    }
    return best;
}

static bool is_army(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    return u->active && u->owner == ai.player && u->type > U_SCOUT && ai.post[unit] == NO_CITY;
}

static void plan(Game *g)
{
    Player_State *p = &g->players[ai.player];
    int cities = player_cities(g, ai.player);
    p->stance = ai.sites && cities < 4 + NATURE[p->nature].expand ? STANCE_EXPAND : STANCE_BUILD;
    talk(g);
    int target = choose_target(g);
    if (target != p->target_city) p->marching = 0;
    p->target_city = target;
    bool war = false;
    for (int o = 0; o < g->player_count; o++) war |= g->players[o].alive && at_war(g, ai.player, o);
    if (war) p->stance = target != NO_CITY ? STANCE_ATTACK : STANCE_DEFEND;
    if (ai.threatened >= 0) {
        Point c = g->cities[ai.threatened].center;
        if (ai.danger[c.y][c.x] > center_defense(g, ai.threatened) * 2 && !p->marching) p->stance = STANCE_DEFEND;
    }
    if (target != NO_CITY) {
        int nearest = MAP_SIZE;
        for (int j = 0; j < g->city_count; j++) {
            int d = far(g->cities[j].center, g->cities[target].center);
            if (mine(g, j) && d < nearest) { nearest = d; p->rally = g->cities[j].center; }
        }
    }
    p->focus = p->gold > 200 ? FOCUS_SCIENCE :             // plenty saved: learn with it
               p->gold < 25 || p->gold_rate < 0 ? FOCUS_GOLD :
               NATURE[p->nature].science >= 6 && p->gold > 60 ? FOCUS_SCIENCE : FOCUS_BALANCED;
    if (p->researching == NO_TECH) p->researching = ai_pick_tech(g, ai.player);
}

// Hold until enough of the army has gathered, then go together.
static void set_out(Game *g)
{
    Player_State *p = &g->players[ai.player];
    int gathered = 0, total = 0;
    for (int i = 0; i < g->unit_count; i++) {
        if (!is_army(g, i)) continue;
        int strength = UNITS[g->units[i].type].attack * (HEALTH - g->units[i].damage / 2) / HEALTH;
        total += strength;
        if (far(g->units[i].at, p->rally) <= NEAR) gathered += strength;
    }
    int need = p->target_city == NO_CITY ? 0 : center_defense(g, p->target_city) * 2;
    if (need < 12) need = 12;
    if (p->target_city == NO_CITY) { p->marching = 0; return; }
    if (!p->marching && gathered >= need) p->marching = 1;
    if (p->marching && total * 3 < need) p->marching = 0;
}

static void find_route(Game *g)
{
    Player_State *p = &g->players[ai.player];
    Point goal = p->rally;
    if (p->stance == STANCE_DEFEND && ai.threatened >= 0) goal = g->cities[ai.threatened].center;
    else if (p->stance == STANCE_ATTACK && p->marching) goal = g->cities[p->target_city].center;
    path_field(g, ai.player, &goal, 1, 120, ai.route);
}

// One guard for each city near strangers, more where there is danger.
static void assign_guards(const Game *g)
{
    memset(ai.post, NO_CITY, sizeof ai.post);
    memset(ai.guards, 0, sizeof ai.guards);
    for (int round = 0; round < 2; round++)
        for (int i = 0; i < g->city_count; i++) {
            Point c = g->cities[i].center;
            if (!mine(g, i)) continue;
            if (round && ai.danger[c.y][c.x] <= center_defense(g, i) && !is_capital(g, i)) continue;      // two for a capital
            int best = NO_UNIT, best_score = -1000;
            for (int n = 0; n < g->unit_count; n++) {
                const Unit *u = &g->units[n];
                if (!is_army(g, n) || UNITS[u->type].range > 1) continue;
                int distance = far(u->at, c);
                int score = UNITS[u->type].defense * 2 - UNITS[u->type].attack - distance * 4 + (distance == 0 ? 8 : 0);
                if (distance > 14 || score <= best_score) continue;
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
        if (!city_can_make(g, city, ITEM_UNIT(u))) continue;
        const UnitInfo *t = &UNITS[u];
        bool shoots = t->range > 1;
        if (siege != shoots) continue;
        int power = attack ? t->attack * 3 + t->defense + (t->moves > 2 ? 3 : 0) : t->defense * 3 + t->attack;
        int score = power * 100 / (t->cost + 20);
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
    for (int i = 0; i < g->unit_count; i++) n += g->units[i].active && g->units[i].owner == player && g->units[i].type > U_SCOUT;
    return n;
}

// Soldiers cost gold every turn, so there must be some to spare.
static bool can_afford(const Game *g, int player)
{
    const Player_State *p = &g->players[player];
    int making = 0;
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        making += c->owner == player && ITEM_IS_UNIT(c->item) && c->item > ITEM_UNIT(U_SCOUT);
    }
    return p->gold_rate - making > 0 || p->gold > 60 + (making - p->gold_rate) * 10;
}

static int building_worth(const Game *g, int city, int b)
{
    const City *c = &g->cities[city];
    const Nature *n = &NATURE[g->players[c->owner].nature];
    int room = city_content_limit(c) - c->population;
    bool best = true;
    switch ((BuildingType)b) {
    case B_GRANARY: return c->food > 0 ? 58 - c->population : 10;
    case B_TEMPLE: return room <= 3 ? 86 : 20;
    case B_MONUMENT: return room <= 4 ? 90 : 18;
    case B_WALLS: return (room <= 4 ? 84 : 16) + (ai.player == c->owner && ai.threatened == city ? 20 : 0);
    case B_BARRACKS: return c->production >= 6 ? 14 + n->war * 3 : 5;
    case B_LIBRARY: return 22 + c->trade * 3 + n->science * 2;
    case B_UNIVERSITY: return 20 + c->trade * 2 + n->science * 2;
    case B_MARKET: return 20 + c->trade * 3;
    case B_BANK: return 14 + c->trade * 2;
    case B_WORKSHOP: return 20 + c->production * 3;
    case B_AQUEDUCT: return c->population >= DRY_POPULATION - 4 ? 88 : 5;
    case B_EXHIBITION:
        for (int i = 0; i < g->city_count; i++)
            if (g->cities[i].owner == c->owner && i != city &&
                (g->cities[i].item == ITEM_BUILDING(b) || city_production(g, &g->cities[i]) > city_production(g, c))) best = false;
        return best ? 150 : 0;
    case BUILDING_TYPES: break;
    }
    return 0;
}

int ai_pick_item(const Game *g, int city, bool soldiers)
{
    const City *c = &g->cities[city];
    const Player_State *p = &g->players[c->owner];
    const Nature *n = &NATURE[p->nature];
    int best = ITEM_NONE, best_score = 0, cities = player_cities(g, c->owner);
#define OFFER(item, score) do { int i_ = (item), s_ = (score); \
    if (i_ != ITEM_NONE && city_can_make(g, city, i_)) { int t_ = city_turns_to_make(g, city, i_); s_ -= t_ > 30 ? 30 : t_; \
        if (s_ > best_score) { best_score = s_; best = i_; } } } while (0)

    for (int b = 0; b < BUILDING_TYPES; b++) OFFER(ITEM_BUILDING(b), building_worth(g, city, b));
    int workers = count_making(g, c->owner, ITEM_UNIT(U_WORKER)), wanted = cities * 2 / 3 + 1;
    if (workers < wanted && workers < 8) OFFER(ITEM_UNIT(U_WORKER), workers ? 58 : 82);

    if (soldiers) {
        bool danger = ai.danger[c->center.y][c->center.x] > 0;
        int settlers = count_making(g, c->owner, ITEM_UNIT(U_SETTLER));
        if (ai.sites && settlers < 1 + cities / 3 && c->population >= SETTLER_CITY_MIN - 1 && !danger)
            OFFER(ITEM_UNIT(U_SETTLER), 78 + n->expand * 2 + (cities < 3 ? 15 : 0));
        if (g->turn < 40 && !count_making(g, c->owner, ITEM_UNIT(U_SCOUT))) OFFER(ITEM_UNIT(U_SCOUT), 45);
        if (!ai.guards[city]) OFFER(best_soldier(g, city, false, false), danger ? 140 : can_afford(g, c->owner) ? 70 : 20);
        else if (danger && ai.guards[city] < 3) OFFER(best_soldier(g, city, false, false), 105);
        int count = soldier_count(g, c->owner), army = count - cities;
        bool siege = count % 3 == 2;
        int push = p->stance == STANCE_ATTACK ? 74 + n->war : p->stance == STANCE_PREPARE ? 66 + n->war * 2 :
                   p->stance == STANCE_DEFEND ? 84 : 34 + n->war * 3;
        push -= army * (p->stance == STANCE_ATTACK || p->stance == STANCE_PREPARE ? 3 : 10);
        if (!can_afford(g, c->owner)) push -= 60;
        int soldier = best_soldier(g, city, p->stance != STANCE_DEFEND, siege);
        OFFER(soldier != ITEM_NONE ? soldier : best_soldier(g, city, true, false), push);
    }
#undef OFFER
    return best_score >= 12 ? best : ITEM_WEALTH;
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
    int cost = city_buy_cost(g, city), spare = danger ? 0 : 40;
    bool wanted = danger ? ITEM_IS_UNIT(c->item) : true;
    if (cost && wanted && p->gold - cost >= spare && city_turns_to_make(g, city, c->item) > 1) city_buy(g, city);
}

int ai_pick_tech(const Game *g, int player)
{
    // How much each helps in war, for growth and for learning.
    static const uint8_t HELPS[TECHS][3] = {
        [K_POTTERY] = {0, 9, 4}, [K_BRONZE] = {6, 4, 2}, [K_ARCHERY] = {7, 1, 0}, [K_RIDING] = {9, 0, 0},
        [K_MASONRY] = {4, 6, 2}, [K_WRITING] = {0, 3, 9}, [K_CURRENCY] = {1, 7, 4}, [K_IRON] = {9, 2, 1},
        [K_PHILOSOPHY] = {0, 8, 7}, [K_MATHEMATICS] = {5, 9, 4}, [K_FEUDALISM] = {7, 1, 1}, [K_GUILDS] = {3, 9, 4},
        [K_CHIVALRY] = {8, 0, 0}, [K_LEARNING] = {1, 3, 9}, [K_BANKING] = {1, 6, 5}, [K_GUNPOWDER] = {9, 1, 3},
        [K_METALLURGY] = {8, 1, 3}, [K_TACTICS] = {8, 0, 0}, [K_INDUSTRY] = {0, 6, 12}};
    const Player_State *p = &g->players[player];
    const Nature *n = &NATURE[p->nature];
    int best = NO_TECH, best_score = -1;
    int war = n->war + (p->stance >= STANCE_PREPARE ? 4 : 0);
    for (int t = 0; t < TECHS; t++) {
        if (!tech_available(g, player, t)) continue;
        int worth = HELPS[t][0] * war + HELPS[t][1] * (n->expand + 3) + HELPS[t][2] * (n->science + 2);
        int score = worth * 100 / (tech_cost(g, t) + 60);
        if (score > best_score) { best_score = score; best = t; }
    }
    return best;
}

// --- Units ---

static bool walk(Game *g, int unit, PathField field)
{
    Point step;
    Unit *u = &g->units[unit];
    return path_next(g, unit, field, &step) && unit_move(g, unit, step.x - u->at.x, step.y - u->at.y);
}

static bool enemy_near(const Game *g, int player, Point at, int range)
{
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->active && at_war(g, player, u->owner) && u->type > U_SCOUT && far(u->at, at) <= range &&
            (g->tiles[u->at.y][u->at.x].visible >> player & 1)) return true;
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
    path_field(g, g->units[unit].owner, goals, count, 60, field);
    return walk(g, unit, field);
}

static bool wants_work(const Game *g, int player, int x, int y)
{
    const Tile *t = &g->tiles[y][x];
    return t->worked && !t->improved && g->cities[t->city].owner == player;
}

// Improves the nearest worked tile that needs it.
static bool work(Game *g, int unit)
{
    static PathField field;
    static Point goals[MAP_SIZE * MAP_SIZE];
    Unit *u = &g->units[unit];
    if (u->order == ORDER_IMPROVE || u->order == ORDER_ROAD || !u->moves) return false;
    if (enemy_near(g, u->owner, u->at, 3)) return go_home(g, unit);
    if (wants_work(g, u->owner, u->at.x, u->at.y) && unit_can_improve(g, unit)) {
        unit_order(g, unit, ORDER_IMPROVE);
        return false;
    }
    int count = 0;
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) {
            Point at = {x, y};
            if (wants_work(g, u->owner, x, y) && unit_civilian_at(g, at) < 0 && !enemy_near(g, u->owner, at, 2)) goals[count++] = at;
        }
    if (!count) return false;
    path_field(g, u->owner, goals, count, 40, field);
    return walk(g, unit, field);
}

void ai_worker(Game *g, int unit)
{
    for (int i = 0; i < UNIT_STEPS && work(g, unit); i++) {}
}

static bool settle(Game *g, int unit)
{
    static PathField field;
    const Unit *u = &g->units[unit];
    path_field(g, ai.player, &u->at, 1, 40, field);
    int best_score = -1000;
    Point best = u->at;
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) {
            int worth = ai.site[y][x];
            if (worth < 0 || field[y][x] == PATH_FAR || ai.danger[y][x]) continue;
            bool taken = false;
            for (int i = 0; i < ai.taken_count; i++) taken |= far(ai.taken[i], (Point){x, y}) < SITE_SPACING;
            for (int i = 0; i < g->city_count && !taken; i++) taken = far(g->cities[i].center, (Point){x, y}) < SITE_SPACING;
            int score = worth * 2 - field[y][x] * 3 - (worth < SITE_MIN ? 40 : 0);
            if (taken || score <= best_score) continue;
            best_score = score;
            best = (Point){x, y};
        }
    if (best_score == -1000) {                      // no room left: any legal spot will do
        if (unit_can_found(g, unit)) unit_found(g, unit);
        return false;
    }
    if (best.x == u->at.x && best.y == u->at.y) { unit_found(g, unit); return false; }
    path_field(g, ai.player, &best, 1, 60, field);
    bool moved = walk(g, unit, field);
    bool there = u->at.x == best.x && u->at.y == best.y;
    if (there) { unit_found(g, unit); return false; }
    if (!moved && ai.taken_count < MAX_CITIES) ai.taken[ai.taken_count++] = best;
    return moved && u->moves;
}

// Explorers split up: each leaves alone what another is closer to.
static bool someone_closer(const Game *g, int unit, Point at)
{
    int d = far(g->units[unit].at, at);
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (i == unit || !u->active || u->owner != ai.player || unit_is_civilian(u->type) || ai.post[i] != NO_CITY) continue;
        if (far(u->at, at) < d || (far(u->at, at) == d && i < unit)) return true;
    }
    return false;
}

static bool explore(Game *g, int unit)
{
    static PathField field;
    static Point goals[MAP_SIZE * MAP_SIZE];
    int count = 0;
    for (int y = 1; y < MAP_SIZE - 1; y++)
        for (int x = 1; x < MAP_SIZE - 1; x++) {
            Point at = {x, y};
            if (!knows(g, ai.player, at) || !path_open(g, ai.player, x, y)) continue;
            bool edge = false;
            for (int v = -2; v <= 2; v += 2) for (int u = -2; u <= 2; u += 2)
                edge |= map_inside(x + u, y + v) && !knows(g, ai.player, (Point){x + u, y + v});
            if (edge) goals[count++] = at;
        }
    int own = 0;
    for (int i = 0; i < count; i++) {
        if (someone_closer(g, unit, goals[i])) continue;
        Point t = goals[own]; goals[own++] = goals[i]; goals[i] = t;
    }
    if (own) count = own;                           // nothing of its own: help the others
    if (!count) return false;
    path_field(g, ai.player, goals, count, 80, field);
    return walk(g, unit, field);
}

void ai_scout(Game *g, int unit)
{
    ai.player = g->units[unit].owner;
    memset(ai.post, NO_CITY, sizeof ai.post);
    for (int i = 0; i < UNIT_STEPS && g->units[unit].moves && explore(g, unit); i++) {}
}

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
                int nerve = 45 + NATURE[g->players[ai.player].nature].war * 2;
                score = odds * prize - (100 - odds) * UNITS[u->type].cost * 100 / (nerve + 60);
            }
            if (score > best) { best = score; *out = at; }
        }
    return best > 0;
}

// Returns true while the unit may still do something this turn.
static bool fight(Game *g, int unit)
{
    Unit *u = &g->units[unit];
    Player_State *p = &g->players[ai.player];
    Point at;
    if (find_attack(g, unit, &at)) { combat_attack(g, unit, at); return false; }

    int cost = unit_upgrade_cost(g, unit);
    if (cost && p->gold >= cost + 30) { unit_upgrade(g, unit); return false; }

    const Tile *t = &g->tiles[u->at.y][u->at.x];
    bool home = t->density && mine(g, t->city);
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
        path_field(g, ai.player, &center, 1, 40, field);
        return walk(g, unit, field);
    }
    // At war with someone it cannot find: go and look.
    if (p->stance == STANCE_DEFEND && ai.threatened < 0 && p->target_city == NO_CITY) return explore(g, unit);
    if (p->stance == STANCE_ATTACK || p->stance == STANCE_DEFEND) {
        bool gathering = !p->marching && ai.route[u->at.y][u->at.x] <= 3;
        // Shooters stop at range rather than walking up to the walls.
        bool in_place = p->marching && UNITS[u->type].range > 1 && ai.route[u->at.y][u->at.x] <= 2;
        return !gathering && !in_place && walk(g, unit, ai.route);
    }
    if (!home) return go_home(g, unit);
    unit_order(g, unit, ORDER_FORTIFY);
    return false;
}

static bool run_unit(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!u->active || u->owner != ai.player || !u->moves) return false;
    if (u->type == U_SETTLER) return settle(g, unit);
    if (u->type == U_WORKER) return work(g, unit);
    if (u->type == U_SCOUT) return explore(g, unit);
    return fight(g, unit);
}

// --- One turn ---

void ai_start(Game *g, int player)
{
    (void)g;
    ai.player = player;
    ai.phase = AI_LOOK;
    ai.index = ai.steps = ai.taken_count = 0;
}

static void next_phase(void) { ai.phase++; ai.index = ai.steps = 0; }

bool ai_step(Game *g)
{
    switch ((AiPhase)ai.phase) {
    case AI_LOOK: look(g); assign_guards(g); next_phase(); return true;
    case AI_SITES:
        weigh_sites(g, ai.index);
        ai.index += SITE_ROWS;
        if (ai.index >= MAP_SIZE) next_phase();
        return true;
    case AI_PLAN: plan(g); next_phase(); return true;
    case AI_ROUTE: set_out(g); find_route(g); next_phase(); return true;
    case AI_CITIES:
        while (ai.index < g->city_count && !mine(g, ai.index)) ai.index++;
        if (ai.index >= g->city_count) { next_phase(); return true; }
        run_city(g, ai.index++);
        return true;
    case AI_UNITS:
        while (ai.index < g->unit_count && (!g->units[ai.index].active || g->units[ai.index].owner != ai.player)) ai.index++;
        if (ai.index >= g->unit_count) { next_phase(); return true; }
        if (!run_unit(g, ai.index) || ++ai.steps >= UNIT_STEPS) { ai.index++; ai.steps = 0; }
        return true;
    case AI_DONE: break;
    }
    return false;
}
