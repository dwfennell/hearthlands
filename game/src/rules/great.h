// Great people. Temples, monuments, libraries, universities and wonders bring renown,
// and enough of it brings someone who can do one great thing.
#ifndef GREAT_H
#define GREAT_H

#include "types.h"

typedef enum { GREAT_STUDY, GREAT_BUILD, GREAT_TRADE, GREAT_USES } GreatUse;

int  great_renown(const Game *g, int player);           // gained each turn
int  great_needed(const Game *g, int player);           // for the next one
int  great_amount(const Game *g, GreatUse use);         // science, production or gold
bool great_can(const Game *g, int unit, GreatUse use);  // only in a city of their own
void great_use(Game *g, int unit, GreatUse use);        // and then they are gone
void great_take_turn(Game *g, int player);

#endif
