// What one person is doing: cursor, chosen unit, open screen. The functions take the
// person at the controller (Game.now) unless they say otherwise. No N64 calls here.
#ifndef PLAYER_H
#define PLAYER_H

#include "controls.h"
#include "land.h"
#include "menu.h"

#define NEWS_LINES 6
#define NEWS_SHOWN 2                // at a time, so that the map stays in view
#define NEWS_SECONDS 3.5f

typedef struct {
    Point dir, pan;             // screen directions held
    bool a, b, r, start, l, z;  // pressed this frame
    bool hurry;                 // B or Start held
} Input;

typedef enum {
    SCREEN_MAP, SCREEN_ORDERS, SCREEN_CITY, SCREEN_RESEARCH, SCREEN_GAME, SCREEN_RIVALS, SCREEN_CITIES, SCREEN_HELP,
    SCREEN_GOTO, SCREEN_LETTER, SCREEN_DISBAND, SCREEN_ENDING, SCREEN_WONDERS, SCREEN_GOVERNMENT,
    SCREEN_TALK                 // with one rival, from the list of them
} Screen;

// Where the chosen unit would go: the stick points, and A does it.
typedef enum { AIM_NONE, AIM_GO, AIM_BOARD, AIM_LAND, AIM_ATTACK, AIM_FAR, AIM_PEACE, AIM_NO } AimKind;     // from AIM_FAR on it cannot
typedef struct { uint8_t kind; Point at; } Aim;
typedef struct { Point at; Point way; } Walk;               // which way a unit last went, and where that brought it

typedef struct {
    Focus focus;
    float aside;                // 0 to 1: how far the map has moved over for the city or orders screen
    Stepper stepper, marker;    // marker: for the C-buttons on the city screen
    uint32_t passed_units[(MAX_UNITS + 31) / 32];       // visited this turn, as bits
    uint64_t passed_cities;
    int selected;               // unit, or -1
    bool from_book;             // the tree was opened from the menu, and goes back there
    float moving_on;            // seconds until the next city or unit comes, or 0
    Point aim;                  // the step on the map that A would take, or 0, 0
    Walk walks[MAX_UNITS];      // so that soldiers and scouts keep their direction to the next turn
    float asked;                // seconds since "Next turn?" came up, or 0
    bool quit;                  // back to the title
    uint8_t alarmed;            // rivals known to be building the Great Exhibition, as bits
    bool fallen;                // the loss of the last city has been told
    int events_seen;
    Event heard[MAX_EVENTS];    // what happened since this player last looked, for the news
    int heard_count;
    bool ended;                 // the ending has been shown
    uint8_t screen;
    int city, offer;            // the city or the player that a screen is about; offer: -1 if none
    int talk;                   // whom SCREEN_TALK is with
    int speaker;                // whose picture a letter shows, or -1
    Menu menu;
    char letter[2][MENU_WIDTH + 2];     // a message that waits for an answer
    char learned[MENU_WIDTH + 2];
    char news[NEWS_LINES][MENU_WIDTH + 2];
    int news_count;
    float news_time;
} Player;

void player_start(Player *p, const Game *g);                        // first unit selected
bool player_update(Player *p, Game *g, Input in, float dt);         // true: end the turn
Aim player_aim(const Player *p, const Game *g);                      // what the stick points at
bool player_asks(const Player *p);                                  // is "Next turn?" up
const char *player_hint(const Player *p, const Game *g);            // what the buttons do now
void player_info(const Player *p, const Game *g, char *out, int size);     // what is under the cursor
bool player_card(const Player *p, const Game *g, TileCard *out);         // the land under the cursor; false when hidden
LandView player_land(const Player *p, const Game *g);               // which tiles to mark now
Camera player_camera(const Player *p);                              // where the map looks
void player_hear(Player *p, const Game *g, int player);              // notes the events that concern a player
void player_news(Player *p, const Game *g);                         // before a turn: hears, then tells what happened
void player_tell(Player *p, const char *message);                   // adds a line to the news
#define BOOK_TABS 6
#define RIVALS_TAB 3                                                // counted from 1, as in Menu
const char *book_tab(int tab);                                      // the names along the top of the menu
const Menu *player_menu(const Player *p);                           // NULL if only the map is open

#endif
