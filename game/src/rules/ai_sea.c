// Crossing the sea: which boats go where, who rides, and what warships do.
#include "ai_parts.h"
#include "air.h"

#include <string.h>
#include "known.h"

// Somebody who needs a boat: settlers with no room left at home, an army whose
// target is over the sea, and soldiers left behind on foreign land.
bool ai_wants_ride(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!u->active || u->owner != ai.player || unit_aboard(g, unit)) return false;
    int here = region_at(u->at);
    if (u->type == U_SETTLER) return ai.far_sites && !ai.region_sites[here];
    if (!ai_is_army(g, unit) || u->damage >= 5) return false;
    bool attacking = g->players[ai.player].stance == STANCE_ATTACK && ai.overseas;
    if (attacking) return here != region_at(g->cities[g->players[ai.player].target_city].center);
    return !ai.home[here] && g->players[ai.player].stance != STANCE_ATTACK;
}

#define LANDING_RANGE 8             // moves from the target when going ashore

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

static bool open_ground(const Game *g, Point p) { return !g->tiles[p.y][p.x].density && unit_soldier_at(g, p) < 0 && path_open(g, ai.player, p.x, p.y); }
static bool own_street(const Game *g, Point p) { const Tile *t = &g->tiles[p.y][p.x]; return t->density && mine(g, t->city); }
static bool free_street(const Game *g, Point p) { return own_street(g, p) && unit_soldier_at(g, p) < 0; }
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

static Point passengers[MAX_UNITS];
static int passenger_count;
static void list_passengers(const Game *g)
{
    passenger_count = 0;
    for (int i = 0; i < g->unit_count; i++)
        if (g->units[i].active && g->units[i].owner == ai.player && ai_wants_ride(g, i)) passengers[passenger_count++] = g->units[i].at;
}

static bool lone_passenger(const Game *g, Point p)
{
    (void)g;
    for (int i = 0; i < passenger_count; i++) if (far(passengers[i], p) <= 2 && region_at(passengers[i]) == region_at(p)) return true;
    return false;
}

#define BOATLOAD 3                  // soldiers worth a crossing, once the first wave has gone
#define WAITS_NEAR 6                // tiles from the rally point where a boat waits for the army
// The fields for boats and passengers, one in each step.
void ai_plan_sea(const Game *g, int part)
{
    static Point goals[MAP_MAX * MAP_MAX];
    const Player_State *p = &g->players[ai.player];
    bool war = p->stance == STANCE_ATTACK && ai.overseas;
    int count = 0;
    switch (part) {
    case 0:                                         // on foot, to where the army embarks
        if (war || ai.muster) ai_seek(g, false, &p->rally, 1, 120, &ai.gather);
        else memset(ai.gather, PATH_FAR, sizeof ai.gather);
        break;
    case 1:                                         // on foot, to a galley that waits
        // Boats that wait with someone aboard fill up first.
        for (int empty = 0, room = 0; empty < 2 && (!war || !room || room < ai.to_come); empty++)
            for (int i = 0; i < g->unit_count; i++) {
                const Unit *u = &g->units[i];
                if (!u->active || u->owner != ai.player || !unit_capacity(u->type) || ai_sails(u)) continue;
                int aboard = unit_cargo_count(g, i), left = unit_capacity(u->type) - aboard;
                if (!left || (aboard > 0) == empty) continue;
                goals[count++] = u->at;
                if (far(u->at, p->rally) <= WAITS_NEAR) room += left;
            }
        ai_seek(g, false, goals, count, 60, &ai.board);
        break;
    case 2:                                         // home, where there is room to get off
        count = waters_off(g, free_street, goals);
        if (!count) count = waters_off(g, own_street, goals);
        ai_seek_at_sea(g, goals, count, &ai.dock);
        break;
    case 3:                                         // to whoever waits for a galley
        list_passengers(g);
        count = war || !passenger_count ? 0 : waters_off(g, lone_passenger, goals);
        if (war || (ai.muster && !count)) count = waters_off(g, near_rally, goals);
        ai_seek_at_sea(g, goals, count, &ai.pickup);
        break;
    case 4:                                         // to the enemy's shore
        if (war) count = waters_off(g, near_target, goals);
        if (war && !count) count = waters_off(g, on_target_land, goals);
        ai_seek_at_sea(g, goals, count, &ai.landing);
        break;
    case 5:                                         // to new land
        if (ai.far_sites) count = waters_off(g, near_far_site, goals);
        if (ai.far_sites && !count) count = waters_off(g, on_far_land, goals);
        ai_seek_at_sea(g, goals, count, &ai.shore);
        break;
    }
}

static bool beside_home(const Game *g, Point p)
{
    for (int y = p.y - 1; y <= p.y + 1; y++)
        for (int x = p.x - 1; x <= p.x + 1; x++)
            if (map_inside(x, y) && ai.home[region_at((Point){x, y})] && unit_soldier_at(g, (Point){x, y}) < 0 && path_open(g, ai.player, x, y)) return true;
    return false;
}

// Goes to a waiting galley and gets on.
bool ai_ride(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!ai.boats) return false;
    if (ai_walk(g, unit, ai.board)) return true;
    return u->type != U_SETTLER && ai.gather[u->at.y][u->at.x] > 3 * PATH_MOVE && ai_walk(g, unit, ai.gather);
}

#define COVER_WORTH 8               // percent of cover that make up for half a move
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
                int score = settling ? ai.site[y][x] - ai.danger[y][x] : ai.overseas && ai.route[y][x] != PATH_FAR ? 100 - ai.route[y][x] + combat_cover(&g->tiles[y][x]) / COVER_WORTH : ai.home[region_at(at)];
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
bool ai_go_look(Game *g, int unit, Point *goals, int count, int reach, bool split)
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
    return ai_walk(g, unit, field);
}

bool ai_explore_sea(Game *g, int unit)
{
    static Point goals[MAP_MAX * MAP_MAX];
    int count = 0, edges;
    const Point *edge = known_edge(g, g->units[unit].owner, &edges);
    for (int i = 0; i < edges; i++) if (g->tiles[edge[i].y][edge[i].x].sea) goals[count++] = edge[i];
    return ai_go_look(g, unit, goals, count, 120, false);
}

#define LANDING_FAR 13              // moves from the target that will do when the best places are taken
// Is there land beside this water that an army could march from?
static bool shore_will_do(const Game *g, Point p)
{
    for (int y = p.y - 1; y <= p.y + 1; y++)
        for (int x = p.x - 1; x <= p.x + 1; x++)
            if (map_inside(x, y) && !g->tiles[y][x].sea && ai.route[y][x] <= LANDING_FAR * PATH_MOVE && open_ground(g, (Point){x, y})) return true;
    return false;
}

// Nearer to the goal, or around whoever lies in the way. To drift from side to side wastes the turn.
static bool sail(Game *g, int unit, PathField field)
{
    const Unit *u = &g->units[unit];
    Point at = u->at, step;
    if (path_next(g, unit, field, &step) && field[step.y][step.x] < field[at.y][at.x]) return unit_move(g, unit, step.x - at.x, step.y - at.y);
    ai_walk_around(g, unit, field);
    return u->at.x != at.x || u->at.y != at.y;
}

// Fetch, carry, put ashore; with nobody to carry, look around.
bool ai_run_galley(Game *g, int unit)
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
        if (sail(g, unit, ai.pickup)) return true;
        if (ai.pickup[u->at.y][u->at.x] != PATH_FAR) return false;
        return ai_explore_sea(g, unit) || ai_walk(g, unit, ai.dock);
    }
    if (settling && !ai.far_sites) settling = false;                    // somebody else got there first
    if (!ai_sails(u)) {
        bool full = count == unit_capacity(u->type);
        if (war && !settling && !full && !(p->marching && (count >= BOATLOAD || ai.last_boat))) return false;
        if (war && !settling && !p->marching) return false;
        u->order = ORDER_GOTO;
    }
    uint8_t (*way)[MAP_MAX] = settling ? ai.shore : war ? ai.landing : ai.dock;
    if (way[u->at.y][u->at.x] && sail(g, unit, way)) return u->moves;
    // The best places are taken: in a war another will do after a while, and at home any shore.
    bool other = settling ? false : war ? ai.round >= ROUND_AGAIN && shore_will_do(g, u->at) : beside_home(g, u->at);
    if (way[u->at.y][u->at.x] > 1 && !other) return false;
    if (unload(g, unit, settling)) return false;
    u->order = ORDER_NONE;
    return u->moves;                                // out of the way of the next boat
}

#define CARRIER_HURT 4              // with this much damage it goes home
#define CARRIER_STANDS 6            // tiles from the town that its planes strike
#define STAND_OFF 2                 // moves that warships stay away from the landing, which is for the others
static bool stand_off(Game *g, int unit, PathField field)
{
    const Unit *u = &g->units[unit];
    int here = field[u->at.y][u->at.x], most = here;
    if (here > STAND_OFF * PATH_MOVE) return sail(g, unit, field);
    // Guns go on along the shore until they reach the town.
    Point town = g->cities[g->players[ai.player].target_city].center, close = u->at;
    if (UNITS[u->type].range > 1) {
        if (far(u->at, town) <= UNITS[u->type].range) return false;
        for (int y = u->at.y - 1; y <= u->at.y + 1; y++)
            for (int x = u->at.x - 1; x <= u->at.x + 1; x++) {
                Point at = {x, y};
                if (map_inside(x, y) && far(at, town) < far(close, town) && (field[y][x] || far(at, town) <= UNITS[u->type].range) && unit_can_step(g, unit, at)) close = at;
            }
        if (far(close, town) < far(u->at, town)) return unit_move(g, unit, close.x - u->at.x, close.y - u->at.y) && u->moves;
    }
    if (here == STAND_OFF * PATH_MOVE) return false;
    Point out = u->at;
    for (int y = u->at.y - 1; y <= u->at.y + 1; y++)
        for (int x = u->at.x - 1; x <= u->at.x + 1; x++)
            if (map_inside(x, y) && field[y][x] != PATH_FAR && field[y][x] > most && unit_can_step(g, unit, (Point){x, y})) most = field[y][x], out = (Point){x, y};
    return most > here && unit_move(g, unit, out.x - u->at.x, out.y - u->at.y);
}

bool ai_needs_carrier(const Game *g)
{
    const Player_State *p = &g->players[ai.player];
    if (p->stance != STANCE_ATTACK || p->target_city >= g->city_count) return false;
    // Also once the army is ashore: it still wants its planes.
    if (!ai.overseas && ai.home[region_at(g->cities[p->target_city].center)]) return false;
    for (int i = 0; i < g->city_count; i++) if (mine(g, i) && far(g->cities[i].center, g->cities[p->target_city].center) <= AIR_REACH) return false;
    return true;
}

bool ai_board_carrier(Game *g, int plane)
{
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner != ai.player || u->type != U_CARRIER || u->damage >= CARRIER_HURT || air_trip(g, plane, u->at) != AIR_LAND) continue;
        air_fly(g, plane, u->at);
        return true;
    }
    return false;
}

// It waits for planes where the army goes on board, and sails with the fleet until they can reach the town.
static bool run_carrier(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    const Player_State *p = &g->players[ai.player];
    if (u->damage >= CARRIER_HURT || !ai_needs_carrier(g)) return ai_walk(g, unit, ai.dock);
    if (!unit_cargo_count(g, unit)) return ai_walk(g, unit, ai.pickup);
    if (!p->marching || far(u->at, g->cities[p->target_city].center) <= CARRIER_STANDS) return false;
    return sail(g, unit, ai.landing);
}

// With nothing else to do in a war, guns go and shell the nearest town on a shore.
#define RAID_FAR 56
#define RAID_SPOTS 4                // places to shoot from that it looks at, for each town
typedef enum { RAID_NONE, RAID_THERE, RAID_SAILED } Raid;
static Raid raid_coast(Game *g, int unit, PathField field)
{
    static Point goals[MAX_CITIES * RAID_SPOTS];
    const Unit *u = &g->units[unit];
    int reach = UNITS[u->type].range, count = 0;
    for (int i = 0; i < g->city_count; i++) {
        Point c = g->cities[i].center;
        if (!at_war(g, ai.player, g->cities[i].owner) || !knows(g, ai.player, c)) continue;
        if (g->cities[i].damage >= HEALTH - 1 && unit_soldier_at(g, c) < 0) continue;       // guns can do no more there
        if (far(u->at, c) <= reach) return RAID_THERE;
        int left = RAID_SPOTS;
        for (int y = c.y - reach; y <= c.y + reach; y++)
            for (int x = c.x - reach; x <= c.x + reach && left; x++)
                if (map_inside(x, y) && g->tiles[y][x].sea && unit_soldier_at(g, (Point){x, y}) < 0) goals[count++] = (Point){x, y}, left--;
    }
    if (!count) return RAID_NONE;
    path_for(g, unit, goals, count, RAID_FAR, field);
    return ai_walk(g, unit, field) ? RAID_SAILED : RAID_NONE;
}

bool ai_run_warship(Game *g, int unit)
{
    if (g->units[unit].type == U_CARRIER) return run_carrier(g, unit);
    static PathField field;
    static Point goals[MAX_UNITS];
    const Unit *u = &g->units[unit];
    Point at;
    if (ai_find_attack(g, unit, &at)) { combat_attack(g, unit, at); return false; }
    int cost = unit_upgrade_cost(g, unit);
    if (cost && g->players[ai.player].gold >= cost + 30) { unit_upgrade(g, unit); return false; }
    if (u->damage >= 4) return ai_walk(g, unit, ai.dock);
    int count = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *o = &g->units[i];
        if (o->active && unit_is_boat(o->type) && at_war(g, ai.player, o->owner) && sees(g, o->at)) goals[count++] = o->at;
    }
    if (count) {
        path_for(g, unit, goals, count, 20, field);
        if (ai_walk(g, unit, field)) return true;
    }
    if (g->players[ai.player].marching && ai.overseas) return stand_off(g, unit, ai.landing);
    Raid raid = UNITS[u->type].range > 1 ? raid_coast(g, unit, field) : RAID_NONE;
    if (raid) return raid == RAID_SAILED;
    return ai_walk(g, unit, ai.dock);
}
