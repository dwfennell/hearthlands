// The text on top of the map.
#ifndef HUD_H
#define HUD_H

#include "view_types.h"

void hud_init(void);
void hud_draw_title(uint32_t map_number);
void hud_draw(const Game *g, Point cursor, const char *hint);

#endif
