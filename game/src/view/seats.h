// The people around the console, who take turns at it. No N64 calls here.
//
// A round goes: each person moves and ends their turn; then the world moves; then
// game_next_person and seats_begin_turn start the next round.
#ifndef SEATS_H
#define SEATS_H

#include "player.h"

typedef struct { Player people[MAX_PLAYERS]; } Seats;

void seats_start(Seats *s, Game *g);            // a new or a loaded game
bool seats_end_turn(Seats *s, Game *g);         // true: everyone has moved, now the world does
void seats_begin_turn(Seats *s, Game *g);       // tells the person now at it what they missed

#endif
