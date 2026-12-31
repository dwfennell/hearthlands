// How a rival thinks. Each turn it sizes up the world, picks a stance, then runs
// its cities and units one at a time. Every ai_step call does a little of that.
// It knows only what its own units and cities have seen, plus the standings that
// the human can also look up.
// Its parts are the files whose names start with ai_, and ai_parts.h is what they share.
#include "ai_parts.h"

#include "air.h"
#include "caravan.h"
#include "city.h"
#include "great.h"
#include "known.h"
#include "roads.h"

Ai ai;

// Three numbers that say how much a people cares for war, room and learning, and one
// habit that everybody can come to know it by. Tuned over many games to be about even.
Nature NATURE[PEOPLES] = {
    [ASHFOLK] = {5, 7, 10, RAIDS}, [TIDEWARDENS] = {3, 6, 3, TRADES}, [OAKHOLDERS] = {4, 8, 5, LEARNS},
    [STONEKIN] = {4, 7, 9, BUILDS}, [SUNFIELDERS] = {5, 9, 8, SPREADS}, [FROSTMERE] = {5, 8, 8, HOLDS},
    [REEDFOLK] = {3, 6, 5, GROWS}, [DUSKMARCH] = {6, 8, 7, WAITS},
};

#define SEA_PLANS 6
#define PATH_PIECE 600              // tiles of a search in one step

// A wonder if one is under way there, or else learning. Captured ones have to be brought home.
static bool do_great_things(Game *g, int unit)
{
    const Tile *t = &g->tiles[g->units[unit].at.y][g->units[unit].at.x];
    int item = t->density ? g->cities[t->city].item : ITEM_NONE;
    if (ITEM_IS_WONDER(item) && great_can(g, unit, GREAT_BUILD)) great_use(g, unit, GREAT_BUILD);
    else if (great_can(g, unit, GREAT_STUDY)) great_use(g, unit, GREAT_STUDY);
    else if (great_can(g, unit, GREAT_TRADE)) great_use(g, unit, GREAT_TRADE);
    else return ai_go_home(g, unit);
    return false;
}

// Out of the way of soldiers, and otherwise wherever it does the most good.
static bool run_caravan(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    Trip trip;
    if (ai_enemy_near(g, ai.player, u->at, 3)) return ai_go_home(g, unit);
    if (u->order == ORDER_TRADE || u->order == ORDER_SUPPLY) caravan_go(g, unit);
    else if (caravan_trips(g, unit, &trip, 1)) caravan_send(g, unit, trip.city, trip.help);
    return false;
}

// It strikes what is in reach, or else moves up to where the army is going, or has a look there.
static bool run_plane(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    const Player_State *p = &g->players[ai.player];
    Point at, front;
    if (u->damage >= PLANE_HURT) return false;
    if (ai_find_attack(g, unit, &at)) { air_fly(g, unit, at); return false; }
    if (p->target_city >= g->city_count || mine(g, p->target_city)) return false;
    front = g->cities[p->target_city].center;
    if (ai_needs_carrier(g) && (g->tiles[u->at.y][u->at.x].sea ? far(u->at, front) > UNITS[u->type].range : ai_board_carrier(g, unit))) return false;
    int best = -1, nearest = far(u->at, front);
    if (nearest <= UNITS[u->type].range) { if (air_trip(g, unit, front) == AIR_LOOK) air_fly(g, unit, front); return false; }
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
    if (unit_capacity(u->type)) return ai_run_galley(g, unit);
    if (unit_is_boat(u->type)) return ai_run_warship(g, unit);
    if (u->type == U_SETTLER) return ai_settle(g, unit);
    if (u->type == U_WORKER) return ai_work(g, unit);
    if (u->type == U_SCOUT) return ai_explore(g, unit);
    if (u->type == U_GREAT) return do_great_things(g, unit);
    if (u->type == U_CARAVAN) return run_caravan(g, unit);
    return ai_fight(g, unit);
}

// --- One turn ---

static bool in_round(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!u->active || u->owner != ai.player) return false;
    if (ai.round <= ROUND_MOVE) return (UNITS[u->type].range > 1) == (ai.round == ROUND_SHOOT);
    if (unit_capacity(u->type)) return ai.overseas && u->moves && unit_cargo_count(g, unit);     // a convoy in narrow waters
    return u->moves && ai_is_army(g, unit) && ai.route[u->at.y][u->at.x] != PATH_FAR;
}

static bool next_round(const Game *g)
{
    if (ai.round == ROUND_LAST || (ai.round == ROUND_MOVE && !g->players[ai.player].marching)) return false;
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
    ai.round = ROUND_BATTLE;
    ai.door_count = -1;
}

int ai_phase(void) { return ai.phase; }
static void next_phase(void) { ai.phase++; ai.index = ai.steps = 0; }

static bool one_step(Game *g)
{
    switch ((AiPhase)ai.phase) {
    case AI_LOOK: ai_look(g); ai_look_for_gathering(g); next_phase(); return true;
    case AI_LANDS: ai_look_at_lands(g); next_phase(); return true;
    case AI_GUARD: ai_assign_guards(g); next_phase(); return true;
    case AI_SITES:
        ai_weigh_sites(g, ai.index);
        ai.index += SITE_ROWS;
        if (ai.index >= map_size) next_phase();
        return true;
    case AI_PLAN: ai_plan(g); ai_weigh_foes(g); ai_save_for_arms(g); ai_list_idle_land(g, ai.player); next_phase(); return true;
    case AI_ROUTE:
        if (ai.seeking) {
            if (path_continue(PATH_PIECE, *ai.seeking)) ai.seeking = NULL;
            return true;
        }
        if (ai.index > (ai.boats ? SEA_PLANS : 0)) { next_phase(); return true; }
        if (!ai.index) { ai_set_out(g); ai_find_route(g); }
        else ai_plan_sea(g, ai.index - 1);
        ai.index++;
        return true;
    case AI_CITIES:
        while (ai.index < g->city_count && !mine(g, ai.index)) ai.index++;
        if (ai.index >= g->city_count) { ai_buy(g); next_phase(); return true; }
        city_set_tall(g, ai.index, ai_wants_tall(g, ai.index));
        ai_run_city(g, ai.index++);
        return true;
    case AI_ROADS: roads_plan(g, ai.player); next_phase(); return true;
    case AI_FORTS: ai_plan_forts(g); ai_list_idle_land(g, ai.player); ai_list_finds(g); ai_list_foes(g, ai.player); known_forget(); next_phase(); return true;
    case AI_UNITS:
        if (ai.round == ROUND_BATTLE) { if (!ai_fight_together(g)) next_round(g); return true; }
        while (ai.index < g->unit_count && !in_round(g, ai.index)) ai.index++;
        if (ai.index >= g->unit_count) { if (!next_round(g)) next_phase(); return true; }
        if (!ai.steps) ai_trail.unit = -1;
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
