// The whole world as a small picture, for its page in the menu. No N64 calls here.
#ifndef WORLD_MAP_HEADER
#define WORLD_MAP_HEADER

#include "../rules/types.h"

#define WORLD_MAP_W (MAP_MAX * 4)       // a tile is 4 pixels wide and one high, in the same slanted rows as on the big map
#define WORLD_MAP_H (MAP_MAX * 2)

typedef enum { DOT_NONE, DOT_LAND = 1, DOT_TEAM = DOT_LAND + 7, DOT_CITY = DOT_TEAM + MAX_PLAYERS, DOT_CAPITAL, DOT_INK, DOTS } Dot;     // DOT_LAND and up: by Terrain

// Two dots to a byte. Only what the player whose turn it is has seen.
void world_map_paint(const Game *g, uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2]);
void world_map_place(float x, float y, int *left, int *top);    // of a tile, in the picture
int  world_map_seen(const Game *g);                             // percent of the world

#endif
