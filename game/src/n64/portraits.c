#include "portraits.h"

#include <libdragon.h>
#include "colors.h"
#include "../rules/types.h"

static sprite_t *leaders[PEOPLES + 1], *units[UNIT_TYPES];

static sprite_t *load(const char *name, int number)
{
    char path[32];
    snprintf(path, sizeof path, "rom:/%s%d.ci4.sprite", name, number);
    return sprite_load(path);
}

void portraits_init(void)
{
    for (int i = 0; i <= PEOPLES; i++) leaders[i] = load("face", i);
    for (int i = 0; i < UNIT_TYPES; i++) units[i] = load("person", i);
}

static void show(sprite_t *s, int team, int x, int y)
{
    static uint16_t *colors[UNIT_TYPES + PEOPLES + 1][SEATS];        // made when first needed
    int n = -1;
    for (int i = 0; i < UNIT_TYPES; i++) if (units[i] == s) n = i;
    for (int i = 0; i <= PEOPLES; i++) if (leaders[i] == s) n = UNIT_TYPES + i;
    if (!colors[n][team]) colors[n][team] = colors_for(sprite_get_palette(s), team);
    surface_t pixels = sprite_get_pixels(s);
    rdpq_set_mode_standard();
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_mode_alphacompare(1);
    rdpq_tex_upload_tlut(colors[n][team], 0, 16);
    rdpq_tex_blit(&pixels, x, y, NULL);
    rdpq_mode_tlut(TLUT_NONE);
}

void portrait_leader(int people, int x, int y) { show(leaders[people < PEOPLES ? people : PEOPLES], 0, x, y); }
void portrait_unit(int type, int team, int x, int y) { show(units[type], team, x, y); }
