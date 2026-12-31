#include "world_map.h"

#include <string.h>
#include "../rules/map.h"
#include "../rules/players.h"

void world_map_place(float x, float y, int *left, int *top)
{
    *left = WORLD_MAP_W / 2 + (int)((x - y) * 2);
    *top = MAP_MAX - map_size + (int)(x + y);
}

static bool seen(const Game *g, int x, int y) { return g->tiles[y][x].seen >> g->now & 1; }

// Four dots in a row. They always start at an even place, so they fill whole bytes.
static void put(uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2], int left, int top, int dot)
{
    if (top < 0 || top >= WORLD_MAP_H) return;
    out[top][left / 2 - 1] = out[top][left / 2] = dot << 4 | dot;
}

void world_map_paint(const Game *g, uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2])
{
    int left, top;
    memset(out, 0, WORLD_MAP_H * (WORLD_MAP_W / 2));
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            if (!seen(g, x, y)) continue;
            int owner = land_holder(g, x, y);
            world_map_place(x, y, &left, &top);
            put(out, left, top, owner < MAX_PLAYERS ? DOT_TEAM + owner : DOT_LAND + g->tiles[y][x].terrain);
        }
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (!seen(g, c->center.x, c->center.y)) continue;
        world_map_place(c->center.x, c->center.y, &left, &top);
        int dot = player_capital(g, c->name / 16) == i ? DOT_CAPITAL : DOT_CITY;
        put(out, left, top - 1, dot);
        put(out, left, top, dot);
        put(out, left, top + 1, DOT_INK);
    }
}

int world_map_seen(const Game *g)
{
    int count = 0;
    for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) count += seen(g, x, y);
    return count * 100 / (map_size * map_size);
}
