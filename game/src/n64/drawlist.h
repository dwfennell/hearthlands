// Draws many 32-pixel wide, 16-color pictures quickly. The commands for the graphics
// chip are written to memory here and sent in one go, which takes a fraction of the
// time that one library call for each of them does.
#ifndef DRAWLIST_H
#define DRAWLIST_H

#include <libdragon.h>

#define PICTURE_W 32

// Copy mode with a palette must be on. Twice as big: standard mode, and everything grows away
// from the middle of the screen.
void drawlist_begin(bool twice);
// Pictures are drawn in the order given. `colors` is 16 of them; pixels and colors
// must be at a multiple of 8 bytes and stay as they are. What is outside the screen is cut off.
void drawlist_add(const void *pixels, const uint16_t *colors, int height, int x, int y);
void drawlist_end(void);            // sends it off

#endif
