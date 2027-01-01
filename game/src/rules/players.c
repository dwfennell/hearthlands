#include <stdlib.h>
#include "players.h"
#include "map.h"

#include <string.h>
#include "city.h"
#include "government.h"
#include "great.h"
#include "league.h"
#include "rules.h"
#include "space.h"
#include "ties.h"
#include "units.h"

const UnitInfo UNITS[] = UNIT_TABLE;
const OwnUnit OWN_UNIT[PEOPLES] = OWN_UNIT_TABLE;
const BuildingInfo BUILDINGS[] = BUILDING_TABLE;
const OwnBuilding OWN_BUILDING[] = OWN_BUILDING_TABLE;
const BuildingInfo WONDERS_OF_THE_WORLD[] = WONDER_TABLE;
const BuildingInfo SHIP[] = SHIP_TABLE;
const TechInfo TECHNOLOGIES[] = TECH_TABLE;
const TraitInfo TRAIT[TRAITS] = TRAIT_TABLE;
const PeopleInfo PEOPLE[PEOPLES] = PEOPLE_TABLE;

int players_dominion(const Game *g)
{
    static const uint8_t PERCENT[WORLDS][2] = DOMINION_TABLE;
    return PERCENT[g->world % WORLDS][g->size > MAP_SIZE];
}

bool dominion_holds(const Game *g, int player)
{
    return g->player_count > 1 && g->land && g->players[player].alive && g->players[player].land * 100 >= g->land * players_dominion(g);
}

int dominion_turns(const Game *g, int player) { return DOMINION_TURNS + 1 - g->players[player].holds; }

void dominion_take_turn(Game *g)
{
    for (int p = 0; p < g->player_count; p++) if (dominion_holds(g, p) && dominion_turns(g, p) > 0) g->players[p].holds++;
}

static int counted_for(const Game *g, int x, int y)
{
    int city = map_inside(x, y) ? g->tiles[y][x].city : NO_CITY;
    return city == NO_CITY ? NOBODY : g->cities[city].owner;
}

// The water beside the houses of one people alone, once they sail.
static int waters_of(const Game *g, int x, int y)
{
    int owner = NOBODY;
    for (int v = -1; v <= 1; v++)
        for (int u = -1; u <= 1; u++) {
            if (!map_inside(x + u, y + v) || !g->tiles[y + v][x + u].density) continue;
            int who = g->cities[g->tiles[y + v][x + u].city].owner;
            if (owner != NOBODY && owner != who) return NOBODY;
            owner = who;
        }
    return owner != NOBODY && tech_known(g, owner, PORT_TECH) ? owner : NOBODY;
}

int land_holder(const Game *g, int x, int y)
{
    if (map_inside(x, y) && g->tiles[y][x].sea) return waters_of(g, x, y);
    int own = counted_for(g, x, y);
    if (own != NOBODY || !map_buildable(g, x, y)) return own;
    const int beside[] = {counted_for(g, x + 1, y), counted_for(g, x - 1, y), counted_for(g, x, y + 1), counted_for(g, x, y - 1)};
    for (int i = 0; i < 2; i++) {
        int same = 0;
        for (int k = 0; k < 4; k++) same += beside[k] == beside[i];
        if (beside[i] != NOBODY && same >= 3) return beside[i];
    }
    return NOBODY;
}

bool at_war(const Game *g, int a, int b)
{
    if (a == WILD || b == WILD) return a != b && a != NOBODY && b != NOBODY;
    return a != b && a < MAX_PLAYERS && b < MAX_PLAYERS && g->players[a].relation[b] == WAR;
}

// When full, the oldest event makes room.
void event_add(Game *g, Event e)
{
    if (g->event_count == MAX_EVENTS) {
        memmove(g->events, g->events + 1, sizeof g->events - sizeof g->events[0]);
        g->event_count--;
    }
    g->events[g->event_count++] = e;
}

// --- Learning ---

#define FIRST_TECHS 32
_Static_assert(TECHS <= FIRST_TECHS * 2, "a technology with no place in the save");

bool tech_known(const Game *g, int player, int tech)
{
    const Player_State *p = &g->players[player];
    return tech >= TECHS || ((tech < FIRST_TECHS ? p->techs >> tech : p->late_techs >> (tech - FIRST_TECHS)) & 1);
}

void tech_learn(Game *g, int player, int tech)
{
    if (tech < FIRST_TECHS) g->players[player].techs |= 1u << tech;
    else g->players[player].late_techs |= 1u << (tech - FIRST_TECHS);
}

int tech_count(const Game *g, int player) { return __builtin_popcount(g->players[player].techs) + __builtin_popcount(g->players[player].late_techs); }

bool tech_available(const Game *g, int player, int tech)
{
    if (tech >= TECHS || tech_known(g, player, tech)) return false;
    const TechInfo *t = &TECHNOLOGIES[tech];
    return tech_known(g, player, t->needs[0]) && tech_known(g, player, t->needs[1]);
}

int tech_age(const Game *g, int player)
{
    static const uint8_t OPENS[AGES - 1] = AGE_TABLE;
    int age = 0;
    while (age < AGES - 1 && tech_known(g, player, OPENS[age])) age++;
    return age;
}

int tech_cost(const Game *g, int tech) 
{
    (void)g;
    int cost = TECHNOLOGIES[tech].cost;
    return cost * (TECH_FIRST + cost * TECH_SLOPE / 100) / 100;
}

int tech_progress(const Game *g, int player)
{
    const Player_State *p = &g->players[player];
    if (p->researching >= TECHS) return 0;
    int done = p->science * 100 / tech_cost(g, p->researching);
    return done < 0 ? 0 : done > 100 ? 100 : done;
}

int tech_turns(const Game *g, int player, int tech)
{
    const Player_State *p = &g->players[player];
    int left = tech_cost(g, tech) - p->science, wait = government_unrest_turns(g, player);
    if (left <= 0) return 1 + wait;
    return p->science_rate > 0 ? (left + p->science_rate - 1) / p->science_rate + wait : -1;
}

Prize tech_prize(const Game *g, int tech)
{
    static const Prize PRIZES[TECHS] = PRIZE_TABLE;
    for (int i = 0; i < MAX_PLAYERS; i++) if (tech_known(g, i, tech)) return (Prize){0};
    return PRIZES[tech];
}

// A unit with nowhere to stand is worth its price in gold.
static void give_prize(Game *g, int player, Prize prize)
{
    Player_State *p = &g->players[player];
    if (prize.kind == PRIZE_SCIENCE) p->science += prize.amount;
    if (prize.kind == PRIZE_GOLD) p->gold += prize.amount;
    if (prize.kind != PRIZE_UNIT) return;
    int city = player_capital(g, player);
    if (city < 0 || !city_send_out(g, city, prize.amount)) p->gold += prize.amount == U_GREAT ? great_amount(g, GREAT_TRADE) : unit_info(g, player, prize.amount)->cost;
}

static void learn(Game *g, int player)
{
    Player_State *p = &g->players[player];
    if (p->researching >= TECHS || p->science < tech_cost(g, p->researching)) return;
    p->science -= tech_cost(g, p->researching);
    int tech = p->researching;
    Prize prize = tech_prize(g, tech);
    tech_learn(g, player, tech);
    event_add(g, (Event){.kind = EVENT_TECH, .who = player, .other = NOBODY, .what = tech});
    p->researching = NO_TECH;
    if (!prize.kind) return;
    give_prize(g, player, prize);
    event_add(g, (Event){.kind = EVENT_FIRST, .who = player, .other = NOBODY, .what = tech});
}

// --- Treaties ---

static void set_relation(Game *g, int a, int b, Relation r)
{
    g->players[a].relation[b] = g->players[b].relation[a] = r;
    g->players[a].since[b] = g->players[b].since[a] = 0;
    g->players[a].offers &= ~(1 << b);
    g->players[b].offers &= ~(1 << a);
    g->players[a].offers &= ~(16 << b);
    g->players[b].offers &= ~(16 << a);
}

void players_meet(Game *g, int a, int b)
{
    if (a == b || a >= MAX_PLAYERS || b >= MAX_PLAYERS || g->players[a].relation[b] != UNMET) return;
    set_relation(g, a, b, PEACE);
    event_add(g, (Event){.kind = EVENT_MET, .who = a, .other = b});
}

bool border_closed(const Game *g, int owner, int visitor)
{
    return owner != visitor && owner < g->player_count && visitor < g->player_count && g->players[owner].relation[visitor] == PEACE &&
           tech_known(g, owner, BORDER_TECH) && !ties_welcome(g, owner, visitor);
}

bool war_allowed(const Game *g, int a, int b)
{
    return a != b && g->players[a].relation[b] == PEACE && g->players[a].since[b] >= TRUCE_TURNS && !ties_allied(g, a, b);
}

void war_declare(Game *g, int a, int b, WarCause why)
{
    if (!war_allowed(g, a, b)) return;
    set_relation(g, a, b, WAR);
    ties_warm(g, b, a, -WAR_GRUDGE);
    ties_remember(g, b, a, DEED_WAR);
    for (int o = 0; o < g->player_count; o++) if (o != a && at_war(g, o, b)) ties_remember(g, o, a, DEED_HELP);
    event_add(g, (Event){.kind = EVENT_WAR, .who = a, .other = b, .what = why});
    // A rival stands by its ally. A person decides for themselves.
    int ally = ties_ally(g, b);
    if (ally < 0) return;
    ties_warm(g, ally, a, -WAR_GRUDGE);
    if (g->players[ally].human || !war_allowed(g, ally, a)) return;
    set_relation(g, ally, a, WAR);
    event_add(g, (Event){.kind = EVENT_WAR, .who = ally, .other = a, .extra = 1});
}

// Soldiers inside a city, or anyone on land, that they may no longer enter walk out to the nearest free land.
void units_leave_shut_land(Game *g)
{
    static uint8_t land[MAP_MAX][MAP_MAX];              // which piece each tile is of, looked up when someone first has to walk out
    bool looked = false;
    for (int i = 0; i < g->unit_count; i++) {
        Unit *u = &g->units[i];
        const Tile *here = &g->tiles[u->at.y][u->at.x];
        bool boat = unit_is_boat(u->type);
        if (!u->active || here->sea != boat || unit_is_plane(u->type)) continue;
        int owner = here->density ? g->cities[here->city].owner : u->owner;
        bool shut = unit_shut_out(g, i, u->at);
        if (!shut && (owner == u->owner || at_war(g, owner, u->owner))) continue;
        Point out = u->at;
        // Rings around it, until one has room: first on the same land, then anywhere.
        if (!boat && !looked) map_regions(g, true, land), looked = true;
        for (int d = 1; d < 2 * map_size && out.x == u->at.x && out.y == u->at.y; d++) {
            bool near = d < map_size;
            int r = near ? d : d - map_size + 1;
            for (int y = u->at.y - r; y <= u->at.y + r; y++)
                for (int x = u->at.x - r; x <= u->at.x + r; x += abs(y - u->at.y) == r ? 1 : 2 * r) {
                    Point to = {x, y};
                    if ((out.x != u->at.x || out.y != u->at.y) || !map_inside(x, y) || (near && !boat && land[y][x] != land[u->at.y][u->at.x]) || g->tiles[y][x].density || (boat ? !g->tiles[y][x].sea : !unit_move_cost(g, to)) || unit_at(g, to) >= 0 || unit_shut_out(g, i, to)) continue;
                    out = to;
                }
        }
        if (out.x == u->at.x && out.y == u->at.y) continue;                 // no room in the world
        if (shut) event_add(g, (Event){.kind = EVENT_SHUT_OUT, .who = land_holder(g, u->at.x, u->at.y), .other = u->owner, .what = u->type, .from = u->at, .at = out});
        for (int c = unit_cargo(g, i, -1), next; c >= 0; c = next) {
            next = unit_cargo(g, i, c);
            unit_place(g, c, out);
        }
        unit_place(g, i, out);
        u->order = ORDER_NONE;
    }
}

void peace_make(Game *g, int a, int b)
{
    if (!at_war(g, a, b)) return;
    set_relation(g, a, b, PEACE);
    units_leave_shut_land(g);
    event_add(g, (Event){.kind = EVENT_PEACE, .who = a, .other = b});
}

void peace_buy(Game *g, int buyer, int seller, int gold)
{
    if (!at_war(g, buyer, seller) || gold < 0 || g->players[buyer].gold < gold) return;
    int most = INT16_MAX - g->players[seller].gold;
    g->players[buyer].gold -= gold;
    g->players[seller].gold += gold < most ? gold : most;
    peace_make(g, buyer, seller);
}

// --- Peoples ---

int player_trait(const Game *g, int player, int trait)
{
    int people = g->players[player].people;
    if (!people || people > PEOPLES) return 0;
    const uint8_t *has = PEOPLE[people - 1].traits;
    return has[0] == trait || has[1] == trait ? TRAIT[trait].amount : 0;
}

// --- Wonders ---

_Static_assert(WONDERS <= WONDERS_ROOM + LATE_WONDERS, "a wonder with no place in the save");

int wonder_city(const Game *g, int wonder)
{
    return (wonder < WONDERS_ROOM ? g->wonders[wonder] : g->late_wonders[wonder - WONDERS_ROOM]) - 1;
}

void wonder_place(Game *g, int wonder, int city)
{
    if (wonder < WONDERS_ROOM) g->wonders[wonder] = 1 + city;
    else g->late_wonders[wonder - WONDERS_ROOM] = 1 + city;
}

int wonder_holder(const Game *g, int wonder)
{
    int city = wonder_city(g, wonder);
    return city >= 0 ? g->cities[city].owner : NOBODY;
}

bool wonder_here(const Game *g, int city, int wonder) { return wonder_city(g, wonder) == city; }

bool wonder_in(const Game *g, int city)
{
    for (int w = 0; w < WONDERS; w++) if (wonder_here(g, city, w)) return true;
    return false;
}

// In the streets of a city: the first is the oldest tile but the center, and so on. With too few, the center.
Point city_street(const Game *g, int city, int nth)
{
    const City *c = &g->cities[city];
    Point at = c->center;
    for (int last = 0; nth >= 0; nth--) {
        int oldest = 0x10000;
        for (int y = c->low.y; y <= c->high.y; y++)
            for (int x = c->low.x; x <= c->high.x; x++) {
                const Tile *t = &g->tiles[y][x];
                if (!t->density || t->city != city || t->claimed <= last || t->claimed >= oldest || (x == c->center.x && y == c->center.y)) continue;
                oldest = t->claimed;
                at = (Point){x, y};
            }
        if (oldest == 0x10000) return c->center;
        last = oldest;
    }
    return at;
}

bool wonder_spot(const Game *g, int wonder, Point *out)
{
    int city = wonder_city(g, wonder), before = 0;
    if (city < 0) return false;
    for (int w = 0; w < wonder; w++) before += wonder_here(g, city, w);
    *out = city_street(g, city, before);
    return true;
}

// --- Money ---

static int upkeep(const Game *g, int player)
{
    int soldiers = 0, cities = 0, total = 0;
    for (int i = 0; i < g->city_count; i++) {
        if (g->cities[i].owner != player) continue;
        cities++;
        for (int b = 0; b < BUILDING_TYPES; b++)
            if (city_has(&g->cities[i], b)) total += building_info(g, player, b)->upkeep;
    }
    for (int i = 0; i < g->unit_count; i++)
        if (g->units[i].active && g->units[i].owner == player && !unit_is_civilian(g->units[i].type)) soldiers += unit_men(&g->units[i]);
    int extra = soldiers - government_free_units(g, player) * cities;
    return total + (extra > 0 ? extra : 0);
}

// With no soldiers left to let go, the cheapest building that costs upkeep is sold.
static void sell_one(Game *g, int player)
{
    int city = -1, sold = 0;
    for (int i = 0; i < g->city_count; i++)
        for (int b = 0; b < BUILDING_TYPES && g->cities[i].owner == player; b++) {
            if (!city_has(&g->cities[i], b) || !building_info(g, player, b)->upkeep) continue;
            if (city < 0 || building_info(g, player, b)->cost < building_info(g, player, sold)->cost) { city = i; sold = b; }
        }
    if (city < 0) return;
    city_lose(&g->cities[city], sold);
    event_add(g, (Event){.kind = EVENT_BROKE, .who = player, .other = NOBODY, .what = sold, .extra = 1, .foe = city, .at = g->cities[city].center});
}

// Lets the least useful soldier go when the money runs out.
static void disband_one(Game *g, int player)
{
    int worst = -1;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner != player || unit_is_civilian(u->type) || unit_cargo_count(g, i)) continue;
        if (worst < 0 || unit_of(g, u)->cost * unit_men(u) < unit_of(g, &g->units[worst])->cost * unit_men(&g->units[worst])) worst = i;
    }
    if (worst < 0) { sell_one(g, player); return; }
    unit_remove(g, worst);
    event_add(g, (Event){.kind = EVENT_BROKE, .who = player, .other = NOBODY, .what = g->units[worst].type, .at = g->units[worst].at});
}

void player_count_income(Game *g, int player)
{
    static const uint8_t SHARE[] = GOLD_SHARE;
    Player_State *p = &g->players[player];
    int gold = 0, science = 0;
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (c->owner != player) continue;
        int kept = c->trade * SHARE[p->focus], learned = c->trade * (100 - SHARE[p->focus]);
        gold += kept * (100 + (city_has(c, B_MARKET) ? MARKET_PERCENT + building_more(g, player, B_MARKET) : 0) + (city_has(c, B_BANK) ? BANK_PERCENT : 0) +
                        (city_has(c, B_EXCHANGE) ? EXCHANGE_PERCENT : 0)) / 100;
        science += learned * (100 + (city_has(c, B_LIBRARY) ? LIBRARY_PERCENT + building_more(g, player, B_LIBRARY) : 0) + (city_has(c, B_TEMPLE) ? building_more(g, player, B_TEMPLE) : 0) +
                              (city_has(c, B_UNIVERSITY) ? UNIVERSITY_PERCENT : 0) + (city_has(c, B_LAB) ? LAB_PERCENT : 0)) / 100;
    }
    gold = gold * (100 + (wonder_holder(g, W_BAZAAR) == player ? BAZAAR_PERCENT : 0) + government_percent(g, player, EFFECT_GOLD)) / 100;
    science = science * (100 + (wonder_holder(g, W_LIBRARY) == player ? GREAT_LIBRARY_PERCENT : 0) + government_percent(g, player, EFFECT_SCIENCE)) / 100;
    p->gold_rate = gold / 100 * (100 + player_trait(g, player, MERCHANT)) / 100 - upkeep(g, player) + league_income(g, player);
    p->science_rate = (science + 50) / 100 * (100 + player_trait(g, player, SCHOLARLY)) / 100;
}

void player_take_turn(Game *g, int player)
{
    Player_State *p = &g->players[player];
    player_count_income(g, player);
    int total = p->gold + p->gold_rate;
    if (total < 0) { disband_one(g, player); total = 0; }
    p->gold = total > 9999 ? 9999 : total;
    // Work done with no goal is kept, up to a point.
    int stored = p->science + (government_unrest(g, player) ? 0 : p->science_rate), most = p->researching == NO_TECH ? 200 : 30000;
    p->science = stored > most && stored > p->science ? (p->science > most ? p->science : most) : stored;
    learn(g, player);
    government_take_turn(g, player);
    space_take_turn(g, player);
    league_take_turn(g, player);
    if (p->patience) p->patience--;
    ties_fade(g, player);
    for (int i = 0; i < MAX_PLAYERS; i++) if (p->since[i] < 255) p->since[i]++;
}

// --- Standing ---

int player_cities(const Game *g, int player)
{
    int n = 0;
    for (int i = 0; i < g->city_count; i++) n += g->cities[i].owner == player;
    return n;
}

int player_capital(const Game *g, int player)
{
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].name / 16 == player) return i;     // names tell who founded it
    return -1;
}

int player_capitals(const Game *g, int player)
{
    int n = 0;
    for (int p = 0; p < g->player_count; p++) {
        int capital = player_capital(g, p);
        n += capital >= 0 && g->cities[capital].owner == player;
    }
    return n;
}

int player_strength(const Game *g, int player)
{
    int total = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner != player || !unit_is_soldier(u->type)) continue;
        total += (unit_of(g, u)->attack + unit_of(g, u)->defense) * unit_men(u) * (HEALTH - u->damage / 2);
    }
    return total / HEALTH;
}

int good_tech(int good)
{
    static const uint8_t TECH[GOODS] = GOOD_TECHS;
    return TECH[good];
}

int good_seen(const Game *g, int player, const Tile *t)
{
    int good = t->late ? GOOD_LATE + t->late - 1 : t->good;
    return good && tech_known(g, player, good_tech(good)) ? good : GOOD_NONE;
}

bool player_holds(const Game *g, int player, int good) { return g->players[player].goods >> good & 1; }

void players_count_land(Game *g)
{
    int people[MAX_PLAYERS] = {0};
    for (int i = 0; i < g->player_count; i++) g->players[i].land = g->players[i].goods = 0;
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            int city = g->tiles[y][x].city;
            if (city != NO_CITY) {
                g->players[g->cities[city].owner].land++;
                g->players[g->cities[city].owner].goods |= 1 << good_seen(g, g->cities[city].owner, &g->tiles[y][x]);
            } else if (g->tiles[y][x].fort && (g->tiles[y][x].good || g->tiles[y][x].late)) {
                int soldier = unit_soldier_at(g, (Point){x, y});
                if (soldier >= 0) g->players[g->units[soldier].owner].goods |= 1 << good_seen(g, g->units[soldier].owner, &g->tiles[y][x]);
            }
        }
    for (int i = 0; i < g->city_count; i++) people[g->cities[i].owner] += g->cities[i].population;
    for (int i = 0; i < g->player_count; i++)
        g->players[i].score = people[i] * 2 + g->players[i].land + tech_count(g, i) * TECH_SCORE;
}

void players_check_alive(Game *g)
{
    for (int p = 0; p < g->player_count; p++) {
        if (!g->players[p].alive || player_cities(g, p)) continue;
        bool settlers = false;
        for (int i = 0; i < g->unit_count; i++)
            settlers |= g->units[i].active && g->units[i].owner == p && g->units[i].type == U_SETTLER;
        if (settlers) continue;
        g->players[p].alive = 0;
        g->players[p].moved = 0;                // one last look
        for (int i = 0; i < g->unit_count; i++) if (g->units[i].owner == p) g->units[i].active = false;
        event_add(g, (Event){.kind = EVENT_DESTROYED, .who = p, .other = NOBODY});
    }
}

static void win(Game *g, int player, WinKind kind)
{
    if (g->win_kind != WIN_NONE) return;
    g->winner = player;
    g->win_kind = kind;
}

void players_check_win(Game *g)
{
    if (g->win_kind != WIN_NONE) return;
    bool alone = g->player_count < 2;
    int alive = 0, last = 0, best = -1;
    for (int p = 0; p < g->player_count; p++) {
        if (!g->players[p].alive) continue;
        alive++;
        last = p;
        if (best < 0 || g->players[p].score > g->players[best].score) best = p;
    }
    for (int p = 0; p < g->player_count; p++) if (g->players[p].alive && space_arrived(g, p)) win(g, p, WIN_SPACE);
    for (int p = 0; p < g->player_count; p++) if (g->players[p].alive && !league_turns(g, p)) win(g, p, WIN_LEAGUE);
    if (alive == 1 && !alone) win(g, last, WIN_CONQUEST);
    // Every capital, your own included. One not founded yet still counts.
    int capitals = 0;
    for (int p = 0; p < g->player_count; p++) capitals += g->players[p].alive || player_capital(g, p) >= 0;
    for (int p = 0; p < g->player_count && !alone; p++)
        if (g->players[p].alive && player_capitals(g, p) == capitals) win(g, p, WIN_CONQUEST);
    for (int p = 0; p < g->player_count && !alone; p++)
        if (g->players[p].alive && !dominion_turns(g, p)) win(g, p, WIN_DOMINION);
    if (g->turn >= LAST_TURN && best >= 0) win(g, best, WIN_SCORE);
}
