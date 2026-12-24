// Roads: which cities they join, and where workers should lay more.
#ifndef ROADS_H
#define ROADS_H

#include "types.h"

void roads_update(Game *g);                                 // counts the cities each one is joined to
int  road_partner(const Game *g, int player, Point from);   // the nearest city to join to the one near `from`, or -1
bool road_step(const Game *g, int player, Point from, Point to, Point *next);   // the next tile of the easiest road
void roads_plan(const Game *g, int player);                 // picks the next road this player's workers should lay
bool road_wanted(int x, int y);                             // is this tile part of that plan, and still bare?

#endif
