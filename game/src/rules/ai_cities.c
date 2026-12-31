// What a rival's cities make, and how it spends its gold.
#include "ai_parts.h"

#include "air.h"
#include "caravan.h"
#include "city.h"
#include "league.h"
#include "space.h"

#define LATE_TURN 58                // from here on every people thinks of trade abroad
#define WIDE_ENOUGH 17              // tiles before a rival's city is told to build up
#define RAID_ARMY 11                // wish for soldiers in peace, until then
#define RIDERS 14
#define GROW_WORTH 10               // more for all that makes room for people
#define WAIT_ARMY 6                 // how much more it wants soldiers in peace
#define TALL_ENOUGH 12
#define SETTLERS 4                  // under way at once, at the least, where there is land for them
#define ROOM_MORE 2                 // than the cities that would fit well: some settle for less
#define HOLD_WALLS 11
#define FEW_CITIES 6                // enough for the builders, and more on a large map
#define FEW_CITIES_LARGE 10
#define GUNS 45                     // percent of its soldiers that shoot
#define GUNS_BUILDS 57              // the builders bring more engines to a siege
#define GUNS_RAIDS 20               // and the raiders would rather ride
#define GUNS_SHIFT 12               // more against a city that is held well, or fewer for one that is nearly open
#define KEEP_UP 158                 // how much more it wants soldiers when a neighbor has many more
static const int8_t AIM_ARMY[WAYS] = {[WAY_LAND] = 12, [WAY_CONQUEST] = 12, [WAY_SPACE] = 4, [WAY_LEAGUE] = 4};

// --- Answering the soldiers of others ---

#define FEW_SEEN 60                 // strength in sight that counts for half: one rider changes little
#define CATCH_GUNS 10               // how much more quick soldiers are worth when all it sees are guns in the open
// Whom it may have to fight: those at war with it, those gathering near its cities, and whoever it is about to attack.
static bool may_face(const Game *g, int other)
{
    const Player_State *p = &g->players[ai.player];
    return at_war(g, ai.player, other) || (other < MAX_PLAYERS && (p->wary >> other & 1 || (p->stance == STANCE_PREPARE && ai.eyed == other)));
}

// What it sees of them, weighed once a turn for every type of soldier it could answer with.
void ai_weigh_foes(const Game *g)
{
    int men[UNIT_TYPES] = {0}, attack = 0, defense = 0, guns = 0, all = 0, riders = 0;
    ai.foe_boats = ai.foe_planes = 0;
    for (int o = 0; o < SEATS; o++) {
        if (o == ai.player || !may_face(g, o)) continue;
        guns += ai.open_guns[o];
        for (int t = U_WARRIOR; t < UNIT_TYPES; t++) {
            if (unit_is_boat(t)) ai.foe_boats += ai.seen_men[o][t];
            else if (unit_is_plane(t)) ai.foe_planes += ai.seen_men[o][t];
            else men[t] += ai.seen_men[o][t];
        }
    }
    int kinds[UNIT_TYPES], count = 0;
    for (int t = 0; t < UNIT_TYPES; t++) {
        if (!men[t]) continue;
        kinds[count++] = t;
        all += men[t], attack += men[t] * UNITS[t].attack, defense += men[t] * UNITS[t].defense;
        if (combat_against(t, U_SPEARMAN)) riders += men[t] * UNITS[t].attack;
    }
    for (int u = 0; u < UNIT_TYPES; u++) {
        int held = 0, met = 0;
        for (int i = 0; i < count; i++) {
            int t = kinds[i];
            held += men[t] * UNITS[t].attack * combat_against(t, u);
            met += men[t] * UNITS[t].defense * combat_against(u, t);
        }
        ai.held_more[u] = held / (attack + FEW_SEEN);
        ai.met_more[u] = met / (defense + FEW_SEEN);
    }
    ai.catch_worth = CATCH_GUNS * guns / (all + 4);
    ai.rider_share = riders * 100 / (attack + FEW_SEEN);
}

// The best soldier this player can make: for holding, or for taking.
static int best_soldier(const Game *g, int city, bool attack, bool siege)
{
    int best = ITEM_NONE, best_score = 0;
    for (int u = U_WARRIOR; u < UNIT_TYPES; u++) {
        if (!unit_is_soldier(u) || !city_can_make(g, city, ITEM_UNIT(u))) continue;
        const UnitInfo *t = &UNITS[u];
        bool shoots = t->range > 1;
        if (siege != shoots) continue;
        int holds = t->defense, takes = t->attack;
        holds = holds * (100 + ai.held_more[u]) / 100, takes = takes * 100 / (100 + ai.met_more[u]);
        int power = attack ? takes * 3 + holds + (t->moves > 2 ? 3 + ai.catch_worth : 0) : holds * 3 + takes;
        if (habit(g, g->cities[city].owner, RAIDS) && attack && t->moves > 2) power += RIDERS;
        int score = power * 100 / (city_item_cost(g, city, ITEM_UNIT(u)) + 20);
        score = score * (40 + power) / 40;          // strong beats many
        if (score > best_score) { best_score = score; best = ITEM_UNIT(u); }
    }
    return best;
}

#define RIDERS_MANY 25              // percent of what it sees that rides, before an army takes spears along
#define ESCORT_ONE_IN 4             // of its soldiers
static bool spears_few(const Game *g, int player, int soldiers)
{
    int spears = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->active && u->owner == player && unit_is_soldier(u->type) && combat_against(U_HORSEMAN, u->type)) spears += unit_men(u);
    }
    return spears * ESCORT_ONE_IN < soldiers;
}

#define HARD_CITY 180               // the target's defense, in percent of what its best soldier attacks with
#define SOFT_CITY 80
// Percent of its soldiers that should shoot: more against a city that is held well, fewer for one that is nearly open.
static int guns_wanted(const Game *g, int player)
{
    const Player_State *p = &g->players[player];
    int share = habit(g, player, BUILDS) ? GUNS_BUILDS : habit(g, player, RAIDS) ? GUNS_RAIDS : GUNS;
    if (p->target_city == NO_CITY || p->stance != STANCE_ATTACK) return share;
    int best = 1, defense = center_defense(g, p->target_city);
    for (int u = U_WARRIOR; u < UNIT_TYPES; u++) if (unit_is_soldier(u) && UNITS[u].range < 2 && UNITS[u].attack > best && tech_known(g, player, UNITS[u].tech)) best = UNITS[u].attack;
    return share + (defense * 100 > best * HARD_CITY ? GUNS_SHIFT : defense * 100 < best * SOFT_CITY ? -GUNS_SHIFT : 0);
}

// --- Better arms ---

// Those who need them most: guards of a city that is in danger or uneasy, and an army that is about to march.
static bool arms_matter(const Game *g, int unit)
{
    const Player_State *p = &g->players[ai.player];
    const Unit *u = &g->units[unit];
    int post = ai.post[unit];
    if (post != NO_CITY) return ai.worry[post] || ai.danger[g->cities[post].center.y][g->cities[post].center.x] > 0;
    return ai_is_army(g, unit) && ((p->stance == STANCE_ATTACK && !p->marching) || p->stance == STANCE_PREPARE) && far(u->at, p->rally) <= NEAR;
}

// What that would cost, so that nobody else at home spends it first.
void ai_save_for_arms(const Game *g)
{
    ai.saving = 0;
    for (int i = 0; i < g->unit_count; i++)
        if (g->units[i].active && g->units[i].owner == ai.player && unit_is_soldier(g->units[i].type) && arms_matter(g, i)) ai.saving += unit_upgrade_cost(g, i);
    if (ai.saving > g->players[ai.player].gold) ai.saving = g->players[ai.player].gold;
}

// Better arms for a soldier at home. The others leave the gold to those who need it more.
bool ai_new_arms(Game *g, int unit)
{
    int cost = unit_upgrade_cost(g, unit), gold = g->players[ai.player].gold;
    if (!cost || gold < cost) return false;
    if (arms_matter(g, unit)) ai.saving = ai.saving > cost ? ai.saving - cost : 0;
    else if (gold < cost + ai.saving) return false;
    return unit_upgrade(g, unit);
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

int ai_galleys_making(const Game *g, int player)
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
bool ai_wants_tall(const Game *g, int city)
{
    const City *c = &g->cities[city];
    return c->tiles >= (habit(g, c->owner, BUILDS) ? TALL_ENOUGH : WIDE_ENOUGH) && (c->tall ? c->food > 0 : c->food > 2);
}

#define SHIP_WORTH 151              // more than anything but a guard for a city in danger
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

#define SEEN_PLANES 15              // more for guns against planes that it has seen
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
    case B_FLAK: return (planes_feared(g, c->owner) ? 50 + c->population : 8) + (ai.player == c->owner && ai.foe_planes ? SEEN_PLANES : 0);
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

#define WONDER_WORTH 72             // against the scores in ai_pick_item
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
#define FLEET_LEAST 2               // for a war, and enough for all soldiers who may leave
#define FLEET_MOST 4                // and one more for each two cities
#define ESCORTS 50                  // warships for each hundred galleys, and one more
// How many galleys it could use now.
static int galleys_wanted(const Game *g, const Player_State *p, int cities)
{
    bool sea_war = ai.overseas || (p->stance == STANCE_PREPARE && ai.eyed >= 0 && !ai_within_walking(g, ai.eyed));
    if (sea_war) {
        int best = tech_known(g, ai.player, UNITS[U_TRANSPORT].tech) ? TRANSPORT_ROOM : tech_known(g, ai.player, UNITS[U_GALLEON].tech) ? GALLEON_ROOM : GALLEY_ROOM;
        int boats = FLEET_LEAST + ai.travelers / best, most = cities / 2 + FLEET_MOST;
        return boats > most ? most > FLEET ? FLEET : most : boats > FLEET ? FLEET : boats;
    }
    return ai.far_sites || (g->world != WORLD_LAND && g->turn < 120);          // to settle, or to find someone
}

#define CARAVAN_HELP 41             // against the scores in ai_pick_item, when there is a wonder to help with
#define CARAVAN_TRADE 2             // for each ten gold it would bring
#define OFFICE_SCORE 144            // while it still needs offices for the Trade League
#define CARAVAN_LEAST 39            // gold; for less, a city has better things to do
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
    bool league = tech_known(g, ai.player, LEAGUE_TECH) || g->turn > LATE_TURN || aims(g, ai.player, WAY_LEAGUE);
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
    if (league && new_offices > others && league_offices(g, ai.player) + others < league_needed(g, ai.player) + 1 + league_needed(g, ai.player) / 4) return OFFICE_SCORE + (habit(g, ai.player, TRADES) ? 15 : 0) + (aims(g, ai.player, WAY_LEAGUE) ? 15 : 0);
    return others > player_cities(g, ai.player) / (habit(g, ai.player, TRADES) ? 2 : 4) || gold < CARAVAN_LEAST ? 0 : gold * CARAVAN_TRADE / 10 + (habit(g, ai.player, TRADES) ? 15 : 0);
}

#define FLEET_URGE 7                // how much more it wants them for each enemy boat in sight, up to four
// One more warship for each two enemy boats in sight, as far as its cities can bear.
static int fleet_answer(int cities)
{
    return ai.foe_boats / 2 > cities / 3 ? cities / 3 : ai.foe_boats / 2;
}

#define LEAST_WORTH 13              // below this, a city saves up instead
#define TEAMS 9                     // of workers, for each six cities
#define TEAMS_MOST 12
#define SPARE_GOLD 15               // kept when it buys something
#define IDLE_GOLD 127               // with this much and nothing left to build, a city makes soldiers
#define PLANE_CITIES 2              // cities for each plane, and one more
#define PLANE_WORTH 120
#define CARRIER_LEAST 2             // planes, before a carrier is worth it
#define CARRIERS_MOST 2
#define CARRIER_WORTH 94
#define IDLE_ARMY 100               // until there are so many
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
    if (workers < wanted && workers < TEAMS_MOST) OFFER(ITEM_UNIT(U_WORKER), workers ? 62 : 86);

    if (soldiers) {
        bool danger = ai.danger[c->center.y][c->center.x] > 0;
        int settlers = count_making(g, c->owner, ITEM_UNIT(U_SETTLER));
        int galleys = ai_galleys_making(g, c->owner), fleet = galleys_wanted(g, p, cities);
        for (int boat = U_GALLEY; boat < UNIT_TYPES && galleys < fleet && !danger; boat++) if (unit_capacity(boat)) OFFER(ITEM_UNIT(boat), galleys ? 88 : 84);
        int warships = count_making(g, c->owner, ITEM_UNIT(U_WAR_GALLEY)) + count_making(g, c->owner, ITEM_UNIT(U_FRIGATE)) + count_making(g, c->owner, ITEM_UNIT(U_IRONCLAD)) +
                       count_making(g, c->owner, ITEM_UNIT(U_DESTROYER)) + count_making(g, c->owner, ITEM_UNIT(U_BATTLESHIP));
        int urge = ai.foe_boats * FLEET_URGE > 20 ? 20 : ai.foe_boats * FLEET_URGE;
        if ((ai.overseas || ai.sea_foes) && warships < 1 + galleys * ESCORTS / 100 + fleet_answer(cities) && can_afford(g, c->owner)) {
            OFFER(ITEM_UNIT(U_WAR_GALLEY), 80 + urge);
            OFFER(ITEM_UNIT(U_FRIGATE), 82 + urge);
            OFFER(ITEM_UNIT(U_IRONCLAD), 84 + urge);
            OFFER(ITEM_UNIT(U_DESTROYER), 86 + urge);
            OFFER(ITEM_UNIT(U_BATTLESHIP), 88 + urge);
        }
        bool room = ai.sites || (ai.far_sites && galleys);
        if ((habit(g, c->owner, BUILDS) || habit(g, c->owner, GROWS)) && cities >= (map_size > MAP_SIZE ? FEW_CITIES_LARGE : FEW_CITIES)) room = false;
        int fit = ai.rooms + ROOM_MORE + (ai.far_sites && galleys ? SETTLERS : 0), most = SETTLERS + (ai.sites && g->world != WORLD_ISLANDS ? cities / 3 : 0);
        if (room && settlers < (fit < most ? fit : most) && c->population >= SETTLER_CITY_MIN - 1 && !danger)
            OFFER(ITEM_UNIT(U_SETTLER), 78 + n->expand * 2 + (p->aim == WAY_LAND ? 8 : 0) + (cities < 3 ? 15 : 0));
        if (g->turn < 40 && !count_making(g, c->owner, ITEM_UNIT(U_SCOUT))) OFFER(ITEM_UNIT(U_SCOUT), 45);
        if (!ai.guards[city]) OFFER(best_soldier(g, city, false, false), danger ? 140 : can_afford(g, c->owner) ? 70 : 20);
        else if (danger && ai.guards[city] < 3) OFFER(best_soldier(g, city, false, false), 105);
        else if ((ai.worry[city] || city_has(c, B_LAUNCH)) && ai.guards[city] < 3) OFFER(best_soldier(g, city, false, false), 92);
        if (!danger) OFFER(ITEM_UNIT(U_CARAVAN), caravan_worth(g, city));
        int count = soldier_count(g, c->owner), army = count - cities;
        int shooters = 0;
        for (int i = 0; i < g->unit_count; i++) {
            const Unit *u = &g->units[i];
            if (u->active && u->owner == c->owner && unit_is_soldier(u->type) && UNITS[u->type].range > 1) shooters += unit_men(u);
        }
        // Over the sea, those who stay behind as guards do not count.
        bool siege = shooters * 100 < (ai.overseas ? ai.travelers : count) * guns_wanted(g, c->owner);
        int push = p->stance == STANCE_ATTACK ? 74 + n->war : p->stance == STANCE_PREPARE ? 66 + n->war * 2 :
                   p->stance == STANCE_DEFEND ? 84 : 34 + n->war * 3 + (raids_early(g, c->owner) ? RAID_ARMY : 0);
        push -= army * (p->stance == STANCE_ATTACK || p->stance == STANCE_PREPARE ? 3 : 10);
        push += ai_riches(g, c->owner) + AIM_ARMY[p->aim];
        if (habit(g, c->owner, WAITS) && p->stance <= STANCE_PREPARE) push += WAIT_ARMY;
        if (ai.outarmed) push += KEEP_UP;
        if (!can_afford(g, c->owner)) push -= 60;
        int soldier = best_soldier(g, city, p->stance != STANCE_DEFEND, siege);
        if ((!siege || soldier == ITEM_NONE) && ai.rider_share >= RIDERS_MANY && spears_few(g, c->owner, count)) soldier = best_soldier(g, city, false, false);
        if (soldier == ITEM_NONE) soldier = best_soldier(g, city, true, false);
        OFFER(soldier, push);
        // Planes go with an army; alone they win nothing.
        int fighters = count_making(g, c->owner, ITEM_UNIT(U_FIGHTER)), planes = fighters + count_making(g, c->owner, ITEM_UNIT(U_BOMBER));
        if (p->stance >= STANCE_PREPARE && ai.guards[city] && planes < 1 + cities / PLANE_CITIES && can_afford(g, c->owner) && air_count(g, c->center) < CITY_PLANES)
            OFFER(ITEM_UNIT(planes_feared(g, c->owner) && (ai.foe_planes ? fighters * 3 <= planes * 2 : fighters * 2 <= planes) ? U_FIGHTER : U_BOMBER), PLANE_WORTH);
        int carriers = count_making(g, c->owner, ITEM_UNIT(U_CARRIER));
        if (planes >= CARRIER_LEAST && carriers * CARRIER_ROOM < planes && carriers < CARRIERS_MOST && can_afford(g, c->owner) && ai_needs_carrier(g)) OFFER(ITEM_UNIT(U_CARRIER), CARRIER_WORTH);
        if (best_score < LEAST_WORTH && soldier != ITEM_NONE && p->gold > IDLE_GOLD && count < IDLE_ARMY) return soldier;
    }
#undef OFFER
    return best_score >= LEAST_WORTH ? best : ITEM_WEALTH;
}

void ai_run_city(Game *g, int city)
{
    City *c = &g->cities[city];
    Player_State *p = &g->players[c->owner];
    bool danger = ai.danger[c->center.y][c->center.x] > 0;
    // Plans change when the enemy is at the gate.
    if (danger && !ai.guards[city] && !ITEM_IS_UNIT(c->item)) c->item = ITEM_NONE;
    if (c->item == ITEM_WEALTH) c->item = ITEM_NONE;        // think again each turn
    if (c->item == ITEM_NONE || !city_can_make(g, city, c->item)) c->item = ai_pick_item(g, city, true);
    int cost = city_buy_cost(g, city), spare = danger || (ai.worry[city] && habit(g, c->owner, TRADES)) ? 0 : SPARE_GOLD;
    if (!danger) spare += ai.saving;                        // for better arms, where they matter
    bool wanted = danger ? ITEM_IS_UNIT(c->item) : true;
    if (c->item == ITEM_UNIT(U_CARAVAN)) wanted = false;    // that would cost more than it brings
    if (cost && wanted && p->gold - cost >= spare && city_turns_to_make(g, city, c->item) > 1) city_buy(g, city);
}
