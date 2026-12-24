// What the player is doing: cursor, chosen unit, open screen. No N64 calls here.
#ifndef PLAYER_H
#define PLAYER_H

#include "controls.h"
#include "menu.h"

#define NEWS_LINES 4
#define NEWS_SECONDS 3.5f
#define HAND_OVER 0.35f         // seconds before the next unit takes over

typedef struct {
    Point dir, pan;             // screen directions held
    bool a, b, r, start, l, z;  // pressed this frame
    bool hurry;                 // B or Start held
} Input;

typedef enum {
    SCREEN_MAP, SCREEN_ORDERS, SCREEN_CITY, SCREEN_RESEARCH, SCREEN_GAME, SCREEN_RIVALS, SCREEN_CITIES, SCREEN_HELP,
    SCREEN_ATTACK, SCREEN_GOTO, SCREEN_LETTER, SCREEN_DISBAND, SCREEN_ENDING
} Screen;

typedef struct {
    Focus focus;
    Stepper stepper;
    uint32_t passed_units[(MAX_UNITS + 31) / 32];       // visited this turn, as bits
    uint64_t passed_cities;
    float rest;                 // time since the chosen unit ran out of moves
    int selected;               // unit, or -1
    bool too_far;               // the last step needed more moves than were left
    bool blocked_by_peace;
    bool quit;                  // back to the title
    uint8_t alarmed;            // rivals known to be building the Great Exhibition, as bits
    bool fallen;                // the loss of the last city has been told
    int events_seen;
    bool ended;                 // the ending has been shown
    uint8_t screen;
    int city, offer;            // the city or the player that a screen is about; offer: -1 if none
    Point target;
    Menu menu;
    char letter[2][MENU_WIDTH + 2];     // a message that waits for an answer
    char learned[MENU_WIDTH + 2];
    char news[NEWS_LINES][MENU_WIDTH + 2];
    int news_count;
    float news_time;
} Player;

void player_start(Player *p, const Game *g);                        // first unit selected
bool player_update(Player *p, Game *g, Input in, float dt);         // true: end the turn
const char *player_hint(const Player *p, const Game *g);            // what the buttons do now
void player_info(const Player *p, const Game *g, char *out, int size);     // what is under the cursor
void player_news(Player *p, const Game *g);                         // after a turn: what happened
const Menu *player_menu(const Player *p);                           // NULL if only the map is open

#endif
