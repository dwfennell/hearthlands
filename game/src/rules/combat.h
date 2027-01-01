// Fighting: units against units, and units against cities.
#ifndef COMBAT_H
#define COMBAT_H

#include "types.h"

typedef enum { FIGHT_NONE, FIGHT_WON, FIGHT_LOST, FIGHT_SHOT } FightResult;

bool combat_can_attack(const Game *g, int unit, Point at);
int  combat_attack_strength(const Game *g, int unit, Point at);     // in hundredths
int  combat_against(int attacker_type, int defender_type);    // percent more the defender has against this kind
int  combat_cover(const Tile *t);                             // percent the land adds to a defender
int  combat_defense_strength(const Game *g, int attacker_type, Point at);
int  combat_odds(const Game *g, int unit, Point at);                // percent; for ranged, damage in tenths of health
// The pieces that a fight is made of, for whoever works one out beforehand; see battle.h.
#define SHOT_LUCK 20                            // a shot does this many tenths of a point more, less one, at most
int  combat_center_at(const Game *g, Point at);                     // the city whose middle this is, or -1
int  combat_attack_full(const Game *g, int unit, Point at);         // strength if it were not hurt
int  combat_defense_full(const Game *g, int attacker_type, Point at, int soldier);      // the same; soldier: -1 for the people of the city
int combat_town_guess(const Game *g, int city, int player);      // the same for the people of a city, if they knew what this player knows
int  combat_worn(int full, int damage);                             // strength when hurt, at least 1
int  combat_rounds(int damage);                                     // to lose before it falls
int  combat_round_chance(int attack, int defense);                  // in 1000, that the attacker wins one
int  combat_shot(const Unit *u, int attack, int defense);           // tenths of a point, before the luck
FightResult combat_attack(Game *g, int unit, Point at);
void combat_burn(Game *g);                      // enemies on outer tiles burn houses

#endif
