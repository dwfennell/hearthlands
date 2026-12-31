// Whom a rival fights, befriends, pays or asks for gold.
#include "ai_parts.h"

#include "city.h"
#include "league.h"
#include "space.h"
#include "ties.h"

#define LEAGUE_ALARM 40             // and whoever leads the Trade League
#define RAID_WISH 48
#define TRADE_PEACE 30
#define SPREAD_WISH 15
#define HOLD_PEACE 10
#define GRUDGE 50
#define GROW_PEACE 10
#define WAIT_PEACE 20
#define PREY_AT 150                 // percent of the other's strength
#define PREY_WISH 35

#define BORDER_TILES 8              // cities this close share a border
// The least distance between two players' cities, among those `a` knows about.
// shared: how many of the other's lie at the border, or NULL.
static int gap_between(const Game *g, int a, int b, int *shared)
{
    int best = map_size, count = 0;
    for (int j = 0; j < g->city_count; j++) {
        if (g->cities[j].owner != b || !knows(g, a, g->cities[j].center)) continue;
        int least = map_size;
        for (int i = 0; i < g->city_count; i++) {
            if (g->cities[i].owner != a) continue;
            int d = far(g->cities[i].center, g->cities[j].center);
            if (d < least) least = d;
        }
        count += least <= BORDER_TILES;
        if (least < best) best = least;
    }
    if (shared) *shared = count;
    return best;
}


bool ai_is_capital(const Game *g, int city) { return player_capital(g, g->cities[city].name / 16) == city; }

#define TOO_CLOSE 50                // to winning, for anyone to sell them peace or stay their friend
// How close someone is to winning, 0 to 100. Rivals gang up on the leader.
static int menace(const Game *g, int player)
{
    int share = g->players[player].land * 100 / (g->land ? g->land : 1), m = 0;
    int near = players_dominion(g) * 2 / 3;
    if (share > near) m = (share - near) * 5;
    if (space_city(g, player) >= 0) m += space_flying(g, player) ? 100 : 40;
    if (league_leads(g, player) || league_near(g, player)) m += LEAGUE_ALARM + g->players[player].league * (100 - LEAGUE_ALARM) / LEAGUE_TURNS;
    int held = player_capitals(g, player);
    if (held > 1) m += held * 100 / g->player_count - 25;
    return m > 100 ? 100 : m;
}

// A war shuts the offices of whoever leads the Trade League, even one without a fight.
static bool offices_to_shut(const Game *g, int player, int other)
{
    if (!league_near(g, other)) return false;
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == player && league_open(g, other, i)) return true;
    return false;
}

// Whoever has a launch site, or almost enough land, is about to win. The closer to that land, the more it matters.
#define LAND_ALARM_FROM 85          // percent of what it takes
int ai_race_alarm(const Game *g, int other)
{
    if (space_city(g, other) >= 0 || dominion_holds(g, other)) return SHIP_ALARM;
    int part = g->land ? g->players[other].land * 10000 / (g->land * players_dominion(g)) : 0;
    return part > LAND_ALARM_FROM ? SHIP_ALARM * (part - LAND_ALARM_FROM) / (100 - LAND_ALARM_FROM) : 0;
}

// Someone besides these two has one, which matters more than their quarrel.
static bool race_elsewhere(const Game *g, int player, int from)
{
    if (ai_race_alarm(g, from) || ai_race_alarm(g, player)) return false;
    for (int o = 0; o < g->player_count; o++) if (o != player && o != from && ai_race_alarm(g, o)) return true;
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

bool ai_can_sail(const Game *g)
{
    Point dock;
    if (!tech_known(g, ai.player, UNITS[U_GALLEY].tech) && !tech_known(g, ai.player, UNITS[U_GALLEON].tech)) return false;
    for (int i = 0; i < g->city_count; i++) if (mine(g, i) && city_dock(g, i, false, &dock)) return true;
    return false;
}

// Is any city of theirs on land it can walk to?
bool ai_within_walking(const Game *g, int other)
{
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == other && knows(g, ai.player, g->cities[i].center) && ai.home[region_at(g->cities[i].center)]) return true;
    return false;
}

// How far it goes for a war, in tiles: further for the greedy, and over the sea.
#define WAR_REACH (map_size * 3 / 8)
#define GREED_REACH (map_size * 5 / 8)
#define SEA_REACH (map_size * 3 / 4)
// Gold with nothing left to buy tempts a ruler to raise an army: 0 to 40.
#define RICH_FROM 250
int ai_riches(const Game *g, int player)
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

// How each plan changes the wish for war, how long it lasts, and the wish for soldiers.
static const int8_t AIM_WAR[WAYS] = {[WAY_LAND] = 20, [WAY_CONQUEST] = 25, [WAY_SPACE] = -15, [WAY_LEAGUE] = -30};
static const int8_t AIM_EAGER[WAYS] = {[WAY_LAND] = 10, [WAY_CONQUEST] = 20, [WAY_SPACE] = -15, [WAY_LEAGUE] = -30};
#define SEA_TEMPER 60               // percent of a people's temper that shows in wars over the sea
#define NO_WAR -1000                // not for any reason
#define BORDER_WISH 5               // for each city of theirs at the border
#define BORDER_MOST 5
#define ROOM_WISH 20                // once there is nowhere left to settle
// What it remembers for good. Its feelings fade; this does not.
static int old_scores(const Game *g, int player, int about)
{
    static const int8_t WISH[] = {[DEED_HELP] = -10, [DEED_WAR] = 5, [DEED_CITY] = 15, [DEED_LEFT] = 10};
    return WISH[ties_deed(g, player, about)];
}

// why: what weighs most in it, or NULL.
static int wish_for_war(const Game *g, int other, WarCause *why)
{
    int me = ai.player, mine_now = player_strength(g, me), theirs = player_strength(g, other) + 10, border;
    int gap = gap_between(g, me, other, &border);
    static const uint8_t GRACE[] = GRACE_TURNS;
    if (g->players[other].human && g->turn < GRACE[g->difficulty % 3]) return NO_WAR;
    int greed = ambition(g, me, other), feeling = ties_feeling(g, me, other), alarm = ai_race_alarm(g, other);
    if (feeling >= FRIENDLY_FROM) return NO_WAR;
    if (tech_known(g, me, LEAGUE_TECH) && league_offices(g, me) * 3 >= league_needed(g, me) * 2 && !alarm && g->players[me].league >= g->players[other].league) return NO_WAR;      // it wins in peace
    bool by_sea = !ai_within_walking(g, other), shut = offices_to_shut(g, me, other);
    if (shut) gap = 0;
    if (by_sea && !shut && !ai_can_sail(g)) return NO_WAR;
    if (gap > (by_sea ? SEA_REACH : greed ? GREED_REACH : WAR_REACH)) return NO_WAR;
    if (by_sea) gap = gap / 2;                      // ships are quick
    int ratio = mine_now * 100 / theirs;
    if (ratio > 250) ratio = 250;
    int fierce = nature_of(g, me)->war * 6;
    if (by_sea) fierce = (fierce * SEA_TEMPER + 30 * (100 - SEA_TEMPER)) / 100;
    int temper = 0;
    if (habit(g, me, RAIDS)) temper = raids_early(g, me) && !by_sea ? RAID_WISH : 0;                 // strike before anyone is ready
    if (habit(g, me, TRADES)) temper = -TRADE_PEACE;
    if (habit(g, me, SPREADS)) temper = ai.sites ? 0 : SPREAD_WISH;                          // no more room of its own
    if (habit(g, me, HOLDS)) temper = -HOLD_PEACE;
    if (habit(g, me, GROWS)) temper = -GROW_PEACE;
    if (habit(g, me, WAITS)) temper = ratio >= PREY_AT ? PREY_WISH : -WAIT_PEACE;                  // the ratio picks the weakest
    if (!league_near(g, other)) temper += AIM_WAR[g->players[me].aim];       // its own plans can wait
    int parts[CAUSES] = {
        [CAUSE_BORDER] = (border < BORDER_MOST ? border : BORDER_MOST) * BORDER_WISH, [CAUSE_ROOM] = ai.sites ? 0 : ROOM_WISH,
        [CAUSE_GRUDGE] = old_scores(g, me, other) - feeling * FEELING_WISH, [CAUSE_WEAK] = (ratio - 100) / 3,
        [CAUSE_FEAR] = menace(g, other) + alarm, [CAUSE_CAPITALS] = greed};
    int wish = (feeling < COOL_BELOW ? restless(g, me) : 0) + temper + fierce + ai_riches(g, me) - gap;
    WarCause most = CAUSE_BORDER;
    for (int i = CAUSE_BORDER; i < CAUSES; i++) {
        wish += parts[i];
        if (parts[i] > parts[most]) most = i;
    }
    if (why) *why = shut ? CAUSE_FEAR : most;
    return wish;
}

// Wars over the sea take longer to get going.
#define VAIN 30
#define MAKE_UP 60                  // how much readier for peace while someone else builds a ship
#define SEA_TIRED 75                 // percent, where 200 is as on land
// How much more it would rather fight on than have peace; below 0 it wants peace.
#define KEEP_SHUT 100               // no peace with someone it would let win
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
    if (!league_near(g, from)) eager += AIM_EAGER[p->aim % WAYS];
    // Peace would open the offices again that win it the League.
    if (league_near(g, from) && !league_near(g, player))
        for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == player && league_office(g, from, i)) return KEEP_SHUT;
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
    if (menace(g, from) >= TOO_CLOSE || ai_race_alarm(g, from)) return PEACE_NEVER;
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
    ai_look_at_lands(g);
    if (gap_between(g, player, against, NULL) >= map_size || (!ai_within_walking(g, against) && !ai_can_sail(g))) return JOIN_FAR;
    int both = player_strength(g, player) + player_strength(g, from);
    if (both * 100 < (player_strength(g, against) + 10) * JOIN_READY) return JOIN_WEAK;
    if (ties_allied(g, player, from)) return JOIN_YES;
    return wish_for_war(g, against, NULL) + ties_feeling(g, player, from) * FEELING_WISH >= JOIN_WISH ? JOIN_YES : JOIN_NO;
}

// The least defense among the cities of theirs that it knows.
static int weakest_city(const Game *g, int other)
{
    int weakest = 1000;
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == other && knows(g, ai.player, g->cities[i].center)) {
            int d = center_defense(g, i);
            if (d < weakest) weakest = d;
        }
    return weakest;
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
#define KEEP_UP_FROM 95             // percent of the neighbor's strength
static void compare_armies(const Game *g)
{
    int me = ai.player, mine_now = player_strength(g, me);
    ai.outarmed = false;
    for (int o = 0; o < g->player_count; o++)
        if (o != me && g->players[o].alive && g->players[me].relation[o] != UNMET && gap_between(g, me, o, NULL) <= WAR_REACH)
            ai.outarmed |= mine_now * 100 < player_strength(g, o) * KEEP_UP_FROM;
}

// A ship has to be stopped, whatever other wars there are.
#define STOP_READY 60               // percent of the builder's strength that is enough
static void join_the_race(Game *g)
{
    int me = ai.player;
    WarCause why;
    for (int o = 0; o < g->player_count; o++) if (o != me && g->players[o].alive && at_war(g, me, o) && ai_race_alarm(g, o)) return;
    for (int o = 0; o < g->player_count; o++)
        if (g->players[o].alive && war_allowed(g, me, o) && (ai_race_alarm(g, o) || offices_to_shut(g, me, o)) && wish_for_war(g, o, &why) >= 60) { war_declare(g, me, o, why); return; }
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
        if (!trusts(g, me, ally, COOL_BELOW) || (league_near(g, ally) && !league_near(g, me))) ties_ally_end(g, me, ally);        // nobody helps another to win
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
    if (!g->players[target].human || habit(g, ai.player, RAIDS) || p->patience || ai_race_alarm(g, target) || offices_to_shut(g, ai.player, target)) return false;
    if (!ties_demand_price(g, target)) return false;
    ties_demand(g, ai.player, target);
    return true;
}

void ai_talk(Game *g)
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
    WarCause why = CAUSE_NONE, cause;
    for (int i = 0; i < g->unit_count; i++) if (ai_is_army(g, i)) army += UNITS[g->units[i].type].attack * unit_men(&g->units[i]);
    for (int o = 0; o < g->player_count; o++) {
        if (!g->players[o].alive || !war_allowed(g, me, o)) continue;
        int wish = wish_for_war(g, o, &cause);
        wish += easy_prey(g, o, army);
        if (wish > most) { most = wish; target = o; why = cause; }
    }
    if (target < 0 || most < 40) return;
    p->stance = STANCE_PREPARE;
    ai.eyed = target;
    int ready = player_strength(g, me) * 100 / (player_strength(g, target) + 10);
    int enough = g->world == WORLD_ISLANDS || (g->world == WORLD_CONTINENTS && !ai_within_walking(g, target)) ? SEA_READY : 110;
    if (habit(g, me, RAIDS)) enough -= 25;
    if (habit(g, me, WAITS)) enough = PREY_AT;
    if (g->players[target].human && p->patience) enough += STRONG_ENOUGH;
    if (ai_race_alarm(g, target)) enough = STOP_READY;
    if (offices_to_shut(g, me, target)) enough = 0;
    if (most >= ASK_WISH && ready >= ASK_READY && ask_for_gold(g, target)) return;
    if (enough && !ai_race_alarm(g, target) && !ai_within_walking(g, target) && army < weakest_city(g, target) * FIRST_WAVE) return;     // the first wave is not there yet
    if (most < 60 || ready < enough || player_strength(g, me) < (habit(g, me, RAIDS) ? 25 : 40)) return;
    war_declare(g, me, target, why);
}
