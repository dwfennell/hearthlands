// What a rival is after this turn: a government, a target, and how the army gets there.
#include "ai_parts.h"

#include <string.h>
#include "aim.h"
#include "city.h"
#include "government.h"

#define RAID_NEED 51
#define OVERRUN 15                  // times a city's defense near it, and the army stays home
#define CAPITAL_PRIZE 17            // how much more a capital is worth attacking

#define AT_IT 20                    // how much more a city is worth attacking where most of the army is already,
#define AT_IT_REACH 5
#define AT_IT_FULL 3                // that is, so many times its defense
static int army_at(const Game *g, int city)
{
    int near = 0, full = (center_defense(g, city) + 1) * AT_IT_FULL;
    for (int i = 0; i < g->unit_count; i++) if (ai_is_army(g, i) && far(g->units[i].at, g->cities[city].center) <= AT_IT_REACH) near += UNITS[g->units[i].type].attack * unit_men(&g->units[i]);
    return near > full ? AT_IT : near * AT_IT / full;
}

// The enemy city that is worth the most for the least trouble.
static int choose_target(const Game *g)
{
    int best = NO_CITY, best_score = -1000;
    bool sail = ai_can_sail(g);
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
                    + (ai_is_capital(g, i) ? aims(g, ai.player, WAY_CONQUEST) ? CAPITAL_PRIZE * 2 : CAPITAL_PRIZE : 0) + (aims(g, ai.player, WAY_LAND) ? c->tiles / 4 : 0) + (city_has(c, B_LAUNCH) ? SHIP_ALARM : 0) + army_at(g, i);
        if (i == g->players[ai.player].target_city && g->players[ai.player].marching > MARCH_LONG) score -= 40;       // try another
        if (score > best_score) { best_score = score; best = i; }
    }
    return best;
}

bool ai_is_army(const Game *g, int unit)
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

void ai_plan(Game *g)
{
    Player_State *p = &g->players[ai.player];
    int cities = player_cities(g, ai.player);
    aim_think(g, ai.player);
    p->stance = ai.sites && cities < 4 + nature_of(g, ai.player)->expand ? STANCE_EXPAND : STANCE_BUILD;
    ai_talk(g);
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
    int most = 0, base = 0, there = target == NO_CITY ? 0 : region_at(g->cities[target].center), afloat = 0, walkers = 0;
    static int force[256];
    memset(force, 0, sizeof force);
    ai.travelers = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        ai.travelers += u->active && u->owner == ai.player && unit_is_soldier(u->type) && ai.post[i] == NO_CITY;
        if (ai_is_army(g, i)) {
            force[region_at(u->at)] += UNITS[u->type].attack * unit_men(u);
            if (region_at(u->at) == there && UNITS[u->type].range < 2) walkers += UNITS[u->type].attack * unit_men(u);     // only they can take a city
        }
        else if (u->active && u->owner == ai.player && unit_is_soldier(u->type) && unit_aboard(g, i)) afloat += UNITS[u->type].attack * unit_men(u);
    }
    for (int j = 0; j < g->city_count; j++) {
        int r = region_at(g->cities[j].center);
        Point dock;
        if (mine(g, j) && (r != there || !ai.boats) && force[r] >= most && city_dock(g, j, false, &dock)) { most = force[r] + 1; base = r; }
    }
    // A foothold beside the target does not end the crossing while the army is still elsewhere.
    ai.overseas = target != NO_CITY && (!ai.home[there] || (ai.boats && base && most - 1 + afloat > 0 && (walkers < center_defense(g, target) || most - 1 + afloat > force[there])));
    if (target != NO_CITY) {
        int nearest = map_size;
        for (int j = 0; j < g->city_count; j++) {
            Point c = g->cities[j].center, dock;
            int d = far(c, g->cities[target].center);
            bool fit = ai.overseas ? region_at(c) == base && city_dock(g, j, false, &dock) : region_at(c) == region_at(g->cities[target].center);
            if (mine(g, j) && fit && d < nearest) { nearest = d; p->rally = g->cities[j].center; }
        }
    }
    // Before a war over the sea, the army and its boats meet on the shore that is nearest.
    ai.muster = !war && ai.wary < 0 && ai.threatened < 0 && ai.boats && base && ai.eyed >= 0 && p->stance == STANCE_PREPARE && !ai_within_walking(g, ai.eyed);
    if (ai.muster) {
        int nearest = map_size;
        for (int j = 0; j < g->city_count; j++) {
            Point c = g->cities[j].center, dock;
            if (!mine(g, j) || region_at(c) != base || !city_dock(g, j, false, &dock)) continue;
            for (int i = 0; i < g->city_count; i++) {
                Point o = g->cities[i].center;
                if (g->cities[i].owner == ai.eyed && knows(g, ai.player, o) && far(c, o) < nearest) { nearest = far(c, o); p->rally = c; }
            }
        }
        ai.muster = nearest < map_size;
    }
    if (!war && ai.wary >= 0) p->rally = g->cities[ai.wary].center;
    p->focus = p->gold > 200 ? FOCUS_SCIENCE :             // plenty saved: learn with it
               p->gold < 25 || p->gold_rate < 0 ? FOCUS_GOLD :
               nature_of(g, ai.player)->science >= 6 && p->gold > 60 ? FOCUS_SCIENCE : FOCUS_BALANCED;
    if (p->researching == NO_TECH) p->researching = ai_pick_tech(g, ai.player);
    choose_government(g);
}

#define MARCH_WITH 150              // percent of a city's defense that it gathers before it goes
#define FRONT_REACH 9
#define FRONT_ENOUGH 62
// The strength of those who stand before the target.
static int at_the_gates(const Game *g)
{
    Point t = g->cities[g->players[ai.player].target_city].center;
    int front = 0;
    for (int i = 0; i < g->unit_count; i++)
        if (ai_is_army(g, i) && far(g->units[i].at, t) <= FRONT_REACH && region_at(g->units[i].at) == region_at(t)) front += UNITS[g->units[i].type].attack * unit_men(&g->units[i]) * (HEALTH - g->units[i].damage / 2) / HEALTH;
    return front;
}

#define WAIT_FOR 7                  // tiles from the shore: no boat waits for those further away
// An army that goes by sea sets out once it is aboard, or the boats are full.
static void set_sail(Game *g)
{
    ai.to_come = 0;
    Player_State *p = &g->players[ai.player];
    int aboard = 0, sailing = 0, landed = 0, room = 0, boats = 0, there = region_at(g->cities[p->target_city].center);
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner != ai.player) continue;
        if (unit_capacity(u->type)) { int count = unit_cargo_count(g, i); boats++; room += unit_capacity(u->type) - count; sailing += ai_sails(u) && count; }
        if (!unit_is_soldier(u->type)) continue;
        int strength = UNITS[u->type].attack * unit_men(u) * (HEALTH - u->damage / 2) / HEALTH;
        if (unit_aboard(g, i)) aboard += strength;
        else if (region_at(u->at) == there) landed += strength;
        else if (ai_is_army(g, i) && u->damage < 5 && ai.home[region_at(u->at)] && region_at(u->at) == region_at(p->rally) && far(u->at, p->rally) <= WAIT_FOR) ai.to_come++;
    }
    int need = center_defense(g, p->target_city) * FIRST_WAVE;
    if (need < 24) need = 24;
    if (p->marching && !landed && !sailing) p->marching = 0;        // that wave is gone: the next one gathers first
    if (!p->marching && aboard && (aboard >= need || (boats && !room))) p->marching = 1;
    ai.last_boat = !ai.to_come && aboard + landed >= need;
    ai.charge = landed && at_the_gates(g) * 100 >= center_defense(g, p->target_city) * MARCH_WITH / 100 * FRONT_ENOUGH;
}

#define FIELD_REACH 4               // tiles around the target where its soldiers count
#define FIELD_TWICE 200             // percent of those in front that are too many for them,
#define FIELD_ALL 67                // when they are also this much of the whole army
// Too few came through to a target with an army around it: back to the rally point, and together next time.
static bool outnumbered(const Game *g, int front, int total)
{
    Point goal = g->cities[g->players[ai.player].target_city].center;
    int field = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->active && at_war(g, ai.player, u->owner) && unit_is_soldier(u->type) && far(u->at, goal) && far(u->at, goal) <= FIELD_REACH && sees(g, u->at) && !unit_aboard(g, i))
            field += UNITS[u->type].attack * unit_men(u) * (HEALTH - u->damage / 2) / HEALTH;
    }
    return field * 100 > front * FIELD_TWICE && field * 100 > total * FIELD_ALL;
}

// Hold until enough of the army has gathered, then go together.
bool ai_raiding(const Game *g) { return habit(g, ai.player, RAIDS); }

void ai_set_out(Game *g)
{
    ai.charge = false;
    Player_State *p = &g->players[ai.player];
    if (ai.overseas) { set_sail(g); return; }
    int gathered = 0, total = 0;
    for (int i = 0; i < g->unit_count; i++) {
        if (!ai_is_army(g, i)) continue;
        int strength = UNITS[g->units[i].type].attack * unit_men(&g->units[i]) * (HEALTH - g->units[i].damage / 2) / HEALTH;
        total += strength;
        if (far(g->units[i].at, p->rally) <= NEAR) gathered += strength;
    }
    int need = p->target_city == NO_CITY ? 0 : center_defense(g, p->target_city) * MARCH_WITH / 100;
    if (ai_raiding(g)) need = need * RAID_NEED / 100;
    if (need < 12) need = 12;
    if (p->target_city == NO_CITY) { p->marching = 0; return; }
    // It counts the turns it has been on the way, to know when to give up.
    if (p->marching) p->marching = total * 3 < need || p->marching > MARCH_LONG + 10 ? 0 : p->marching + 1;
    else if (gathered >= need || (!gentle(g) && ai_ahead(g, p->target_city))) p->marching = 1;
    // Those in front wait for the others, just out of reach.
    int front = at_the_gates(g);
    ai.charge = p->marching && front * 100 >= need * FRONT_ENOUGH;
    if (p->marching > 2 && !ai.charge && front && outnumbered(g, front, total)) p->marching = 0;
}

void ai_find_route(Game *g)
{
    Player_State *p = &g->players[ai.player];
    Point goal = p->rally;
    if (p->stance == STANCE_DEFEND && ai.threatened >= 0) goal = g->cities[ai.threatened].center;
    else if (p->stance == STANCE_ATTACK && (p->marching || ai.overseas)) goal = g->cities[p->target_city].center;
    static Point houses[MAP_MAX * MAP_MAX];
    int count = 0;
    if (p->stance == STANCE_ATTACK && p->marching && !ai.overseas && ai_raiding(g) && !ai.charge) {
        // The edge of the town burns while its soldiers sit in the middle.
        const City *c = &g->cities[p->target_city];
        for (int y = c->low.y; y <= c->high.y; y++) for (int x = c->low.x; x <= c->high.x; x++) {
            Point at = {x, y};
            if (g->tiles[y][x].density && g->tiles[y][x].city == p->target_city && far(at, c->center) > 1 && unit_soldier_at(g, at) < 0) houses[count++] = at;
        }
    }
    if (!count) houses[count++] = goal;
    ai_seek(g, false, houses, count, 120, &ai.route);
}

#define QUIET 8                     // tiles without a stranger's city
// In a war, cities that nobody is near can do without a guard: the army needs everyone.
static bool quiet_city(const Game *g, int city)
{
    Point c = g->cities[city].center;
    if (gentle(g) || g->players[ai.player].stance != STANCE_ATTACK || ai.danger[c.y][c.x] || ai.worry[city] || city_has(&g->cities[city], B_LAUNCH)) return false;
    for (int i = 0; i < g->city_count; i++) if (!mine(g, i) && knows(g, ai.player, g->cities[i].center) && far(g->cities[i].center, c) <= QUIET) return false;
    return true;
}

// One guard for each city near strangers, more where there is danger.
void ai_assign_guards(const Game *g)
{
    memset(ai.post, NO_CITY, sizeof ai.post);
    memset(ai.guards, 0, sizeof ai.guards);
    for (int round = 0; round < 3; round++)
        for (int i = 0; i < g->city_count; i++) {
            Point c = g->cities[i].center;
            if (mine(g, i) && !round && quiet_city(g, i)) { ai.guards[i]++; continue; }        // so that it does not ask for one
            if (!mine(g, i) || (round == 2 && !city_has(&g->cities[i], B_LAUNCH) && ai.worry[i] <= center_defense(g, i) * 2)) continue;
            if (round && !ai.worry[i] && !city_has(&g->cities[i], B_LAUNCH) && ai.danger[c.y][c.x] <= (ai_is_capital(g, i) ? 0 : center_defense(g, i))) continue;      // two for a capital in danger
            int best = NO_UNIT, best_score = -1000;
            for (int n = 0; n < g->unit_count; n++) {
                const Unit *u = &g->units[n];
                if (!ai_is_army(g, n) || UNITS[u->type].range > 1) continue;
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
