#include "save_format.h"

#include <string.h>
#include "../rules/map.h"

uint32_t save_sum(const Game *g, size_t bytes)
{
    const uint8_t *data = (const uint8_t *)g;
    uint32_t sum = 2166136261u;
    for (size_t i = 0; i < bytes; i++) sum = (sum ^ data[i]) * 16777619u;
    return sum;
}

SaveHeader save_header(const Game *g) { return (SaveHeader){SAVE_MAGIC, SAVE_VERSION, SAVE_BYTES, save_sum(g, SAVE_BYTES)}; }

bool save_matches(const SaveHeader *h, const Game *g)
{
    SaveHeader want = save_header(g);
    return h->magic == want.magic && h->version == want.version && h->bytes == want.bytes && h->sum == want.sum;
}

bool save_open(const SaveHeader *h, Game *g)
{
    if (save_matches(h, g)) { map_mark_sea(g); return true; }          // older saves did not say
    if (h->magic != SAVE_MAGIC || h->version != 2 || h->bytes != OLD_SAVE_BYTES || h->sum != save_sum(g, OLD_SAVE_BYTES)) return false;
    memset(&g->units[OLD_MAX_UNITS], 0, (MAX_UNITS - OLD_MAX_UNITS) * sizeof(Unit));
    g->unit_count = g->world;
    g->world = WORLD_LAND;
    map_mark_sea(g);
    return true;
}
