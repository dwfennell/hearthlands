// The first screen: carry on, or set up a new game. No N64 calls here.
#ifndef TITLE_H
#define TITLE_H

#include "player.h"
#include "slots.h"

#define MAP_NUMBERS 99999
#define TITLE_WIDTH 30              // letters that fit in a line

typedef enum { TITLE_WAITING, TITLE_CONTINUE, TITLE_NEW } TitleChoice;
typedef struct {
    Menu menu;
    Stepper stepper;
    int rivals, difficulty, world;
    uint32_t map;
    SlotInfo saved[SLOTS];
    int newest;                     // slot, or -1
    int slot;                       // once chosen: the one to carry on, or for the new game
    bool full;                      // asking which saved game to replace
} Title;

void title_start(Title *t, const SlotInfo saved[SLOTS], int newest, uint32_t map);
TitleChoice title_update(Title *t, Input in, uint32_t random, float dt);

#endif
