// Planes: they wait in a city or on a carrier, fly out once a turn, and come back. No N64 calls.
#ifndef AIR_H
#define AIR_H

#include "combat.h"
#include "types.h"

typedef enum { AIR_NO, AIR_STRIKE, AIR_LAND, AIR_LOOK, AIR_FAR, AIR_FULL, AIR_PEACE, AIR_TIRED } AirTrip;

bool air_base(const Game *g, int player, Point at, Point *base);        // a city or carrier of theirs there; base: where planes stand
int  air_count(const Game *g, Point base);                  // planes that wait there
int  air_room(const Game *g, Point base);                   // how many can
AirTrip air_trip(const Game *g, int unit, Point to);        // what flying there would be
FightResult air_fly(Game *g, int unit, Point to);           // does it; FIGHT_NONE unless it struck
int  air_guns(const Game *g, int player, Point at, int *shooter);       // the best they have there against planes, or 0; shooter: a unit, or -1 for guns
int  air_danger(const Game *g, int unit, Point at);         // damage it can expect there, or HEALTH if it might not come back
void air_shot_back(Game *g, int unit, int player, Point at);            // after a strike on them; the plane may be lost
void air_ground(Game *g);                                   // planes with nowhere to land are gone

#endif
