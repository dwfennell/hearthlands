// Settlers: moving, exploring, founding cities.
#ifndef UNITS_H
#define UNITS_H

#include "types.h"

int  unit_at(const Game *g, Point at);                      // active settler there, or -1
int  unit_move_cost(const Game *g, Point to);               // 1, 2, or 0 if it cannot enter
bool unit_move(Game *g, int settler, int dx, int dy);       // one step in 8 directions
bool unit_can_found(const Game *g, int settler);
int  unit_found(Game *g, int settler);                      // the new city's index, or -1
int  unit_next_waiting(const Game *g, int after);           // settler with moves left, or -1
void unit_reveal(Game *g, Point around, int range);

#endif
