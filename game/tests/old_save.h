// A game as it lay in the save memory before there were slots: version 3, or 2 with fewer units.
#ifndef OLD_SAVE_H
#define OLD_SAVE_H
#include <string.h>
#include "../src/view/save_format.h"

// Takes out of a game all that nobody had heard of then.
static inline void before_all_that(Game *g)
{
    memset(g->wonders, 0, sizeof g->wonders);
    for (int i = 0; i < MAX_CITIES; i++) memset((uint8_t *)&g->cities[i] + OLD_CITY, 0, sizeof(City) - OLD_CITY);
    memset(g->late_wonders, 0, sizeof g->late_wonders);
    for (int p = 0; p < MAX_PLAYERS; p++) g->players[p].goods = g->players[p].greats = g->players[p].renown = g->players[p].government = g->players[p].becoming = g->players[p].changing = g->players[p].wary = g->players[p].aim = 0;
    for (int p = 0; p < MAX_PLAYERS; p++) { memset(g->players[p].warmth, 0, sizeof g->players[p].warmth); memset(g->players[p].deed, 0, sizeof g->players[p].deed); g->players[p].offers &= 15; }
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g->tiles[y][x].good = g->tiles[y][x].hut = g->tiles[y][x].camp = g->tiles[y][x].post = g->tiles[y][x].late = 0;
    for (int i = 0; i < g->unit_count; i++) if (g->units[i].owner == WILD) memset(&g->units[i], 0, sizeof g->units[i]);
}

static inline uint8_t *old_records(uint8_t *to, const void *from, size_t was, size_t now, int count)
{
    for (int i = 0; i < count; i++) memcpy(to + i * was, (const uint8_t *)from + i * now, was);
    return to + count * was;
}

static inline SaveHeader old_save(const Game *g, int version, uint8_t *out)
{
    size_t bytes = version == 2 ? OLD_SAVE_BYTES_2 : OLD_SAVE_BYTES_3;
    memset(out, 0, bytes);
    uint8_t *to = old_records(out, g, OLD_PREFIX, 0, 1);
    to = old_records(to, g->players, OLD_PLAYER, sizeof(Player_State), OLD_PLAYERS);
    for (int y = 0; y < OLD_MAP; y++) to = old_records(to, g->tiles[y], OLD_TILE, sizeof(Tile), OLD_MAP);
    to = old_records(to, g->cities, OLD_CITY, sizeof(City), OLD_CITIES);
    old_records(to, g->units, OLD_UNIT, sizeof(Unit), version == 2 ? OLD_UNITS_2 : OLD_UNITS_3);
    if (version == 2) {                             // which counted its units in a byte
        ((Game *)out)->world = g->unit_count;
        ((Game *)out)->unit_count = 0;
    }
    return (SaveHeader){SAVE_MAGIC, version, bytes, save_sum(out, bytes)};
}
#endif
