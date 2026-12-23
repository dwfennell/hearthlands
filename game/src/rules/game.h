#ifndef GAME_H
#define GAME_H

#include "types.h"

void game_new(Game *g, uint32_t seed);      // a new map with two settlers at the start
void game_end_turn(Game *g);

#endif
