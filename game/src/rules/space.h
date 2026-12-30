// The space race: one launch site for each people, three parts that any of their
// cities can make, and then a ship that is on its way for some turns. Whoever takes
// the city with the launch site ends it.
#ifndef SPACE_H
#define SPACE_H

#include "rules.h"

int  space_city(const Game *g, int player);             // the one with their launch site, or -1
Point space_spot(const Game *g, int city);              // where in that city it stands: past its wonders
bool space_has(const Game *g, int player, int part);
int  space_count(const Game *g, int player);            // parts that are ready
bool space_flying(const Game *g, int player);
int  space_turns(const Game *g, int player);            // until it arrives
bool space_arrived(const Game *g, int player);
void space_built(Game *g, int player, int city);        // the launch site: all who know them see where it is
void space_add(Game *g, int player, int part);          // with the last one, the ship leaves
void space_take_turn(Game *g, int player);
void space_lost(Game *g, int player);                   // the ship, or all the parts of it
bool space_made_elsewhere(const Game *g, int city, int item);       // another of their cities is making the same

#endif
