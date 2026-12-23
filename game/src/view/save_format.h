// How a game is laid out in the cartridge's save memory. No N64 calls here.
#ifndef SAVE_FORMAT_H
#define SAVE_FORMAT_H

#include <stddef.h>
#include "../rules/types.h"

#define SAVE_VERSION 1              // change this when Game changes
#define SAVE_BYTES offsetof(Game, changes)
#define SAVE_SPACE 32768

typedef struct { uint32_t magic, version, bytes, sum; } SaveHeader;

_Static_assert(SAVE_BYTES + 16 <= SAVE_SPACE, "the game no longer fits in the save memory");

SaveHeader save_header(const Game *g);
bool save_matches(const SaveHeader *h, const Game *g);      // false: empty, damaged or from another version

#endif
