// How a player rules. Each government is good at one thing and pays for it with another.
// To add one: its name in types.h and a line in GOVERNMENT_TABLE.
#ifndef GOVERNMENT_H
#define GOVERNMENT_H

#include "rules.h"

int  government_of(const Game *g, int player);              // what counts now: a chiefdom during unrest
bool government_unrest(const Game *g, int player);          // nothing is made or learned
int  government_unrest_turns(const Game *g, int player);
int  government_percent(const Game *g, int player, Effect e);       // more, or less
int  government_free_units(const Game *g, int player);      // for each city
bool government_can_change(const Game *g, int player, int to);
bool government_change(Game *g, int player, int to);
void government_take_turn(Game *g, int player);             // after everything else in the player's turn

#endif
