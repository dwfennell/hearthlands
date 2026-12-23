#ifndef MAP_H
#define MAP_H

#include "types.h"

uint32_t rng_next(uint32_t *state);
void     map_generate(Game *g, uint32_t seed);      // fills tiles, seed and rng
Point    map_start(const Game *g);                  // a good first city site
int      map_site_score(const Game *g, int x, int y);  // -1 if not a good city site
bool     map_inside(int x, int y);
bool     map_buildable(const Game *g, int x, int y);

#endif
