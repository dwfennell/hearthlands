// What the player is doing: cursor, selected settler, buttons. No N64 calls here.
#ifndef PLAYER_H
#define PLAYER_H

#include "controls.h"

typedef struct {
    Point dir, pan;             // screen directions held
    bool a, b, r, start;        // pressed this frame
} Input;

typedef struct {
    Focus focus;
    Stepper stepper;
    int selected;               // settler, or -1
    bool too_far;               // the last step needed more moves than were left
} Player;

void player_start(Player *p, const Game *g);                        // first settler selected
bool player_update(Player *p, Game *g, Input in, float dt);         // true: end the turn
const char *player_hint(const Player *p, const Game *g);            // what the buttons do now

#endif
