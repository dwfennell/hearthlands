// How the peoples get along: feelings, gifts, demands and alliances.
#ifndef TIES_H
#define TIES_H

#include "types.h"

typedef enum { MOOD_HOSTILE, MOOD_COOL, MOOD_NEUTRAL, MOOD_FRIENDLY, MOOD_ALLY } Mood;
#define FRIENDLY_FROM 4                 // feelings go from -8 to 8
#define COOL_BELOW 0
#define HOSTILE_BELOW -2

int  ties_feeling(const Game *g, int player, int about);        // what a rival thinks of someone
Mood ties_mood(const Game *g, int player, int about);
const char *ties_reason(const Game *g, int player, int about);  // what matters most in it, as a sentence
void ties_warm(Game *g, int player, int about, int by);         // something was done that they will remember for a while
void ties_remember(Game *g, int player, int about, Deed what);  // for good, or until something worse, or something else long after
Deed ties_deed(const Game *g, int player, int about);
int  ties_deed_turn(const Game *g, int player, int about);     // about when
void ties_fade(Game *g, int player);                            // each turn

int  ties_gift_price(const Game *g, int from, int to);
bool ties_content(const Game *g, int who, int with);             // a gift would change nothing
bool ties_give(Game *g, int from, int to);

int  ties_ally(const Game *g, int player);                      // or -1: nobody has more than one
bool ties_allied(const Game *g, int a, int b);
bool ties_welcome(const Game *g, int host, int guest);      // a friend or an ally, whatever armies stand where: may walk through
bool ties_ally_allowed(const Game *g, int a, int b);            // at peace, neither has an ally, and neither has left the other before
void ties_ally_make(Game *g, int a, int b);
void ties_ally_end(Game *g, int by, int with);                  // a treaty follows

int  ties_crowds(const Game *g, int founder, Point at);         // who would not like a new city there, as bits
void ties_founded(Game *g, int founder, Point at);              // and now it stands

// A rival that would like a war may ask a person for gold first.
bool ties_demands(const Game *g, int rival, int person);
void ties_demand(Game *g, int rival, int person);
int  ties_demand_price(const Game *g, int person);              // 0 for those with too little to bother
void ties_demand_answer(Game *g, int rival, int person, bool pay);

#endif
