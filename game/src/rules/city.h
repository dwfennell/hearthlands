// Cities: working the land, growing, shrinking, roads.
#ifndef CITY_H
#define CITY_H

#include "types.h"

int  city_store_size(int population);           // food needed for the next growth
void city_assign_workers(Game *g);              // every city; also refreshes their yields
void city_take_turn(Game *g, int city);         // eat, then grow or shrink
void roads_update(Game *g);

#endif
