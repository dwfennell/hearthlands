// Walking, forts and workers.
#include "ai_parts.h"

#include <string.h>
#include "city.h"
#include "roads.h"
#include "wild.h"

bool ai_walk(Game *g, int unit, PathField field) { return unit_walk(g, unit, field); }

// Where workers and settlers are going this turn, so that only their first step has to be planned.
Trail ai_trail = {.unit = -1};

bool ai_set_out_for(Game *g, int unit, const Point *goals, int count, int limit)
{
    ai_trail.unit = unit;
    path_for(g, unit, goals, count, limit, ai_trail.field);
    if (ai_walk(g, unit, ai_trail.field)) return true;
    ai_trail.unit = -1;
    return false;
}

bool ai_go_on(Game *g, int unit)
{
    if (ai_trail.unit == unit && ai_walk(g, unit, ai_trail.field)) return true;
    ai_trail.unit = -1;
    return false;
}

// Someone stands in the way: a step to the side, if the way goes on from there.
void ai_walk_around(Game *g, int unit, PathField field)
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
int16_t ai_foes[MAX_UNITS];
int ai_foe_count;

void ai_list_foes(const Game *g, int player)
{
    ai_foe_count = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->active && at_war(g, player, u->owner) && unit_is_soldier(u->type)) ai_foes[ai_foe_count++] = i;
    }
}

bool ai_enemy_near(const Game *g, int player, Point at, int range)
{
    for (int f = 0; f < ai_foe_count; f++) {
        int i = ai_foes[f];
        const Unit *u = &g->units[i];
        if (u->active && far(u->at, at) <= range && at_war(g, player, u->owner) && unit_is_soldier(u->type) &&
            (g->tiles[u->at.y][u->at.x].visible >> player & 1) && !unit_aboard(g, i) && !wild_guard(g, u)) return true;
    }
    return false;
}

bool ai_go_home(Game *g, int unit)
{
    static PathField field;
    static Point goals[MAX_CITIES];
    int count = 0;
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == g->units[unit].owner) goals[count++] = g->cities[i].center;
    if (!count) return false;
    path_for(g, unit, goals, count, 60, field);
    return ai_walk(g, unit, field);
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
    if (!count) return home ? false : ai_go_home(g, unit);
    path_for(g, unit, goals, count, 40, field);
    return ai_walk(g, unit, field);
}

// --- Forts ---

#define FORT_REACH 12               // a city with strangers this near gets one
#define FORT_LAND 4                 // and it stands no further away than this

// A fort beside one of its own cities.
bool ai_own_fort(const Game *g, Point p)
{
    if (!g->tiles[p.y][p.x].fort) return false;
    for (int i = 0; i < g->city_count; i++) if (mine(g, i) && far(g->cities[i].center, p) <= FORT_LAND) return true;
    return false;
}

// One for each city that has a neighbor, on good ground on the way there.
void ai_plan_forts(const Game *g)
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

// Every fort, listed once a turn. Whose it is has to be asked again.
Point ai_stands[FINDS];
int ai_stand_count;

bool ai_man_fort(Game *g, int unit)
{
    static PathField field;
    Point goals[MAX_CITIES], from = g->units[unit].at;
    int count = 0;
    for (int i = 0; i < ai_stand_count; i++) if (count < MAX_CITIES && far(from, ai_stands[i]) <= 8 && ai_own_fort(g, ai_stands[i]) && unit_soldier_at(g, ai_stands[i]) < 0) goals[count++] = ai_stands[i];
    if (!count) return false;
    path_for(g, unit, goals, count, 24, field);
    return ai_walk(g, unit, field);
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

void ai_list_idle_land(const Game *g, int player)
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
            if (score < best || score < least || (score == best && i > winner) || unit_civilian_at(g, open[i]) >= 0 || ai_enemy_near(g, u->owner, open[i], 2)) continue;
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
    if (idle_as_of != workers_times()) ai_list_idle_land(g, u->owner);       // a city was founded or taken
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
bool ai_work(Game *g, int unit)
{
    static Point goals[MAP_MAX * MAP_MAX];
    Unit *u = &g->units[unit];
    if (u->order == ORDER_IMPROVE || u->order == ORDER_POST || u->order == ORDER_ROAD || u->order == ORDER_RAIL || u->order == ORDER_FORT || !u->moves) return false;
    if (ai_enemy_near(g, u->owner, u->at, 3)) return ai_go_home(g, unit);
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
    if (ai_go_on(g, unit)) return true;
    enum { ROADS, LAND, FORTS };
    for (int job = ROADS; job <= FORTS; job++) {            // joining cities comes first
        if (job == LAND) {
            Point best;
            if (!best_work(g, unit, &best)) continue;
            claim(unit, best);
            if (ai_set_out_for(g, unit, &best, 1, 40)) return true;
            continue;
        }
        int count = 0, places = ai.fort_count;
        const Point *place = job == ROADS ? roads_wanted(&places) : ai.forts;
        for (int i = 0; i < places; i++) if (unit_civilian_at(g, place[i]) < 0 && !ai_enemy_near(g, u->owner, place[i], 2)) goals[count++] = place[i];
        if (!count) continue;
        if (ai_set_out_for(g, unit, goals, count, 40)) return true;
    }
    return help_out(g, unit);
}

void ai_worker(Game *g, int unit)
{
    roads_plan(g, g->units[unit].owner);
    ai.fort_count = 0;                              // people choose their own places for those
    ai_list_idle_land(g, g->units[unit].owner);
    ai_list_foes(g, g->units[unit].owner);
    units_index(g);
    ai_trail.unit = -1;
    for (int i = 0; i < UNIT_STEPS && ai_work(g, unit); i++) {}
    units_index_end();
}
