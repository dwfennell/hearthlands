// The first screen: carry on, or set up a new game. No N64 calls here.
#ifndef TITLE_H
#define TITLE_H

#include "player.h"

#define MAP_NUMBERS 99999

typedef enum { TITLE_WAITING, TITLE_CONTINUE, TITLE_NEW } TitleChoice;
typedef struct {
    Menu menu;
    Stepper stepper;
    int rivals, difficulty, world;
    uint32_t map;
    bool sure;                      // asking whether to replace the saved game
    bool saved;                     // there is a game to carry on
} Title;

void title_start(Title *t, bool saved, uint32_t map);
TitleChoice title_update(Title *t, Input in, uint32_t random, float dt);

#endif
