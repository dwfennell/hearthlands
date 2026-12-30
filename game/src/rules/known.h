#ifndef KNOWN_H
#define KNOWN_H
#include "types.h"

// The edge of the land and sea a player has seen: every known tile with something unknown two
// steps away. Asking again while units go about only looks where something has been revealed since.
void known_forget(void);                    // before asking for another player or turn
const Point *known_edge(const Game *g, int player, int *count);
void known_reveal(int player, int x, int y);        // unit_reveal says so
#endif
