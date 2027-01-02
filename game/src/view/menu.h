// A list to pick from, and the screens made from it. No N64 calls here: these
// only decide the words. hud.c draws them.
#ifndef MENU_H
#define MENU_H

#include "../rules/caravan.h"

#define MENU_WIDTH 46               // letters that fit in a panel
#define MENU_ROWS 10                // lines shown at once
#define MENU_LINES 64               // all that one city could make, and more
#define MENU_TRIPS 4

typedef struct { char text[MENU_WIDTH + 2]; int16_t value; bool on; } MenuLine;
typedef struct {
    char title[MENU_WIDTH + 2], info[2][MENU_WIDTH + 2], note[MENU_WIDTH + 2], foot[MENU_WIDTH + 2];
    char about[4][MENU_WIDTH + 2];  // more on the chosen line, below the list; only in the book
    MenuLine lines[MENU_LINES];
    int count, at, top;
    uint8_t team;                   // whose color the panel has
    uint8_t tab;                    // 1 + its place in the book that L opens, or 0 for a panel of its own
    uint8_t column;                 // letters before the second part of a line, which comes after a tab
    uint8_t chart;                  // 1 + the Show that the history draws, or 0 for any other page
    Trip trips[MENU_TRIPS];         // for a caravan's
    uint8_t trip_count;
} Menu;

void menu_clear(Menu *m, const char *title);        // keeps the place in the list
void menu_add(Menu *m, int value, bool on, const char *format, ...) __attribute__((format(printf, 4, 5)));
void menu_move(Menu *m, int by);
int  menu_value(const Menu *m);                     // of the chosen line, or -1 if it is empty or off

typedef enum {
    DO_FOUND, DO_IMPROVE, DO_ROAD, DO_AUTO, DO_FORTIFY, DO_SKIP, DO_HEAL, DO_UPGRADE, DO_UPGRADE_ALSO, DO_DISBAND, DO_FORT,
    DO_WAKE, DO_POST, DO_HELP, DO_STUDY, DO_BUILD, DO_RAIL, DO_JOIN, DO_TRADE, DO_TRIP,        // and up: a caravan's trips
    DO_ATTACK = 32,        // and up: 32 + the place around the unit, 5x5
    DO_CARGO = 100                  // and up: 100 + the unit aboard
} UnitAction;
typedef enum { TALK_PEACE, TALK_WAR, TALK_GIFT, TALK_ALLY, TALK_LEAVE, TALK_JOIN } TalkAction;          // TALK_JOIN and up: + whom to fight
typedef enum { GAME_RESEARCH, GAME_FOCUS, GAME_GOVERNMENT, GAME_NEXT, GAME_WORK, GAME_MUSIC, GAME_SOUNDS, GAME_HINTS, GAME_TITLE } GameAction;

void menu_orders(Menu *m, const Game *g, int unit);
void menu_city(Menu *m, const Game *g, int city);
void menu_built(Menu *m, const Game *g, int city);      // what stands there, and how many people each has room for
void menu_research(Menu *m, const Game *g, const char *news);
void menu_world(Menu *m, const Game *g);         // the words around the picture, see world_map.h
void menu_rivals(Menu *m, const Game *g);
#define TALK_WIDTH 39
void menu_talk(Menu *m, const Game *g, int other);      // what can be said to a rival
void menu_wonders(Menu *m, const Game *g);       // who has each, or what it needs
void menu_government(Menu *m, const Game *g);
void menu_cities(Menu *m, const Game *g);
void menu_game(Menu *m, const Game *g);
void menu_help(Menu *m);                         // the topics; help.h has their pages
void menu_ending(Menu *m, const Game *g);
Point action_target(const Game *g, int unit, int action);   // for DO_ATTACK and up

#endif
