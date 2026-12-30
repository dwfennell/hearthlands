#include "caravan.h"

#include <stdlib.h>
#include "city.h"
#include "map.h"
#include "path.h"
#include "players.h"
#include "rules.h"
#include "units.h"

#define TRIP_LIMIT 100              // moves
#define GOLD_FOR_MADE 2             // what a unit of production is worth in gold, to compare trips
#define SETTING_OUT 4               // turns added to each trip, so that a tiny one next door is not the best

static bool is_caravan(const Unit *u) { return u->active && u->type == U_CARAVAN; }

int caravan_gold(const Game *g, int unit, int city)
{
    const Unit *u = &g->units[unit];
    const City *c = &g->cities[city];
    bool abroad = c->owner != u->owner;
    if (!is_caravan(u) || u->home == 1 + city) return 0;
    if (abroad && (c->owner >= MAX_PLAYERS || g->players[u->owner].relation[c->owner] != PEACE)) return 0;
    int distance = 0;
    if (u->home) {
        Point from = g->cities[u->home - 1].center;
        int dx = abs(c->center.x - from.x), dy = abs(c->center.y - from.y);
        distance = dx > dy ? dx : dy;
    }
    if (distance > TRADE_FAR) distance = TRADE_FAR;
    return (TRADE_BASE + distance * TRADE_STEP) * (100 + (abroad ? TRADE_ABROAD : 0)) / 100;
}

int caravan_help(const Game *g, int unit, int city)
{
    const Unit *u = &g->units[unit];
    const City *c = &g->cities[city];
    return is_caravan(u) && c->owner == u->owner && ITEM_IS_WONDER(c->item) && city_can_make(g, city, c->item) ? CARAVAN_COST : 0;
}

static bool houses_of(const Game *g, int city, int x, int y)
{
    return map_inside(x, y) && g->tiles[y][x].density && g->tiles[y][x].city == city;
}

static bool beside(const Game *g, int city, Point at)
{
    for (int y = at.y - 1; y <= at.y + 1; y++)
        for (int x = at.x - 1; x <= at.x + 1; x++) if (houses_of(g, city, x, y)) return true;
    return false;
}

bool caravan_there(const Game *g, int unit, int city)
{
    return !unit_aboard(g, unit) && beside(g, city, g->units[unit].at);
}

// --- Choosing where to go ---

// Half moves to the edge of a city, or PATH_FAR.
static int way_to(const Game *g, int city, PathField field)
{
    const City *c = &g->cities[city];
    int best = PATH_FAR;
    for (int y = c->low.y - 1; y <= c->high.y + 1; y++)
        for (int x = c->low.x - 1; x <= c->high.x + 1; x++)
            if (map_inside(x, y) && field[y][x] < best && beside(g, city, (Point){x, y})) best = field[y][x];
    return best;
}

static int trip_worth(Trip t) { return t.amount * (t.help ? GOLD_FOR_MADE : 1) * 100 / (t.turns + SETTING_OUT); }

static int insert(Trip *out, int count, int room, Trip t)
{
    int at = count;
    while (at > 0 && trip_worth(out[at - 1]) < trip_worth(t)) at--;
    if (at >= room) return count;
    if (count < room) count++;
    for (int i = count - 1; i > at; i--) out[i] = out[i - 1];
    out[at] = t;
    return count;
}

int caravan_trips(const Game *g, int unit, Trip *out, int room)
{
    static PathField field;
    const Unit *u = &g->units[unit];
    int count = 0, turn = UNITS[U_CARAVAN].moves * PATH_MOVE;
    if (!is_caravan(u) || unit_aboard(g, unit)) return 0;
    bool looked = false;                            // the way is only worth asking for if somewhere wants the caravan
    for (int i = 0; i < g->city_count; i++) {
        Point c = g->cities[i].center;
        int gold = caravan_gold(g, unit, i), help = caravan_help(g, unit, i);
        if ((!gold && !help) || !(g->tiles[c.y][c.x].seen >> u->owner & 1)) continue;
        if (!looked) path_field(g, u->owner, &u->at, 1, TRIP_LIMIT, field);
        looked = true;
        int way = way_to(g, i, field);
        if (way == PATH_FAR) continue;
        Trip t = {.city = i, .turns = (way + turn - 1) / turn};
        if (help) t.help = true, t.amount = help, count = insert(out, count, room, t);
        if (gold) t.help = false, t.amount = gold, count = insert(out, count, room, t);
    }
    return count;
}

// --- Going there ---

static void arrive(Game *g, int unit, int city, int amount)
{
    Unit *u = &g->units[unit];
    City *c = &g->cities[city];
    bool help = u->order == ORDER_SUPPLY;
    if (help) c->build_store += amount;
    else g->players[u->owner].gold += amount;
    event_add(g, (Event){.kind = EVENT_CARAVAN, .who = u->owner, .other = NOBODY, .what = city, .extra = amount, .foe = help ? c->item : NOBODY, .from = u->at, .at = u->at});
    u->active = false;
}

void caravan_go(Game *g, int unit)
{
    static PathField field;
    static Point goals[MAP_MAX * MAP_MAX];
    Unit *u = &g->units[unit];
    int city = g->tiles[u->goal.y][u->goal.x].city, count = 0;
    int amount = city >= g->city_count ? 0 : u->order == ORDER_SUPPLY ? caravan_help(g, unit, city) : caravan_gold(g, unit, city);
    if (!amount) { u->order = ORDER_NONE; return; }         // a war, or the wonder is finished: ask again
    if (caravan_there(g, unit, city)) { arrive(g, unit, city, amount); return; }
    const City *c = &g->cities[city];
    // Any house will do, and the middle of a town at peace is closed.
    for (int y = c->low.y; y <= c->high.y; y++) for (int x = c->low.x; x <= c->high.x; x++) if (houses_of(g, city, x, y)) goals[count++] = (Point){x, y};
    path_for(g, unit, goals, count, TRIP_LIMIT, field);
    if (field[u->at.y][u->at.x] == PATH_FAR) { u->order = ORDER_NONE; return; }
    Point step;
    while (u->moves && path_next(g, unit, field, &step)) {
        if (!unit_move(g, unit, step.x - u->at.x, step.y - u->at.y)) break;
        if (caravan_there(g, unit, city)) { arrive(g, unit, city, amount); return; }
    }
}

void caravan_send(Game *g, int unit, int city, bool help)
{
    g->units[unit].goal = g->cities[city].center;
    g->units[unit].order = help ? ORDER_SUPPLY : ORDER_TRADE;
    caravan_go(g, unit);
}
