// Names for players and cities. No N64 calls here.
#ifndef NAMES_H
#define NAMES_H

#include "../rules/types.h"

const char *player_name(const Game *g, int player);       // "You" for whoever is at the controller
const char *people_name(const Game *g, int player);
const char *city_name(const Game *g, int city);
const char *land_name(const Game *g, const Tile *t);
const char *improve_name(const Tile *t);        // what a worker would make there

#endif
