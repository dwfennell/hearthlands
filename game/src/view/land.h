// Which tiles to mark: the land a city works, where a worker is needed, or what settlers would live from.
#ifndef LAND_H
#define LAND_H

#include "../rules/city.h"

typedef enum { LAND_PLAIN, LAND_CITY, LAND_WORK, LAND_SETTLE } LandMode;
typedef struct { uint8_t mode, city; Point around; } LandView;    // city: for LAND_CITY. around: for LAND_SETTLE, where they are or would go
typedef enum { MARK_NONE, MARK_WORKED, MARK_TO_DO, MARK_GIVES, MARK_GIVES_FAR } LandMark;       // the last two: only dots; far: out of reach of a new city

typedef struct {
    char name[28], built[24];       // "Forest, river", "Lumber camp, road"
    char user[28];                  // "Worked by Oakheart", or "In reach of Oakheart"
    Yield gives;
    uint8_t cover;                  // percent added to whoever defends there
} TileCard;

int  land_user(const Game *g, Point at);                    // the city whose people work it, or -1
bool land_card(const Game *g, Point at, TileCard *out);     // false if the player has not seen it
LandMark land_mark(const Game *g, LandView v, int x, int y);
Yield land_dots(const Game *g, LandView v, Point at);  // on a marked tile: what it brings in, or for a worker what building there would add
bool land_for_houses(const Game *g, Point at);          // beside a city's center
bool land_needs_work(const Game *g, Point at);          // worked by the player at the controller, but with no farm or mine

#endif
