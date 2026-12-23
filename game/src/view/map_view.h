// Draws the map with 16-color sprites, back to front.
#ifndef MAP_VIEW_H
#define MAP_VIEW_H

#include "view_types.h"

void map_view_init(void);
// The frame must already be attached. `anims` may be NULL. The cursor turns red
// while it holds a settler.
void map_view_draw(const Game *g, Camera cam, Point cursor, bool holding, const BuildAnims *anims);
void map_view_draw_blank(void);             // fog everywhere, for the title screen

#endif
