// What saves held before games had a history: five parts, and no more. Returns the bytes used, or 0 if they do not fit.
#ifndef FIRST_PARTS_H
#define FIRST_PARTS_H

#include <stddef.h>
#include "../src/rules/map.h"
#include "../src/view/pack.h"

static inline size_t pack_first_parts(Game *g, uint8_t *out, size_t room)
{
    int across = g->size ? g->size : MAP_SIZE;
    PackPart parts[] = {{g, offsetof(Game, players), 1}, {g->players, sizeof(Player_State), SEATS}, {g->tiles, sizeof(Tile), across * across, across, MAP_MAX - across},
                        {g->cities, sizeof(City), g->city_count}, {g->units, sizeof(Unit), g->unit_count}};
    return pack(parts, 5, out, room);
}

#endif
