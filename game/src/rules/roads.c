#include "roads.h"
#include "map.h"

#include <string.h>
#include "path.h"
#include "players.h"
#include "rules.h"

#define NO_GROUP 0xFF
#define FAR_AWAY 0xFFFF

static const Point SIDES[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
static uint16_t cost[MAP_MAX][MAP_MAX];       // from the goal of the last search
static uint8_t back[MAP_MAX][MAP_MAX];        // the side that leads back to it
static bool wanted[MAP_MAX][MAP_MAX];
static Point wanted_list[MAP_MAX * MAP_MAX];      // the same as a list
static int wanted_count;
static bool rails;                              // whether that is a railroad

static int at_least(int v) { return v < 0 ? 0 : v; }
static int at_most(int v) { return v >= map_size ? map_size - 1 : v; }
static int smaller(int a, int b) { return a < b ? a : b; }
static int larger(int a, int b) { return a > b ? a : b; }

static int far(Point a, Point b)
{
    int dx = a.x - b.x, dy = a.y - b.y;
    return dx * dx + dy * dy;
}

typedef bool (*Joins)(const Tile *);
static bool on_road(const Tile *t) { return t->road || t->density; }
static bool on_road_or_river(const Tile *t) { return t->road || t->river || t->density; }
static Joins ways_of(const Game *g, int player) { return path_rivers(g, player) ? on_road_or_river : on_road; }
static bool has_tracks(const Tile *t) { return t->rail || t->density; }

// Numbers the groups of cities that are joined: by roads, rivers and streets, or by railroads,
// or with a player, by any land where that player could lay a road.
static void find_groups(const Game *g, int player, Joins joins, uint8_t group[MAX_CITIES])
{
    enum { WIDE = MAP_MAX + 2, CLOSED = 0, OPEN, HOUSES, LISTED = 0x80 };      // closed all around; HOUSES + the city
    static const int8_t AROUND[8] = {-WIDE, -1, 1, WIDE, -WIDE - 1, -WIDE + 1, WIDE - 1, WIDE + 1};
    static uint8_t left[WIDE * WIDE];               // tiles that nobody has come to yet
    static uint16_t list[MAP_MAX * MAP_MAX];
    int ways = joins ? 8 : 4;
    memset(left, CLOSED, sizeof left);
    memset(group, NO_GROUP, MAX_CITIES);
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            const Tile *t = &g->tiles[y][x];
            if (joins ? joins(t) : path_open(g, player, x, y)) left[(y + 1) * WIDE + x + 1] = t->density ? HOUSES + t->city : OPEN;
        }
    for (int city = 0; city < g->city_count; city++) {
        Point c = g->cities[city].center;
        int n = 0, from = (c.y + 1) * WIDE + c.x + 1;
        if (!left[from] || (player != NOBODY && g->cities[city].owner != player)) continue;
        list[n++] = from;
        left[from] |= LISTED;
        for (int i = 0; i < n; i++) {
            int here = left[list[i]] & ~LISTED;
            left[list[i]] = CLOSED;
            if (here >= HOUSES && group[here - HOUSES] == NO_GROUP) group[here - HOUSES] = city;
            for (int d = 0; d < ways; d++) {
                int next = list[i] + AROUND[d];
                if (left[next] && !(left[next] & LISTED)) { left[next] |= LISTED; list[n++] = next; }
            }
        }
    }
}

void roads_update(Game *g)
{
    uint8_t group[MAX_CITIES];
    static const Joins WAYS_TO_GO[] = {on_road, on_road_or_river};
    for (int way = 0; way < 2; way++) {
        bool found = false;
        for (int i = 0; i < g->city_count; i++) {
            if (ways_of(g, g->cities[i].owner) != WAYS_TO_GO[way]) continue;
            if (!found) find_groups(g, NOBODY, WAYS_TO_GO[way], group);
            found = true;
            int links = 0;
            for (int j = 0; j < g->city_count; j++)
                links += i != j && group[i] == group[j] && g->cities[i].owner == g->cities[j].owner;
            g->cities[i].links = links;
        }
    }
}

static bool cities_near(const Game *g, int a, int b)
{
    const City *p = &g->cities[a], *q = &g->cities[b];
    if (p->low.x - q->high.x > ROAD_RANGE || q->low.x - p->high.x > ROAD_RANGE ||
        p->low.y - q->high.y > ROAD_RANGE || q->low.y - p->high.y > ROAD_RANGE) return false;
    for (int y = p->low.y; y <= p->high.y; y++)
        for (int x = p->low.x; x <= p->high.x; x++) {
            if (!g->tiles[y][x].density || g->tiles[y][x].city != a) continue;
            for (int v = at_least(y - ROAD_RANGE); v <= at_most(y + ROAD_RANGE); v++)
                for (int u = at_least(x - ROAD_RANGE); u <= at_most(x + ROAD_RANGE); u++)
                    if (g->tiles[v][u].density && g->tiles[v][u].city == b) return true;
        }
    return false;
}

static int road_effort(const Tile *t, Joins joins)
{
    if (rails) return has_tracks(t) ? 1 : t->road ? 3 : 6;
    if (joins(t)) return 1;
    return t->river || t->terrain == T_FOREST || t->terrain == T_HILLS ? 6 : 3;
}

// Works out the easiest road from `goal` to everywhere near the two points.
static void search(const Game *g, int player, Point goal, Point other)
{
    static uint8_t effort[MAP_MAX][MAP_MAX];      // or 0 where no road can go
    int x0 = at_least(smaller(goal.x, other.x) - ROAD_RANGE), x1 = at_most(larger(goal.x, other.x) + ROAD_RANGE);
    int y0 = at_least(smaller(goal.y, other.y) - ROAD_RANGE), y1 = at_most(larger(goal.y, other.y) + ROAD_RANGE);
    Joins joins = ways_of(g, player);
    int tiles = (x1 - x0 + 1) * (y1 - y0 + 1);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) effort[y][x] = path_open(g, player, x, y) ? road_effort(&g->tiles[y][x], joins) : 0;
    memset(cost, 0xFF, sizeof cost);
    cost[goal.y][goal.x] = 0;
    for (bool changed = true; changed;) {
        changed = false;
        for (int pass = 0; pass < 2; pass++)        // from one corner, then from the other
            for (int i = 0, x = pass ? x1 : x0, y = pass ? y1 : y0; i < tiles; i++, x += pass ? -1 : 1) {
                if (x < x0) { x = x1; y--; }
                if (x > x1) { x = x0; y++; }
                if (!effort[y][x]) continue;
                for (int d = 0; d < 4; d++) {
                    int u = x + SIDES[d].x, v = y + SIDES[d].y;
                    if (u < x0 || v < y0 || u > x1 || v > y1 || cost[v][u] == FAR_AWAY || cost[v][u] + effort[y][x] >= cost[y][x]) continue;
                    cost[y][x] = cost[v][u] + effort[y][x];
                    back[y][x] = d;
                    changed = true;
                }
            }
    }
}

static Point toward_goal(Point at)
{
    Point side = SIDES[back[at.y][at.x]];
    return (Point){at.x + side.x, at.y + side.y};
}

bool road_step(const Game *g, int player, Point from, Point to, Point *next)
{
    search(g, player, to, from);
    if (cost[from.y][from.x] == FAR_AWAY || !cost[from.y][from.x]) return false;
    *next = toward_goal(from);
    return true;
}

const Point *roads_wanted(int *count) { *count = wanted_count; return wanted_list; }
bool road_wanted(int x, int y) { return wanted[y][x]; }

bool roads_want_rail(void) { return rails; }

// Finds the nearest two cities that are not joined yet but could be, and lists what is missing between them.
static void plan_between(const Game *g, int player, const uint8_t joined[MAX_CITIES], const uint8_t land[MAX_CITIES])
{
    int from = -1, to = -1, best = 0;
    for (int b = 1; b < g->city_count; b++)
        for (int a = 0; a < b; a++) {
            if (g->cities[a].owner != player || g->cities[b].owner != player || joined[a] == joined[b] || land[a] != land[b]) continue;
            int d = far(g->cities[a].center, g->cities[b].center);
            if ((from >= 0 && d >= best) || !cities_near(g, a, b)) continue;
            best = d;
            from = a;
            to = b;
        }
    if (from < 0) return;
    Point at = g->cities[from].center, goal = g->cities[to].center;
    search(g, player, goal, at);
    if (cost[at.y][at.x] == FAR_AWAY) return;
    for (; at.x != goal.x || at.y != goal.y; at = toward_goal(at)) {
        if ((rails ? has_tracks : ways_of(g, player))(&g->tiles[at.y][at.x])) continue;
        wanted[at.y][at.x] = true;
        wanted_list[wanted_count++] = at;
    }
}

static bool all_joined(const Game *g, int player, const uint8_t group[MAX_CITIES])
{
    for (int i = 0, first = -1; i < g->city_count; i++) {
        if (g->cities[i].owner != player) continue;
        if (first < 0) first = i;
        else if (group[i] != group[first]) return false;
    }
    return true;
}

void roads_plan(const Game *g, int player)
{
    uint8_t joined[MAX_CITIES], land[MAX_CITIES];
    bool know_land = false;
    memset(wanted, 0, sizeof wanted);
    wanted_count = 0;
    for (int kind = 0; kind < 2 && !wanted_count; kind++) {         // one line at a time, and railroads after roads
        rails = kind;
        if (rails && !tech_known(g, player, RAIL_TECH)) break;
        find_groups(g, NOBODY, rails ? has_tracks : ways_of(g, player), joined);
        if (all_joined(g, player, joined)) continue;
        if (!know_land) find_groups(g, player, NULL, land);
        know_land = true;
        plan_between(g, player, joined, land);
    }
    if (!wanted_count) rails = false;
}
