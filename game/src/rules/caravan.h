// Caravans: made in one city and used up once, for gold in a city far away or for a wonder at home.
#ifndef CARAVAN_H
#define CARAVAN_H

#include "types.h"

typedef struct { uint8_t city, turns; bool help, office; uint8_t amount; } Trip;       // help: with a wonder; office: it would open one; amount: gold, or production

int  caravan_pays(const Game *g, int player, int from, int city);       // the same for one from that city, or -1
bool caravan_sails(const Game *g, int player, Point from, int city);     // from a port of theirs to another one
bool caravan_knows(const Game *g, int player, int city);                 // has been seen, or sailors tell of it
int  caravan_gold(const Game *g, int unit, int city);           // what trading there brings, or 0 if it can't
int  caravan_help(const Game *g, int unit, int city);           // what it adds to a wonder there, or 0
bool caravan_there(const Game *g, int unit, int city);          // in it or right beside it
int  caravan_trips(const Game *g, int unit, Trip *out, int room);       // where it could walk, the best first; how many
void caravan_send(Game *g, int unit, int city, bool help);      // now, and on later turns until it arrives
void caravan_go(Game *g, int unit);                             // goes on; does its business on arrival

#endif
