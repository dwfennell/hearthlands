// Hints for a first game: each comes once, when what it is about first matters. No N64 calls here.
#ifndef TIPS_H
#define TIPS_H

#include "player.h"

#define TIP_WIDTH 38                // letters in a line
#define TIP_LINES 5

// About what is on the screen right now, and from TIP_BORDERS on about the whole realm: of those, one a turn.
typedef enum { TIP_NONE, TIP_FOUND, TIP_MOVE, TIP_CITY, TIP_GROW, TIP_STUDY, TIP_WORK, TIP_TURN,
               TIP_BORDERS, TIP_FULL, TIP_JOIN, TIP_MET, TIP_WAR, TIP_GOLD, TIP_WIN, TIPS } Tip;
typedef struct { char title[TIP_WIDTH + 1], lines[TIP_LINES][TIP_WIDTH + 1]; int count; bool cut; } TipCard;

Tip  tip_due(const Player *p, const Game *g);           // what to tell them now
void tip_told(Player *p, const Game *g, Tip tip);       // and never again in this game
void tip_card(TipCard *card, Tip tip);
void tips_start(void);                                  // a new game: all of them again, unless they are off

#endif
