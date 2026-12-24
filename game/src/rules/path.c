#include "path.h"

#include <string.h>
#include "map.h"
#include "players.h"
#include "units.h"

#define BUCKETS 4                   // more than the highest cost of one step
#define QUEUE (MAP_SIZE * MAP_SIZE)

bool path_open(const Game *g, int player, int x, int y)
{
    if (!map_buildable(g, x, y)) return false;
    const Tile *t = &g->tiles[y][x];
    if (!t->density) return true;
    int owner = g->cities[t->city].owner;
    return owner == player || at_war(g, player, owner);
}

// Dial's algorithm: steps cost 1 or 2, so a ring of short lists replaces a heap.
static void fill(const Game *g, int player, bool sea, const Point *goals, int goal_count, int limit, PathField out)
{
    static bool done[QUEUE];
    uint16_t head[BUCKETS];
    memset(out, PATH_FAR, sizeof(PathField));
    memset(done, 0, sizeof done);
    memset(head, 0xFF, sizeof head);
    // A tile can be listed twice if it got cheaper, so links live with entries.
    static uint16_t entry_tile[QUEUE * 3];
    static uint16_t entry_next[QUEUE * 3];
    int entries = 0;
    for (int i = 0; i < goal_count; i++) {
        int n = goals[i].y * MAP_SIZE + goals[i].x;
        if (out[goals[i].y][goals[i].x] == 0) continue;
        out[goals[i].y][goals[i].x] = 0;
        entry_tile[entries] = n;
        entry_next[entries] = head[0];
        head[0] = entries++;
    }
    int empty = 0;
    for (int d = 0; empty < BUCKETS && d < limit; d++) {
        int b = d % BUCKETS;
        if (head[b] == 0xFFFF) { empty++; continue; }
        empty = 0;
        while (head[b] != 0xFFFF) {
            int e = head[b], n = entry_tile[e], x = n % MAP_SIZE, y = n / MAP_SIZE;
            head[b] = entry_next[e];
            if (done[n] || out[y][x] != d) continue;
            done[n] = true;
            // Walking toward the goal means entering this tile, so its cost counts.
            int cost = sea ? 1 : unit_move_cost(g, (Point){x, y});
            if (!cost) cost = 1;
            for (int v = -1; v <= 1; v++)
                for (int u = -1; u <= 1; u++) {
                    int tx = x + u, ty = y + v;
                    if ((!u && !v) || !(sea ? map_inside(tx, ty) && g->tiles[ty][tx].sea : path_open(g, player, tx, ty)) || out[ty][tx] <= d + cost) continue;
                    if (entries == QUEUE * 3) return;
                    out[ty][tx] = d + cost;
                    int to = (d + cost) % BUCKETS;
                    entry_tile[entries] = ty * MAP_SIZE + tx;
                    entry_next[entries] = head[to];
                    head[to] = entries++;
                }
        }
    }
}

void path_field(const Game *g, int player, const Point *goals, int goal_count, int limit, PathField out)
{
    fill(g, player, false, goals, goal_count, limit, out);
}

void path_sea(const Game *g, const Point *goals, int goal_count, int limit, PathField out)
{
    fill(g, 0, true, goals, goal_count, limit, out);
}

bool path_next(const Game *g, int unit, PathField field, Point *step)
{
    const Unit *u = &g->units[unit];
    int best = field[u->at.y][u->at.x];
    bool found = false;
    for (int v = -1; v <= 1; v++)
        for (int w = -1; w <= 1; w++) {
            Point to = {u->at.x + w, u->at.y + v};
            if ((!w && !v) || !map_inside(to.x, to.y) || field[to.y][to.x] >= best || !unit_can_step(g, unit, to)) continue;
            best = field[to.y][to.x];
            *step = to;
            found = true;
        }
    return found;
}
