// The land nobody rules: villages with a gift for the first to come by, and camps that
// send out raiders until someone clears them. Raiders belong to WILD, a player with no
// cities, no turn of its own and no say in who wins.
#ifndef WILD_H
#define WILD_H

#include "types.h"

typedef enum { GIFT_GOLD, GIFT_MAP, GIFT_IDEAS, GIFT_SOLDIERS, GIFTS } Gift;

void wild_place(Game *g, const Point *starts, int count);       // on a new map
void wild_enter(Game *g, int unit);                             // someone has stepped onto a tile
bool wild_step(Game *g, bool *ready, uint16_t *index);          // the raiders' turn, one at a time; false when done
bool wild_guard(const Game *g, const Unit *u);                  // holds a camp, and stays there
int wild_guard_type(const Game *g);                             // what kind holds them at this time of the game

#endif
