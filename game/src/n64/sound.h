#ifndef SOUND_H
#define SOUND_H

#include <stdbool.h>

typedef enum {
    SOUND_STEP, SOUND_SELECT, SOUND_BACK, SOUND_BUILD, SOUND_FIGHT, SOUND_SHOT, SOUND_FOUND, SOUND_LEARN,
    SOUND_HORN, SOUND_LOST, SOUND_TURN, SOUNDS
} Sound;

void sound_init(void);              // quiet until sound_set
void sound_set(bool music, bool sounds);        // which of them can be heard
void sound_play(Sound s);
void sound_poll(void);              // often: at least 20 times a second

#endif
