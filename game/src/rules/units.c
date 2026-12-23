#include "units.h"

#include <stdlib.h>
#include "city.h"
#include "map.h"
#include "rules.h"

int unit_at(const Game *g, Point at)
{
    for (int i = 0; i < g->settler_count; i++)
        if (g->settlers[i].active && g->settlers[i].at.x == at.x && g->settlers[i].at.y == at.y) return i;
    return -1;
}

int unit_move_cost(const Game *g, Point to)
{
    if (!map_buildable(g, to.x, to.y)) return 0;
    const Tile *t = &g->tiles[to.y][to.x];
    if (t->density || t->road) return 1;
    return t->terrain == T_FOREST || t->terrain == T_HILLS ? 2 : 1;
}

void unit_reveal(Game *g, Point around, int range)
{
    for (int y = around.y - range; y <= around.y + range; y++)
        for (int x = around.x - range; x <= around.x + range; x++)
            if (map_inside(x, y)) g->tiles[y][x].seen = 1;
}

bool unit_move(Game *g, int settler, int dx, int dy)
{
    Settler *s = &g->settlers[settler];
    Point to = {s->at.x + dx, s->at.y + dy};
    int cost = unit_move_cost(g, to);
    if (!s->active || (!dx && !dy) || !cost || cost > s->moves || unit_at(g, to) >= 0) return false;
    s->at = to;
    s->moves -= cost;
    unit_reveal(g, to, SIGHT);
    return true;
}

bool unit_can_found(const Game *g, int settler)
{
    const Settler *s = &g->settlers[settler];
    if (!s->active || g->city_count >= MAX_CITIES || g->tiles[s->at.y][s->at.x].density) return false;
    for (int i = 0; i < g->city_count; i++) {
        int dx = abs(g->cities[i].center.x - s->at.x), dy = abs(g->cities[i].center.y - s->at.y);
        if ((dx > dy ? dx : dy) < CITY_SPACING) return false;
    }
    return true;
}

int unit_found(Game *g, int settler)
{
    if (!unit_can_found(g, settler)) return -1;
    Settler *s = &g->settlers[settler];
    int city = g->city_count++;
    g->cities[city] = (City){.center = s->at, .population = 1, .tiles = 1};
    Tile *t = &g->tiles[s->at.y][s->at.x];
    t->density = 1;
    t->city = city;
    t->worked = t->ruins = 0;
    t->claimed = ++g->claims;
    s->active = false;
    city_assign_workers(g);
    return city;
}

int unit_next_waiting(const Game *g, int after)
{
    for (int i = 1; i <= g->settler_count; i++) {
        int n = (after + i) % g->settler_count;
        if (g->settlers[n].active && g->settlers[n].moves) return n;
    }
    return -1;
}
