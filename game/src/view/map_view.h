// Draws the map with 16-color sprites, back to front.
#ifndef MAP_VIEW_H
#define MAP_VIEW_H

#include "view_types.h"

void map_view_init(void);
// The frame must already be attached. `anim` may be NULL.
void map_view_draw(const Game *g, Camera cam, Point cursor, const BuildAnim *anim);

#endif
