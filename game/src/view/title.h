// The first screens: carry on, or set up a new game. No N64 calls here.
#ifndef TITLE_H
#define TITLE_H

#include "../rules/game.h"
#include "player.h"
#include "slots.h"

#define MAP_NUMBERS 99999
#define TITLE_WIDTH 35              // letters that fit in a line
#define SETUP_VALUE 12              // on the setup page: letters before the second part of a line,
#define SETUP_ROOM 14               // and in it
#define SETUP_ROWS 11               // with everyone there
#define PEOPLE_ROOM 174             // on the page about the peoples: pixels for what one is good at

typedef enum { TITLE_WAITING, TITLE_CONTINUE, TITLE_NEW, TITLE_DELETE } TitleChoice;
typedef enum { PAGE_GAMES, PAGE_SETUP, PAGE_REPLACE, PAGE_DELETE, PAGE_PEOPLES } TitlePage;
typedef struct {
    Menu menu;
    Stepper stepper;
    uint8_t page;                   // a TitlePage
    int humans, rivals, difficulty, world, size;       // size: 0 for the usual, or MAP_LARGE
    uint8_t people[MAX_PLAYERS];    // a People for each, humans first; rivals can be ANYONE
    uint32_t map;
    SlotInfo saved[SLOTS];
    int chooser;                    // on the page about the peoples: the player it is for
    int newest;                     // slot, or -1
    int slot;                       // once chosen: the one to carry on or delete, or for the new game
} Title;

void title_start(Title *t, const SlotInfo saved[SLOTS], int newest, uint32_t map);
void title_saves(Title *t, const SlotInfo saved[SLOTS], int newest);     // back to the list, after a game was deleted
void title_open(Title *t, TitlePage page);
TitleChoice title_update(Title *t, Input in, uint32_t random, float dt);
int title_shown(const Title *t);            // the people to show: a People, or ANYONE
int title_seat(const Title *t, int row);    // the player a line is about, or -1; among the peoples, who has that one
typedef struct { const char *title, *name; } Leader;
extern const Leader LEADERS[PEOPLES];
GameSetup title_game(const Title *t);       // what was set up

#endif
