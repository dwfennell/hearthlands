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
                    open += map_inside(a, b) && field[b][a] < here && seen_soldier(g, u->owner, (Point){a, b}) < 0;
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

// The center of a city, where nobody is taken before the city is. Beside a soldier is no safer than
// elsewhere: those march off, or stand where the fighting is.
bool ai_guarded(const Game *g, int player, Point at)
{
    const Tile *t = &g->tiles[at.y][at.x];
    return t->density && g->cities[t->city].owner == player && g->cities[t->city].center.x == at.x && g->cities[t->city].center.y == at.y;
}

// To the nearest one that still has room for somebody who cannot fight.
bool ai_hide(Game *g, int unit)
{
    static PathField field;
    static Point goals[MAX_CITIES];
    int count = 0, player = g->units[unit].owner;
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == player && unit_civilian_at(g, g->cities[i].center) < 0) goals[count++] = g->cities[i].center;
    if (!count) return ai_go_home(g, unit);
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

// A fort beside one of its own cities.
bool ai_own_fort(const Game *g, Point p)
{
    if (!g->tiles[p.y][p.x].fort) return false;
    for (int i = 0; i < g->city_count; i++) if (mine(g, i) && far(g->cities[i].center, p) <= FORT_LAND) return true;
    return false;
}

// One for each city that has a neighbor, on good ground on the way there. To the steadfast, everyone on the same land is one.
void ai_plan_forts(const Game *g)
{
    ai.fort_count = 0;
    if (!tech_known(g, ai.player, FORT_TECH)) return;
    int reach = has_way(g, ai.player, STEADFAST) ? map_size : FORT_REACH;
    for (int i = 0; i < g->city_count; i++) {
        if (!mine(g, i)) continue;
        Point c = g->cities[i].center, foe = c, best = c;
        int nearest = reach + 1, best_score = -1000;
        for (int j = 0; j < g->city_count; j++) {
            Point o = g->cities[j].center;
            if (!mine(g, j) && knows(g, ai.player, o) && region_at(o) == region_at(c) && far(o, c) < nearest) nearest = far(o, c), foe = o;
        }
        if (nearest > reach) continue;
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
    for (int i = 0; i < ai_stand_count; i++) if (count < MAX_CITIES && far(from, ai_stands[i]) <= 8 && ai_own_fort(g, ai_stands[i]) && seen_soldier(g, ai.player, ai_stands[i]) < 0) goals[count++] = ai_stands[i];
    if (!count) return false;
    path_for(g, unit, goals, count, 24, field);
    return ai_walk(g, unit, field);
}

// --- What improving a tile is worth ---

static int food_worth(const Game *g, const City *c)
{
    int worth = city_limit(g, c) != LIMIT_NONE ? WORTH_FOOD_FULL : WORTH_GROWTH / city_store_size(g, c);
    return c->food <= 0 && worth < WORTH_FOOD_HUNGRY ? WORTH_FOOD_HUNGRY : worth;
}

// What one more of each is worth to a city. Traders still see what woods and hills are for: a city has to make something.
typedef struct { int food, make, trade; } Worth;
static Worth worth_to(const Game *g, const City *c)
{
    Worth w = {food_worth(g, c), WORTH_MAKE, WORTH_TRADE};
    if (has_way(g, c->owner, FERTILE)) w.food += WORTH_TASTE;
    if (has_way(g, c->owner, INDUSTRIOUS)) w.make += WORTH_TASTE;
    if (has_way(g, c->owner, MERCHANT)) w.trade += WORTH_TASTE, w.make += WORTH_TASTE / 2;
    return w;
}

static int yield_worth(Yield y, Worth w) { return y.food * w.food + y.production * w.make + y.trade * w.trade; }
static int yield_total(Yield y) { return y.food + y.production + y.trade; }

// What the better of the two adds here: a trading post, or else a farm or a mine.
static Yield best_use(const Game *g, int player, const Tile *t, Worth to, bool *post)
{
    Yield use = improve_yield(g, player, t, false);
    *post = false;
    if (!land_takes_post(t->terrain)) return use;
    Yield trade = improve_yield(g, player, t, true);
    *post = yield_worth(trade, to) > yield_worth(use, to);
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
    Worth to = worth_to(g, c);
    int least = 0, least_worth = 0;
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
            if (!least || yield_total(y_) < least) least = yield_total(y_), least_worth = yield_worth(y_, to);
        }
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            const Tile *t = &g->tiles[y][x];
            bool post;
            if (t->density || t->improved || t->fort || t->hut || t->camp || t->terrain == T_MOUNTAIN || (t->worked && t->city != city) || !map_buildable(g, x, y) || city_middle(c, x, y)) continue;
            Yield more = best_use(g, c->owner, t, to, &post);
            int gain = yield_worth(more, to);
            if (!t->worked) {
                Yield now = tile_yield(g, c->owner, t);
                if (!least || yield_total(now) + yield_total(more) <= least) continue;
                gain += yield_worth(now, to) - least_worth;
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

// Which tile each worker is on its way to this turn, so that they do not all walk to the same one,
// and which of them builds the road: the others would only leave the farms for it.
static struct {
    uint32_t seed;
    int turn, player, count, roads;
    struct { Point at; int16_t unit; } list[UNIT_LIMIT];
} claims;

// The same turn can be played twice, from a save, or the next one can be another game's.
void ai_workers_start(void)
{
    claims.count = 0;
    claims.roads = -1;
    idle_for = NOBODY;
}

static void claims_for(const Game *g, int player)
{
    if (claims.turn == g->turn && claims.player == player && claims.seed == g->seed) return;
    claims.turn = g->turn;
    claims.player = player;
    claims.seed = g->seed;
    claims.count = 0;
    claims.roads = -1;
}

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

// Sets out for the tile that gains the most for the walk, as the crow flies: a search from the worker
// to all of them would take much longer, and is seldom of another mind.
static bool go_improve(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    ai_list_idle_land(g, u->owner);                 // again, if a city was founded or taken
    claims_for(g, u->owner);
    Point tried[WORK_TRIES];
    for (int tries = 0; tries < WORK_TRIES; tries++) {
        int best = -1000, winner = -1;
        for (int i = 0; i < idle_count; i++) {
            Point at = idle_land[i];
            int score = gain_at[at.y][at.x] - far(u->at, at) * WORK_FAR;
            if (score + WORK_AROUND <= best || !wants_work(g, at.x, at.y)) continue;
            score += work_around(g, at);
            if (score <= best || claimed(unit, at) || seen_civilian(g, u->owner, at) >= 0 || ai_enemy_near(g, u->owner, at, 2)) continue;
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
    if (!u->moves) return false;
    bool danger = ai_enemy_near(g, u->owner, u->at, DANGER_NEAR);
    if (danger && !ai_guarded(g, u->owner, u->at)) return ai_hide(g, unit);
    if (unit_is_digging(u->order)) return false;
    if (road_wanted(u->at.x, u->at.y) && (roads_want_rail() ? unit_can_rail(g, unit) : unit_can_road(g, unit))) {
        unit_order(g, unit, roads_want_rail() ? ORDER_RAIL : ORDER_ROAD);
        return false;
    }
    int city = wants_work(g, u->at.x, u->at.y) && unit_can_improve(g, unit) ? city_reaching(g, u->at.x, u->at.y) : NO_CITY;
    if (city != NO_CITY && g->cities[city].owner == u->owner) {
        bool post;
        best_use(g, u->owner, &g->tiles[u->at.y][u->at.x], worth_to(g, &g->cities[city]), &post);
        unit_order(g, unit, post ? ORDER_POST : ORDER_IMPROVE);
        return false;
    }
    if (fort_wanted(u->at) && unit_can_fort(g, unit)) {
        unit_order(g, unit, ORDER_FORT);
        return false;
    }
    if (danger) return false;                       // better stay inside
    if (ai_go_on(g, unit)) return true;
    if (ai_forgets(g, u->owner, SLIP_WORK, unit)) return false;
    claims_for(g, u->owner);
    enum { ROADS, LAND, FORTS };
    static const uint8_t JOBS[][3] = {{ROADS, LAND, FORTS}, {ROADS, FORTS, LAND}};      // joining cities comes first, for one team
    const uint8_t *jobs = JOBS[has_way(g, u->owner, STEADFAST)];
    for (int j = 0; j < 3; j++) {
        int job = jobs[j];
        if (job == ROADS && claims.roads >= 0 && claims.roads != unit) continue;
        if (job == LAND) {
            if (go_improve(g, unit)) return true;
            continue;
        }
        int count = 0, places = ai.fort_count;
        const Point *place = job == ROADS ? roads_wanted(&places) : ai.forts;
        for (int i = 0; i < places; i++) if (seen_civilian(g, u->owner, place[i]) < 0 && !ai_enemy_near(g, u->owner, place[i], 2)) goals[count++] = place[i];
        if (!count) continue;
        if (!ai_set_out_for(g, unit, goals, count, 40)) continue;
        if (job == ROADS) claims.roads = unit;
        return true;
    }
    return help_out(g, unit);
}

void ai_worker(Game *g, int unit)
{
    ai_list_foes(g, g->units[unit].owner);
    if (unit_is_digging(g->units[unit].order)) {    // it stays at that, unless it has to run
        units_index(g);
        bool automatic = g->units[unit].automatic;
        for (int i = 0; i < UNIT_STEPS && ai_work(g, unit); i++) {}
        if (automatic && !unit_is_digging(g->units[unit].order)) unit_order(g, unit, ORDER_AUTO);
        units_index_end();
        return;
    }
    roads_plan(g, g->units[unit].owner);
    ai.fort_count = 0;                              // people choose their own places for those
    ai_list_idle_land(g, g->units[unit].owner);
    units_index(g);
    ai_trail.unit = -1;
    for (int i = 0; i < UNIT_STEPS && ai_work(g, unit); i++) {}
    units_index_end();
}
