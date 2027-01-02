// Units: moving, exploring, founding cities, digging.
#ifndef UNITS_H
#define UNITS_H

#include "path.h"
#include "types.h"

bool unit_is_civilian(int type);                            // settlers, workers, caravans and great people
bool unit_is_boat(int type);
bool unit_is_plane(int type);                               // waits in a city or on a carrier, see air.h. The searches by place below never find one
bool unit_is_soldier(int type);                             // fights on land; not scouts
int  unit_needs(int type);                       // the Good that makes it cheaper, or GOOD_NONE
int  unit_capacity(int type);                               // how many it can carry
bool unit_aboard(const Game *g, int unit);                  // being carried
int  unit_cargo(const Game *g, int boat, int after);        // the next unit it carries, or -1; start with -1
int  unit_cargo_count(const Game *g, int boat);
void unit_remove(Game *g, int unit);                        // and whoever it carries
int  unit_at(const Game *g, Point at);                      // a unit there, soldiers first, or -1
// While a rival thinks, who stands where is asked thousands of times. Between units_index and
// units_index_end they are kept in lists by place, so whoever moves a unit must use unit_place.
void units_index(const Game *g);
void units_index_end(void);
bool units_indexed(const Game *g);
void unit_place(Game *g, int unit, Point to);
bool unit_shut_out(const Game *g, int unit, Point to);      // the land of someone at peace who has closed the border
void units_leave_shut_land(Game *g);
int  unit_soldier_at(const Game *g, Point at);
int  unit_civilian_at(const Game *g, Point at);
bool units_room(const Game *g, int player);      // below the limit for one player
int  unit_add(Game *g, int type, int player, Point at);     // its index, or -1 if there are too many
int  unit_move_cost(const Game *g, int player, Point to);   // 1, 2, or 0 if nobody can enter
int  unit_step_cost(const Game *g, int unit, Point to);     // the same for this unit: boats, boarding
// What a step on land takes, once roads (every other step is free), rivers, its own streets and
// railroads (three of four are) are counted. Remembers the step in the unit, but does not move it.
int  unit_ride(const Game *g, Unit *u, Point to, int cost);
bool unit_can_step(const Game *g, int unit, Point to);      // ignoring how many moves are left
bool unit_move(Game *g, int unit, int dx, int dy);          // one step in 8 directions
// Land units may pass through others of their own side, but never stop where one stands.
#define PASS_STEPS 8                // most steps at once
bool unit_can_pass(const Game *g, int unit, Point to);      // only one of its own is in the way
bool unit_can_cross(const Game *g, int unit, const Point *way, int count);     // over all but the last place of a way, this turn
bool unit_cross(Game *g, int unit, const Point *way, int count);
bool unit_walk(Game *g, int unit, PathField field);         // goes on toward the goal of a field: a step, or past its own
bool unit_can_found(const Game *g, int unit);
int  unit_found(Game *g, int unit);                         // the new city's index, or -1
int  unit_next_waiting(const Game *g, int after);           // the player's next unit to order, or -1
void unit_reveal(Game *g, int player, Point around, int range);
void unit_look(Game *g, int unit);                          // reveals, and meets other players
void units_see(Game *g);                                    // works out what everyone sees now
bool unit_can_improve(const Game *g, int unit);
bool unit_can_post(const Game *g, int unit);               // a trading post, also in place of what is there
bool unit_can_fort(const Game *g, int unit);         // or make a castle of one
bool unit_can_road(const Game *g, int unit);
bool unit_can_rail(const Game *g, int unit);
int  unit_improve_turns(const Game *g, int player);         // to build a farm, a mine, a trading post and so on
int  unit_rail_turns(const Tile *t);                         // to lay a railroad there
int  unit_full_moves(const Game *g, int type, int player);   // at the start of a turn
bool unit_is_digging(int order);     // building something on its tile
void unit_order(Game *g, int unit, Order order);
void unit_go(Game *g, int unit, Point goal);                // now, and on later turns until it arrives
void unit_route(Game *g, int unit);                         // ORDER_ROUTE: lay road on the way to the goal
bool unit_keep_going(Game *g, int unit);                    // false if it is stuck or has arrived
void units_refresh(Game *g);                                // end of turn: digging, healing, moves
int  unit_wins(const Unit *u);                               // its experience
Rank unit_rank(const Unit *u);
int  unit_rank_percent(const Unit *u);                      // how much better it fights
void unit_won(Game *g, int unit);                           // one more fight
typedef enum { UPGRADE_READY, UPGRADE_NEVER, UPGRADE_TECH, UPGRADE_AWAY, UPGRADE_TIRED } UpgradeState;
int  unit_upgrade_type(int type, int choice);               // choice 0 or 1; the same type if there is none
int  unit_upgrade_price(const Game *g, const Unit *u, int to);
int  unit_men(const Unit *u);                    // how many units it costs and counts as: SQUAD or 1
int  unit_mates(const Game *g, int unit, int mates[SQUAD_MATES]);    // those beside it that could join it now
bool unit_can_join(const Game *g, int unit);
bool unit_join(Game *g, int unit);               // forms a squad; the others are gone, and its turn is over
UpgradeState unit_upgrade_state(const Game *g, int unit, int to);   // what stands in the way, apart from gold
bool unit_upgrade_to(Game *g, int unit, int to);
// The usual way, which rivals take:
int  unit_upgrade_cost(const Game *g, int unit);            // 0 if it cannot be upgraded now
bool unit_upgrade(Game *g, int unit);

#endif
