// How a game was laid out in the cartridge's save memory. No N64 calls here.
#ifndef SAVE_FORMAT_H
#define SAVE_FORMAT_H

#include <stddef.h>
#include "../rules/types.h"

#define SAVE_MAGIC 0x48454152
#define SAVE_SPACE 32768

// Before there were slots, the whole game lay there as it was in memory. These are the
// sizes it had then: version 3, and version 2, which had fewer units. They never change.
#define OLD_PREFIX 24
#define OLD_PLAYER 40
#define OLD_PLAYERS 4
#define OLD_TILE 6
#define OLD_MAP 48
#define OLD_CITY 30
#define OLD_CITIES 48
#define OLD_UNIT 11
#define OLD_UNITS_2 160
#define OLD_UNITS_3 480
#define OLD_FIXED (OLD_PREFIX + OLD_PLAYERS * OLD_PLAYER + OLD_MAP * OLD_MAP * OLD_TILE + OLD_CITIES * OLD_CITY)
#define OLD_SAVE_BYTES_2 ((OLD_FIXED + OLD_UNITS_2 * OLD_UNIT + 3) / 4 * 4)
#define OLD_SAVE_BYTES_3 ((OLD_FIXED + OLD_UNITS_3 * OLD_UNIT + 3) / 4 * 4)

typedef struct { uint32_t magic, version, bytes, sum; } SaveHeader;

uint32_t save_sum(const void *data, size_t bytes);
// `g` holds the old bytes from its start on, and becomes a game of today. False: empty or damaged.
bool save_open(const SaveHeader *h, Game *g);

#endif
