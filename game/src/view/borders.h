// The lines around each people's land on the map. No N64 calls here.
#ifndef BORDERS_H
#define BORDERS_H

#include "../rules/types.h"

void borders_all(const Game *g);        // of a new map, at once
void borders_some(const Game *g);       // a few rows more each picture: nobody sees that it lags a little
int  border_at(int x, int y);           // the sides with a line, as bits in the order of SIDES in make_sprites.py; or 0
int  border_owner(int x, int y);        // whose color it has, where there is one

#endif
