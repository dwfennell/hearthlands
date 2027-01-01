// The leaders, a face for every unit and a picture for every technology. art/make_portraits.py draws them.
#ifndef PORTRAITS_H
#define PORTRAITS_H

#include "../rules/types.h"

#define PORTRAIT_SIZE 48

void portraits_init(void);
void portrait_leader(int people, int x, int y);             // ANYONE: somebody in the shadows
void portrait_unit(const Game *g, int type, int owner, int x, int y);        // as its owner's people make it
void portrait_tech(int tech, int x, int y);

#endif
