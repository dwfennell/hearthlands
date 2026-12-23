#include "hud.h"

#include <libdragon.h>

#define FONT_ID 1
#define MARGIN 16           // TVs can hide the edges of the picture
#define WIDTH (320 - 2 * MARGIN)

void hud_init(void)
{
    rdpq_font_t *font = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO);
    rdpq_font_style(font, 0, &(rdpq_fontstyle_t){
        .color = RGBA32(255, 255, 255, 255), .outline_color = RGBA32(0, 0, 0, 255)});
    rdpq_text_register_font(FONT_ID, font);
}

static const char *place_name(const Tile *t)
{
    static const char *NAMES[] = {"Ocean", "Shore", "Grassland", "Plains", "Forest", "Hills", "Mountains"};
    if (!t->seen) return "";
    return t->river ? "River" : NAMES[t->terrain];
}

void hud_draw(const Game *g, Point cursor, const char *hint)
{
    static const rdpq_textparms_t RIGHT = {.width = WIDTH, .align = ALIGN_RIGHT};
    rdpq_text_printf(NULL, FONT_ID, MARGIN, MARGIN + 8, "Turn %d", g->turn);
    rdpq_text_print(NULL, FONT_ID, MARGIN, 240 - MARGIN, place_name(&g->tiles[cursor.y][cursor.x]));
    rdpq_text_print(&RIGHT, FONT_ID, MARGIN, 240 - MARGIN, hint);
}
