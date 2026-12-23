// Units: moving, exploring, founding cities, digging.
#ifndef UNITS_H
#define UNITS_H

#include "types.h"

bool unit_is_civilian(int type);                            // settlers and workers
int  unit_at(const Game *g, Point at);                      // a unit there, soldiers first, or -1
int  unit_soldier_at(const Game *g, Point at);
int  unit_civilian_at(const Game *g, Point at);
bool units_room(const Game *g, int player);      // each player has a fair share of the list
int  unit_add(Game *g, int type, int player, Point at);     // its index, or -1 if there are too many
int  unit_move_cost(const Game *g, Point to);               // 1, 2, or 0 if nobody can enter
bool unit_can_step(const Game *g, int unit, Point to);      // ignoring how many moves are left
bool unit_move(Game *g, int unit, int dx, int dy);          // one step in 8 directions
bool unit_can_found(const Game *g, int unit);
int  unit_found(Game *g, int unit);                         // the new city's index, or -1
int  unit_next_waiting(const Game *g, int after);           // the player's next unit to order, or -1
void unit_reveal(Game *g, int player, Point around, int range);
void unit_look(Game *g, int unit);                          // reveals, and meets other players
void units_see(Game *g);                                    // works out what everyone sees now
bool unit_can_improve(const Game *g, int unit);
bool unit_can_road(const Game *g, int unit);
void unit_order(Game *g, int unit, Order order);
void unit_go(Game *g, int unit, Point goal);                // now, and on later turns until it arrives
bool unit_keep_going(Game *g, int unit);                    // false if it is stuck or has arrived
void units_refresh(Game *g);                                // end of turn: digging, healing, moves
int  unit_upgrade_cost(const Game *g, int unit);            // 0 if it cannot be upgraded now
bool unit_upgrade(Game *g, int unit);

#endif
