// Which tiles to mark: the land a city works, or where a worker is needed.
#ifndef LAND_H
#define LAND_H

#include "../rules/city.h"

typedef enum { LAND_PLAIN, LAND_CITY, LAND_WORK } LandMode;
typedef struct { uint8_t mode, city; } LandView;        // city: for LAND_CITY
typedef enum { MARK_NONE, MARK_WORKED, MARK_TO_DO } LandMark;

typedef struct {
    char name[28], built[24];       // "Forest, river", "Lumber camp, road"
    char user[28];                  // "Worked by Oakheart"
    Yield gives;
    uint8_t cover;                  // percent added to whoever defends there
} TileCard;

int  land_user(const Game *g, Point at);                    // the city whose people work it, or -1
bool land_card(const Game *g, Point at, TileCard *out);     // false if the player has not seen it
LandMark land_mark(const Game *g, LandView v, int x, int y);
bool land_for_houses(const Game *g, Point at);          // beside a city's center
bool land_needs_work(const Game *g, Point at);          // worked by the player at the controller, but no farm or no road
Yield land_work_gives(const Tile *t);                   // what the next job there would add

#endif
