#include "portraits.h"

#include <libdragon.h>
#include "colors.h"
#include "../rules/players.h"

typedef struct { sprite_t *sprite; uint16_t *colors[SEATS]; } Portrait;                // colors are made when first needed
static Portrait leaders[PEOPLES + 1], units[UNIT_TYPES], own_units[PEOPLES], techs[TECHS];

static Portrait load(const char *name, int number)
{
    char path[32];
    snprintf(path, sizeof path, "rom:/%s%d.ci4.sprite", name, number);
    return (Portrait){.sprite = sprite_load(path)};
}

void portraits_init(void)
{
    for (int i = 0; i <= PEOPLES; i++) leaders[i] = load("face", i);
    for (int i = 0; i < UNIT_TYPES; i++) units[i] = load("person", i);
    for (int i = 0; i < PEOPLES; i++) own_units[i] = load("ownface", i);
    for (int i = 0; i < TECHS; i++) techs[i] = load("idea", i);
}

static void show(Portrait *p, int team, int x, int y)
{
    if (!p->colors[team]) p->colors[team] = colors_for(sprite_get_palette(p->sprite), team);
    surface_t pixels = sprite_get_pixels(p->sprite);
    rdpq_set_mode_standard();
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_mode_alphacompare(1);
    rdpq_tex_upload_tlut(p->colors[team], 0, 16);
    rdpq_tex_blit(&pixels, x, y, NULL);
    rdpq_mode_tlut(TLUT_NONE);
}

void portrait_leader(int people, int x, int y) { show(&leaders[people < PEOPLES ? people : PEOPLES], 0, x, y); }
void portrait_unit(const Game *g, int type, int owner, int x, int y)
{
    const OwnUnit *own = own_unit(g, owner);
    show(own && own->type == type ? &own_units[own - OWN_UNIT] : &units[type], owner, x, y);
}
void portrait_tech(int tech, int x, int y) { show(&techs[tech], 0, x, y); }
