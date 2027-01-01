// How the world stands: every so often, who has the most land and who may win. Only what this
// person could look up. No N64 calls here.
#ifndef STANDINGS_H
#define STANDINGS_H

#include "menu.h"

#define STANDINGS_EVERY 25          // turns
#define STANDINGS_FROM 50           // sooner than this, who leads says nothing about who wins
#define WELL_AHEAD 8                // percent of the land more than the next. Four in five of those win; of those less far ahead, half

bool standings_due(const Game *g);                  // on this turn, with somebody to compare with
void menu_standings(Menu *m, const Game *g);

#endif
