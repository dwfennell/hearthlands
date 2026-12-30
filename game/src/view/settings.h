// What the player likes, whatever game is being played: kept past the end of the saved games.
// No N64 calls here.
#ifndef SETTINGS_H
#define SETTINGS_H

#include "slots.h"

typedef struct { uint8_t no_music, no_sounds; } Settings;
extern Settings settings;

void settings_load(SaveMemory memory);          // all as usual, if nothing was kept
void settings_keep(SaveMemory memory);

#endif
