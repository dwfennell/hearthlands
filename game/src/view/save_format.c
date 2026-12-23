#include "save_format.h"

SaveHeader save_header(const Game *g)
{
    const uint8_t *bytes = (const uint8_t *)g;
    uint32_t sum = 2166136261u;
    for (size_t i = 0; i < SAVE_BYTES; i++) sum = (sum ^ bytes[i]) * 16777619u;
    return (SaveHeader){0x48454152, SAVE_VERSION, SAVE_BYTES, sum};
}

bool save_matches(const SaveHeader *h, const Game *g)
{
    SaveHeader want = save_header(g);
    return h->magic == want.magic && h->version == want.version && h->bytes == want.bytes && h->sum == want.sum;
}
