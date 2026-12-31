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

// --- What improving a tile is worth ---

#define FED 2                       // a city with less spare food than this is hungry
#define WORTH_MAKE 5
#define WORTH_TRADE 4
#define WORTH_FOOD 4                // it makes the city grow,
#define WORTH_FOOD_HUNGRY 8
#define WORTH_FOOD_FULL 1           // unless it is as big as it may be
#define WORK_FAR 3                  // what each tile of walking takes off
#define WORK_AROUND 9               // the most that is added for more to do beside it
#define WORK_REACH 40               // moves that it would walk

static int food_worth(const Game *g, const City *c)
{
    return c->food < FED ? WORTH_FOOD_HUNGRY : city_limit(g, c) != LIMIT_NONE ? WORTH_FOOD_FULL : WORTH_FOOD;
}

static int yield_worth(Yield y, int food) { return y.food * food + y.production * WORTH_MAKE + y.trade * WORTH_TRADE; }
static int yield_total(Yield y) { return y.food + y.production + y.trade; }

// What the better of the two adds here: a trading post, or else a farm or a mine.
static Yield best_use(const Game *g, int player, const Tile *t, int food, bool *post)
{
    Yield use = improve_yield(g, player, t, false);
    *post = false;
    if (!land_takes_post(t->terrain)) return use;
    Yield trade = improve_yield(g, player, t, true);
    *post = yield_worth(trade, food) > yield_worth(use, food);
    return *post ? trade : use;
}

// Land that is worth improving, listed once for all the workers of a turn: what somebody works, and
// what they would rather work once it is improved. Whose it is can change under way.
static Point idle_land[MAP_MAX * MAP_MAX];
static uint8_t gain_at[MAP_MAX][MAP_MAX];
static int idle_count;
static unsigned idle_as_of;         // workers_times when it was
static int idle_for;                // and for which player

static bool wants_work(const Game *g, int x, int y)
{
    const Tile *t = &g->tiles[y][x];
    return gain_at[y][x] && !(t->improved || t->fort || t->density);
}

static void list_around(const Game *g, int city)
{
    const City *c = &g->cities[city];
    int food = food_worth(g, c), least = 0, least_worth = 0;
    int x0 = c->low.x - FIELD_RANGE, x1 = c->high.x + FIELD_RANGE, y0 = c->low.y - FIELD_RANGE, y1 = c->high.y + FIELD_RANGE;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= map_size) x1 = map_size - 1;
    if (y1 >= map_size) y1 = map_size - 1;
    // The poorest land they work now is what they would leave for something better.
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            const Tile *t = &g->tiles[y][x];
            if (!t->worked || t->density || t->city != city) continue;
            Yield y_ = tile_yield(g, c->owner, t);
            if (!least || yield_total(y_) < least) least = yield_total(y_), least_worth = yield_worth(y_, food);
        }
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            const Tile *t = &g->tiles[y][x];
            bool post;
            if (t->density || t->improved || t->fort || t->hut || t->camp || t->terrain == T_MOUNTAIN || (t->worked && t->city != city) || !map_buildable(g, x, y) || city_middle(c, x, y)) continue;
            Yield more = best_use(g, c->owner, t, food, &post);
            int gain = yield_worth(more, food);
            if (!t->worked) {
                Yield now = tile_yield(g, c->owner, t);
                if (!least || yield_total(now) + yield_total(more) <= least) continue;
                gain += yield_worth(now, food) - least_worth;
                if (gain <= 0 || city_reaching(g, x, y) != city) continue;
            }
            gain_at[y][x] = gain > 100 ? 100 : gain;
            idle_land[idle_count++] = (Point){x, y};
        }
}

void ai_list_idle_land(const Game *g, int player)
{
    if (idle_as_of == workers_times() && idle_for == player) return;
    idle_count = 0;
    idle_as_of = workers_times();
    idle_for = player;
    memset(gain_at, 0, sizeof gain_at);
    for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == player) list_around(g, i);
    ai.chores = idle_count;
}

// More to do beside it.
static int work_around(const Game *g, Point at)
{
    int score = 0;
    for (int v = -1; v <= 1; v++) for (int w = -1; w <= 1; w++) score += map_inside(at.x + w, at.y + v) && wants_work(g, at.x + w, at.y + v);
    return score;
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

#define WORK_TRIES 3                // places it looks for a way to, before it gives up for this turn
// Sets out for the tile that gains the most for the walk, as the crow flies: a search from the worker
// to all of them would take much longer, and is seldom of another mind.
static bool go_improve(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    ai_list_idle_land(g, u->owner);                 // again, if a city was founded or taken
    if (claims.turn != g->turn || claims.player != u->owner || claims.seed != g->seed) {
        claims.turn = g->turn;
        claims.player = u->owner;
        claims.seed = g->seed;
        claims.count = 0;
    }
    Point tried[WORK_TRIES];
    for (int tries = 0; tries < WORK_TRIES; tries++) {
        int best = -1000, winner = -1;
        for (int i = 0; i < idle_count; i++) {
            Point at = idle_land[i];
            int score = gain_at[at.y][at.x] - far(u->at, at) * WORK_FAR;
            if (score + WORK_AROUND <= best || !wants_work(g, at.x, at.y)) continue;
            score += work_around(g, at);
            if (score <= best || claimed(unit, at) || unit_civilian_at(g, at) >= 0 || ai_enemy_near(g, u->owner, at, 2)) continue;
            bool again = false;
            for (int t = 0; t < tries; t++) again |= tried[t].x == at.x && tried[t].y == at.y;
            if (!again) best = score, winner = i;
        }
        if (winner < 0) return false;
        tried[tries] = idle_land[winner];
        if (!ai_set_out_for(g, unit, &tried[tries], 1, WORK_REACH)) continue;
        claim(unit, tried[tries]);
        return true;
    }
    return false;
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
    int city = wants_work(g, u->at.x, u->at.y) && unit_can_improve(g, unit) ? city_reaching(g, u->at.x, u->at.y) : NO_CITY;
    if (city != NO_CITY && g->cities[city].owner == u->owner) {
        bool post;
        best_use(g, u->owner, &g->tiles[u->at.y][u->at.x], food_worth(g, &g->cities[city]), &post);
        unit_order(g, unit, post ? ORDER_POST : ORDER_IMPROVE);
        return false;
    }
    if (fort_wanted(u->at) && unit_can_fort(g, unit)) {
        unit_order(g, unit, ORDER_FORT);
        return false;
    }
    if (ai_go_on(g, unit)) return true;
    if (ai_forgets(g, u->owner, SLIP_WORK, unit)) return false;
    enum { ROADS, LAND, FORTS };
    for (int job = ROADS; job <= FORTS; job++) {            // joining cities comes first
        if (job == LAND) {
            if (go_improve(g, unit)) return true;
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
