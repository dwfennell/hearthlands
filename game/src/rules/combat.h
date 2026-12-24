// Fighting: units against units, and units against cities.
#ifndef COMBAT_H
#define COMBAT_H

#include "types.h"

typedef enum { FIGHT_NONE, FIGHT_WON, FIGHT_LOST, FIGHT_SHOT } FightResult;

bool combat_can_attack(const Game *g, int unit, Point at);
int  combat_attack_strength(const Game *g, int unit, Point at);     // in hundredths
int  combat_cover(const Tile *t);                             // percent the land adds to a defender
int  combat_defense_strength(const Game *g, int attacker_type, Point at);
int  combat_odds(const Game *g, int unit, Point at);                // percent; for ranged, damage in tenths of health
FightResult combat_attack(Game *g, int unit, Point at);
void combat_burn(Game *g);                      // enemies on outer tiles burn houses

#endif
