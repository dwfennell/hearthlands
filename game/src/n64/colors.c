#include "colors.h"

#include <libdragon.h>
#include "../palette.h"

static bool same_color(uint16_t a, uint32_t rgb)
{
    return (a & 1) && abs((a >> 11 & 31) - (int)(rgb >> 19 & 31)) + abs((a >> 6 & 31) - (int)(rgb >> 11 & 31)) + abs((a >> 1 & 31) - (int)(rgb >> 3 & 31)) <= 2;
}

uint16_t *colors_for(const uint16_t *from, int team)
{
    static const uint32_t LIGHT[] = {PAL_TEAM0, PAL_TEAM1, PAL_TEAM2, PAL_TEAM3, PAL_TEAM4}, DARK[] = {PAL_TEAM0_DK, PAL_TEAM1_DK, PAL_TEAM2_DK, PAL_TEAM3_DK, PAL_TEAM4_DK};
    static const uint32_t ROOF[] = {PAL_ROOF0, PAL_ROOF1, PAL_ROOF2, PAL_ROOF3, PAL_ROOF0}, EAVES[] = {PAL_ROOF0_DK, PAL_ROOF1_DK, PAL_ROOF2_DK, PAL_ROOF3_DK, PAL_ROOF0_DK};
    uint16_t *to = malloc_uncached_aligned(8, 16 * sizeof *to);
    for (int i = 0; i < 16; i++) {
        uint32_t rgb = same_color(from[i], PAL_TEAM0) ? LIGHT[team] : same_color(from[i], PAL_TEAM0_DK) ? DARK[team]
            : same_color(from[i], PAL_ROOF0) ? ROOF[team] : same_color(from[i], PAL_ROOF0_DK) ? EAVES[team] : 0;
        to[i] = rgb ? (rgb >> 19 & 31) << 11 | (rgb >> 11 & 31) << 6 | (rgb >> 3 & 31) << 1 | 1 : from[i];
    }
    return to;
}
