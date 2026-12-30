#ifndef MAP_H
#define MAP_H

#include "types.h"

// How many tiles across the map in play is. One game is in play at a time, and copies of it
// for showing are as large. Say so with map_use whenever another game comes in.
extern int map_size;
void     map_use(const Game *g);
static inline int map_across(const Game *g) { return g->size ? g->size : MAP_SIZE; }
uint32_t rng_next(uint32_t *state);
void     map_generate(Game *g, uint32_t seed);      // fills tiles, seed and rng
Point    map_start(const Game *g);                  // a good first city site
int      map_site_score(const Game *g, int x, int y);  // -1 if not a good city site
void     map_mark_sea(Game *g);                     // which ocean boats can use
void     map_place_goods(Game *g);
void     map_place_late(Game *g);               // those that only later ideas show
void     map_regions(const Game *g, bool walkable, uint8_t out[MAP_MAX][MAP_MAX]);   // numbers each piece of land from 1

// Asked thousands of times a turn, so these are built into whoever asks.
static inline bool map_inside(int x, int y) { return x >= 0 && y >= 0 && x < map_size && y < map_size; }
static inline bool map_buildable(const Game *g, int x, int y)
{
    if (!map_inside(x, y)) return false;
    int terrain = g->tiles[y][x].terrain;
    return terrain != T_OCEAN && terrain != T_MOUNTAIN;
}

#endif
