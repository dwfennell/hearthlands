// How a game is laid out in the cartridge's save memory. No N64 calls here.
#ifndef SAVE_FORMAT_H
#define SAVE_FORMAT_H

#include <stddef.h>
#include "../rules/types.h"

#define SAVE_MAGIC 0x48454152
#define SAVE_VERSION 3              // change this when Game changes
#define SAVE_BYTES offsetof(Game, changes)
#define SAVE_SPACE 32768

// Version 2 was the same up to the units, which it had fewer of.
#define OLD_MAX_UNITS 160
#define OLD_SAVE_BYTES ((offsetof(Game, units) + OLD_MAX_UNITS * sizeof(Unit) + 3) / 4 * 4)

typedef struct { uint32_t magic, version, bytes, sum; } SaveHeader;

_Static_assert(SAVE_BYTES + 16 <= SAVE_SPACE, "the game no longer fits in the save memory");

uint32_t save_sum(const Game *g, size_t bytes);
SaveHeader save_header(const Game *g);
bool save_matches(const SaveHeader *h, const Game *g);      // false: empty, damaged or from another version
bool save_open(const SaveHeader *h, Game *g);               // the same, but brings version 2 up to date

#endif
