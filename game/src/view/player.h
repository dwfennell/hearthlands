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
    Point dir, pan;             // screen directions held: the stick or the D-pad, and the C-buttons
    Point pad;                  // the D-pad alone, which has its own work on the map
    bool a, b, r, start, l, z;  // pressed this frame
    bool hurry;                 // B or Start held
} Input;

typedef enum {
    SCREEN_MAP, SCREEN_ORDERS, SCREEN_CITY, SCREEN_RESEARCH, SCREEN_GAME, SCREEN_RIVALS, SCREEN_CITIES, SCREEN_HELP,
    SCREEN_LETTER, SCREEN_DISBAND, SCREEN_ENDING, SCREEN_WONDERS, SCREEN_GOVERNMENT,
    SCREEN_WORLD, SCREEN_STANDINGS,
    SCREEN_HISTORY,             // behind the world, with Z
    SCREEN_TALK                 // with one rival, from the list of them
} Screen;

// Where the chosen unit would go: the stick points, and A does it.
typedef enum {
    AIM_NONE, AIM_GO, AIM_BOARD, AIM_LAND, AIM_ATTACK,
    AIM_LOOK,                   // a plane, over that place
    AIM_FAR, AIM_PEACE, AIM_NO, // from here on it cannot
    AIM_PASS,                   // one of its own is there, so only past it
    AIM_FULL,                   // no room for another plane
    AIM_BORDER                  // land that is closed to them
} AimKind;
typedef struct { uint8_t kind; Point at; } Aim;

#define PLAN_STEPS 8
typedef struct {
    Point step[PLAN_STEPS];     // each from the one before, on the map. A plane has a single long one
    uint8_t count;
    bool again;                 // only the last direction once more: another push of the stick replaces it
} Plan;
typedef struct { Point at; Plan plan; } Walk;               // the way a unit still has to go, and where it stood then

typedef struct {
    Focus focus;
    bool close;                 // the map is shown twice as big
    Point pad;                  // held since the last frame
    float aside;                // 0 to 1: how far the map has moved over for the city or orders screen
    Stepper stepper, marker;    // marker: for the C-buttons on the city screen
    uint32_t passed_units[(MAX_UNITS + 31) / 32];       // visited this turn, as bits
    uint64_t passed_cities;
    int selected;               // unit, or -1
    bool built;                 // the city screen shows what stands there, not what it could make
    bool from_book;             // the tree was opened from the menu, and goes back there
    bool from_end;              // the history was opened from the ending, and goes back there
    uint8_t show;               // what the history draws: a Show
    float moving_on;            // seconds until the next city or unit comes, or 0
    Plan plan;                  // the way that A would go
    bool pushed;                // the stick has made its step, and has not been let go since
    Walk walks[MAX_UNITS];      // so that units keep their way to the next turn
    float asked;                // seconds since "Next turn?" came up, or 0
    float unasked;              // seconds until a city that opened by itself takes A
    bool quit;                  // back to the title
    bool fallen;                // the loss of the last city has been told
    int events_seen;
    Event heard[MAX_EVENTS];    // what happened since this player last looked, for the news
    int heard_count;
    bool ended;                 // the ending has been shown
    int stood;                  // the turn of the last standings they were shown
    uint8_t screen;
    uint8_t tip;                // a Tip that lies over everything until they go on, or 0
    float tip_time;             // how long it has been there
    int taught;                 // the turn of the last one about the realm
    uint8_t made[MAX_CITIES];   // what each city has finished since its last orders, or ITEM_NONE
    int city, offer;            // the city or the player that a screen is about; offer: -1 if none
    bool demand;                // what they want is gold
    int talk;                   // whom SCREEN_TALK is with
    uint8_t warned[MAX_PLAYERS];    // who has come close to winning: the Warnings this player has had
    uint64_t alarmed;           // cities with an enemy near, as bits
    int war_from, war_why;      // a rival that has just declared war, or -1, and its WarCause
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
Aim player_aim(const Player *p, const Game *g);                      // what the stick points at: the end of the plan
int player_way(const Player *p, const Game *g, Point places[PLAN_STEPS], int *today);     // how many places the plan leads to, and how many of them this turn
bool player_asks(const Player *p);                                  // is "Next turn?" up
const char *player_hint(const Player *p, const Game *g);            // what the buttons do now
void player_info(const Player *p, const Game *g, char *out, int size);     // what is under the cursor
bool player_card(const Player *p, const Game *g, TileCard *out);         // the land under the cursor; false when hidden
LandView player_land(const Player *p, const Game *g);               // which tiles to mark now
Camera player_camera(const Player *p);                              // where the map looks
void player_hear(Player *p, const Game *g, int player);              // notes the events that concern a player
void player_news(Player *p, const Game *g);                         // before a turn: hears, then tells what happened
void player_tell(Player *p, const char *message);                   // adds a line to the news
#define BOOK_TABS 7
#define WORLD_TAB 2
#define RIVALS_TAB 4                                                // counted from 1, as in Menu
const char *book_tab(int tab);                                      // the names along the top of the menu
int player_made(const Player *p, const Game *g);                    // what the city on the screen has just finished, or ITEM_NONE
const Menu *player_menu(const Player *p);                           // NULL if only the map is open

#endif
