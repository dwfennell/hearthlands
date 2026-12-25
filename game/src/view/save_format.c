#include "save_format.h"

#include <string.h>
#include "../rules/map.h"

_Static_assert(OLD_PLAYER <= sizeof(Player_State) && OLD_TILE <= sizeof(Tile) && OLD_CITY <= sizeof(City) && OLD_UNIT <= sizeof(Unit)
               && OLD_PREFIX <= offsetof(Game, players) && OLD_PLAYERS <= sizeof ((Game *)0)->players / sizeof(Player_State)
               && OLD_MAP <= MAP_MAX && OLD_CITIES <= MAX_CITIES && OLD_UNITS_3 <= MAX_UNITS, "records only ever grow");

uint32_t save_sum(const void *data, size_t bytes)
{
    const uint8_t *at = data;
    uint32_t sum = 2166136261u;
    for (size_t i = 0; i < bytes; i++) sum = (sum ^ at[i]) * 16777619u;
    return sum;
}

// Moves records to where they are now, each with room for what has been added since.
// Everything only moves up, so the last goes first.
static size_t widen(Game *g, void *to, size_t end, size_t was, size_t now, int count, int room)
{
    uint8_t *from = (uint8_t *)g + end - count * was, *out = to;
    for (int i = room - 1; i >= 0; i--) {
        if (i < count) memmove(out + i * now, from + i * was, was);
        memset(out + i * now + (i < count ? was : 0), 0, now - (i < count ? was : 0));
    }
    return end - count * was;
}

bool save_open(const SaveHeader *h, Game *g)
{
    int units = h->version == 2 ? OLD_UNITS_2 : OLD_UNITS_3;
    size_t bytes = h->version == 2 ? OLD_SAVE_BYTES_2 : OLD_SAVE_BYTES_3, end = OLD_FIXED + units * OLD_UNIT;
    if (h->magic != SAVE_MAGIC || (h->version != 2 && h->version != 3) || h->bytes != bytes || h->sum != save_sum(g, bytes)) return false;
    end = widen(g, g->units, end, OLD_UNIT, sizeof(Unit), units, MAX_UNITS);
    end = widen(g, g->cities, end, OLD_CITY, sizeof(City), OLD_CITIES, MAX_CITIES);
    for (int y = MAP_MAX - 1; y >= 0; y--) end = widen(g, g->tiles[y], end, OLD_TILE, sizeof(Tile), y < OLD_MAP ? OLD_MAP : 0, MAP_MAX);
    end = widen(g, g->players, end, OLD_PLAYER, sizeof(Player_State), OLD_PLAYERS, sizeof g->players / sizeof *g->players);
    widen(g, g, end, OLD_PREFIX, offsetof(Game, players), 1, 1);
    if (h->version == 2) {
        g->unit_count = g->world;
        g->world = WORLD_LAND;
    }
    map_use(g);
    map_mark_sea(g);                                // which they did not say
    return true;
}
