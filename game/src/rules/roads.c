#include "roads.h"
#include "map.h"

#include <string.h>
#include "path.h"
#include "rules.h"

#define NO_GROUP 0xFF
#define FAR_AWAY 0xFFFF

static const Point SIDES[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
static uint16_t cost[MAP_MAX][MAP_MAX];       // from the goal of the last search
static uint8_t back[MAP_MAX][MAP_MAX];        // the side that leads back to it
static bool wanted[MAP_MAX][MAP_MAX];

static int at_least(int v) { return v < 0 ? 0 : v; }
static int at_most(int v) { return v >= map_size ? map_size - 1 : v; }
static int smaller(int a, int b) { return a < b ? a : b; }
static int larger(int a, int b) { return a > b ? a : b; }

static int far(Point a, Point b)
{
    int dx = a.x - b.x, dy = a.y - b.y;
    return dx * dx + dy * dy;
}

static bool carries(const Tile *t) { return t->road || t->river || t->density; }

// Numbers the groups of cities that are joined: by roads, rivers and streets, or with
// a player, by any land where that player could lay a road.
static void find_groups(const Game *g, int player, uint8_t group[MAX_CITIES])
{
    static Point list[MAP_MAX * MAP_MAX];
    static bool seen[MAP_MAX][MAP_MAX];
    memset(seen, 0, sizeof seen);
    memset(group, NO_GROUP, MAX_CITIES);
    for (int city = 0; city < g->city_count; city++) {
        Point c = g->cities[city].center;
        if (seen[c.y][c.x] || (player != NOBODY && g->cities[city].owner != player)) continue;
        int n = 0;
        list[n++] = c;
        seen[c.y][c.x] = true;
        for (int i = 0; i < n; i++) {
            const Tile *here = &g->tiles[list[i].y][list[i].x];
            if (here->density && group[here->city] == NO_GROUP) group[here->city] = city;
            for (int v = -1; v <= 1; v++)
                for (int u = -1; u <= 1; u++) {
                    int x = list[i].x + u, y = list[i].y + v;
                    if (x < 0 || y < 0 || x >= map_size || y >= map_size || seen[y][x]) continue;
                    if (player == NOBODY ? !carries(&g->tiles[y][x]) : (u && v) || !path_open(g, player, x, y)) continue;
                    seen[y][x] = true;
                    list[n++] = (Point){x, y};
                }
        }
    }
}

void roads_update(Game *g)
{
    uint8_t group[MAX_CITIES];
    find_groups(g, NOBODY, group);
    for (int i = 0; i < g->city_count; i++) {
        int links = 0;
        for (int j = 0; j < g->city_count; j++)
            links += i != j && group[i] == group[j] && g->cities[i].owner == g->cities[j].owner;
        g->cities[i].links = links;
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

int road_partner(const Game *g, int player, Point from)
{
    uint8_t roads[MAX_CITIES], land[MAX_CITIES];
    int home = -1, best = -1;
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == player && (home < 0 || far(from, g->cities[i].center) < far(from, g->cities[home].center))) home = i;
    if (home < 0) return -1;
    find_groups(g, NOBODY, roads);
    find_groups(g, player, land);
    for (int i = 0; i < g->city_count; i++) {
        if (g->cities[i].owner != player || roads[i] == roads[home] || land[i] != land[home]) continue;
        if (best >= 0 && far(g->cities[i].center, g->cities[home].center) >= far(g->cities[best].center, g->cities[home].center)) continue;
        if (cities_near(g, home, i)) best = i;
    }
    return best;
}

static int road_effort(const Tile *t)
{
    if (carries(t)) return 1;
    return t->terrain == T_FOREST || t->terrain == T_HILLS ? 6 : 3;
}

// Works out the easiest road from `goal` to everywhere near the two points.
static void search(const Game *g, int player, Point goal, Point other)
{
    static uint8_t effort[MAP_MAX][MAP_MAX];      // or 0 where no road can go
    int x0 = at_least(smaller(goal.x, other.x) - ROAD_RANGE), x1 = at_most(larger(goal.x, other.x) + ROAD_RANGE);
    int y0 = at_least(smaller(goal.y, other.y) - ROAD_RANGE), y1 = at_most(larger(goal.y, other.y) + ROAD_RANGE);
    int tiles = (x1 - x0 + 1) * (y1 - y0 + 1);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) effort[y][x] = path_open(g, player, x, y) ? road_effort(&g->tiles[y][x]) : 0;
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

bool road_wanted(int x, int y) { return wanted[y][x]; }

void roads_plan(const Game *g, int player)
{
    uint8_t roads[MAX_CITIES], land[MAX_CITIES];
    int from = -1, to = -1, best = 0;
    memset(wanted, 0, sizeof wanted);
    find_groups(g, NOBODY, roads);
    bool apart = false;
    for (int i = 0, first = -1; i < g->city_count; i++) {
        if (g->cities[i].owner != player) continue;
        if (first < 0) first = i;
        else apart |= roads[i] != roads[first];
    }
    if (!apart) return;
    find_groups(g, player, land);
    for (int b = 1; b < g->city_count; b++)
        for (int a = 0; a < b; a++) {
            if (g->cities[a].owner != player || g->cities[b].owner != player || roads[a] == roads[b] || land[a] != land[b]) continue;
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
    for (; at.x != goal.x || at.y != goal.y; at = toward_goal(at))
        wanted[at.y][at.x] = !carries(&g->tiles[at.y][at.x]);
}
