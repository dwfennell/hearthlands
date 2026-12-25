#ifndef GAME_H
#define GAME_H

#include "types.h"

// Who plays, and where. In people, a People for each player, or ANYONE.
// size: tiles across, or 0 for the usual.
// The first of the players are humans (0 counts as 1), the rest are rivals.
typedef struct { uint32_t seed; int players, difficulty; World world; uint8_t people[MAX_PLAYERS]; int humans, size; } GameSetup;
void game_setup_with(Game *g, const GameSetup *s);
void game_new(Game *g, uint32_t seed);      // alone on a new map, with two settlers
void game_setup_world(Game *g, uint32_t seed, int players, int difficulty, World world);
void game_setup(Game *g, uint32_t seed, int players, int difficulty);       // player 0 is the human

// Each person moves in turn; then the world does.
bool game_next_person(Game *g);             // on to whoever has not moved yet; false if everyone has
int  game_people(const Game *g);            // how many people are still at it

// A turn, in small parts so the picture can keep moving. First standing orders are
// carried out, then the rivals move, then the world does.
typedef enum { TURN_ORDERS, TURN_RIVALS, TURN_CITIES, TURN_PLAYERS, TURN_ROADS, TURN_WORKERS, TURN_FINISH, TURN_DONE } TurnPhase;
typedef struct { uint8_t phase; bool ready; uint16_t index, unit; } TurnWork;
void turn_start(Game *g, TurnWork *w);
bool turn_step(Game *g, TurnWork *w);       // false once the turn is over
void game_end_turn(Game *g);                // all of it at once

#endif
