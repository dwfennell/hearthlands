// Finding the way. A field holds how many half moves each tile is from a goal.
#ifndef PATH_H
#define PATH_H

#include "types.h"

#define PATH_FAR 0xFF
#define PATH_MOVE 2                 // a field counts in halves, because a road step is half a move
typedef uint8_t PathField[MAP_MAX][MAP_MAX];

// Moves from every tile to the nearest goal, for this player's units. Goals
// themselves may be anywhere. Stops at `limit` moves.
void path_field(const Game *g, int player, const Point *goals, int goal_count, int limit, PathField out);
void path_trade(const Game *g, int player, const Point *goals, int goal_count, int limit, PathField out);     // for caravans, who pass closed borders
void path_sea(const Game *g, int player, const Point *goals, int goal_count, int limit, PathField out);      // for boats
// The same for one unit, and quicker: it stops once it knows that unit's way, so
// the field is only good for walking that unit with path_next.
void path_for(const Game *g, int unit, const Point *goals, int goal_count, int limit, PathField out);
// A long search in pieces, so a picture can be drawn between them. Nothing else may
// look for a way until path_continue says it is done and has filled in `out`.
void path_begin(const Game *g, int player, bool sea, const Point *goals, int goal_count, int limit);
bool path_continue(int tiles, PathField out);
// Between the two: somebody stands here who will not make way, so ways lead around if they can.
void path_crowded(Point at);
// Or a little further at a time: path_away is then right for tiles no more than `moves` away.
void path_reach(int moves);
int  path_away(Point at);           // in half moves
// Numbers each piece of land its units can walk around in from 1, like map_regions. Land that is
// closed to them parts what lies on its two sides, and counts with one of the pieces beside it.
void path_regions(const Game *g, int player, uint8_t out[MAP_MAX][MAP_MAX]);
bool path_rivers(const Game *g, int player);                // do rivers carry them like roads?
bool path_fast(const Game *g, int player, int x, int y);    // a road, its own streets, or a river for who can
bool path_rail(const Game *g, int player, int x, int y);    // a railroad that runs for this player
bool path_open(const Game *g, int player, int x, int y);    // may its units stand there?
// The free tile beside a unit that is nearest the goal; false if none is nearer.
bool path_next(const Game *g, int unit, PathField field, Point *step);

#endif
