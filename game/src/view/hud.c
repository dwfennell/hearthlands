#include "hud.h"

#include <libdragon.h>
#include "../rules/city.h"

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

static void draw_city(const City *c)
{
    char growth[24];
    int turns = city_turns_to_grow(c);
    if (turns > 0) snprintf(growth, sizeof growth, "Grows in %d", turns);
    else snprintf(growth, sizeof growth, "%s", turns == 0 ? "No room" : c->food < 0 ? "Starving" : "Not growing");
    rdpq_text_printf(NULL, FONT_ID, MARGIN, 240 - MARGIN, "Pop %d  Food %+d  %s", c->population, c->food, growth);
}

void hud_draw(const Game *g, Point cursor, const char *hint)
{
    static const rdpq_textparms_t RIGHT = {.width = WIDTH, .align = ALIGN_RIGHT};
    const Tile *t = &g->tiles[cursor.y][cursor.x];
    rdpq_text_printf(NULL, FONT_ID, MARGIN, MARGIN + 8, "Turn %d", g->turn);
    // The map number says which map this is, for reporting a problem with it.
    if (g->turn == 1) rdpq_text_printf(&RIGHT, FONT_ID, MARGIN, MARGIN + 8, "Map %lu", g->seed);
    if (t->seen && t->density) draw_city(&g->cities[t->city]);
    else rdpq_text_print(NULL, FONT_ID, MARGIN, 240 - MARGIN, place_name(t));
    rdpq_text_print(&RIGHT, FONT_ID, MARGIN, 240 - MARGIN, hint);
}

void hud_draw_title(uint32_t map_number)
{
    static const rdpq_textparms_t CENTER = {.width = WIDTH, .align = ALIGN_CENTER};
    rdpq_text_print(&CENTER, FONT_ID, MARGIN, 108, "H E A R T H L A N D S");
    rdpq_text_print(&CENTER, FONT_ID, MARGIN, 140, "Press Start");
    rdpq_text_printf(NULL, FONT_ID, MARGIN, 240 - MARGIN, "Map %lu", map_number);
}
