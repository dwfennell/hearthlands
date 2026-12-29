// Pictures are drawn in the first player's colors. This makes the others'.
#ifndef COLORS_H
#define COLORS_H

#include <stdint.h>

uint16_t *colors_for(const uint16_t *from, int team);       // a new copy of 16 colors, aligned for the graphics chip

#endif
