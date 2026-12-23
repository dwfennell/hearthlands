// Keeps one game in the cartridge's save memory.
#ifndef SAVE_H
#define SAVE_H

#include "../rules/types.h"

void save_init(void);
void save_write(const Game *g);
bool save_read(Game *g);            // false, with g cleared, if there is no good save

#endif
