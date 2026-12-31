// The kinds of world as the measuring tools number them.
#ifndef WORLDS_H
#define WORLDS_H

#include "../src/rules/types.h"

// 0 one land, 1 islands, 2 and 3 the same but large, 4 continents, 5 large continents
static inline World tool_world(int n) { return n > 3 ? WORLD_CONTINENTS : (World)(n % 2); }
static inline int tool_size(int n) { return n == 2 || n == 3 || n == 5 ? MAP_LARGE : 0; }

#endif
