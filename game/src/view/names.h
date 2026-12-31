// Names for players and cities. No N64 calls here.
#ifndef NAMES_H
#define NAMES_H

#include "../rules/city.h"

const char *player_name(const Game *g, int player);       // "You" for whoever is at the controller
const char *people_name(const Game *g, int player);
const char *traits_words(int people);       // "Fierce, Industrious"; good until the next call
const char *city_name(const Game *g, int city);
const char *terrain_name(const Tile *t);
void yield_words(char *out, int size, Yield y);     // "2 food 1 trade"
const char *good_name(int good);
const char *good_help(int good);        // what holding it does
const char *improve_name(const Tile *t);        // what the land is good for: a farm, a mine and so on
const char *built_name(const Tile *t);          // what workers have made there: that, or a trading post

#endif
