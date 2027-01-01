// The Trade League. The first caravan of a people that trades in a foreign city opens an office there, which
// pays both sides a little each turn. With Economics, whoever has open offices in LEAGUE_PERCENT of all the
// cities that are not theirs, for enough turns, wins. A war shuts offices, but does not end them.
#ifndef LEAGUE_H
#define LEAGUE_H

#include "rules.h"

bool league_office(const Game *g, int player, int city);        // theirs is there, open or not
bool league_open(const Game *g, int player, int city);          // and they are at peace
int  league_offices(const Game *g, int player);                 // open ones
int  league_needed(const Game *g, int player);
bool league_leads(const Game *g, int player);                   // has enough of them to win, and Economics
bool league_near(const Game *g, int player);                   // has led long enough to worry the others, even if a war has shut some offices since
int  league_turns(const Game *g, int player);                   // still to go, once it leads
int  league_income(const Game *g, int player);                  // from its own offices, and from those in its cities
bool league_welcome(Game *g, int player, int city);             // opens an office; false if it had one
void league_take_turn(Game *g, int player);

#endif
