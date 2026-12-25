// Records drawing and plays it back while nothing changes, which is most frames.
#ifndef REPLAY_H
#define REPLAY_H

#include <libdragon.h>

typedef struct {
    rspq_block_t *block;            // NULL: nothing recorded
    uint32_t key, last;             // of the recording; of the last frame
    uint8_t still;                  // frames in a row that were the same
    bool recording;
} Replay;

// key: a number that stands for everything about to be drawn. True if it was drawn
// from the recording. If false, draw it, then call replay_end.
bool replay_run(Replay *r, uint32_t key);
void replay_end(Replay *r);

static inline uint32_t replay_mix(uint32_t key, uint32_t value)
{
    key = (key ^ value) * 16777619u;
    return key ^ key >> 15;                 // or the high half of a value would never reach the low half
}

#endif
