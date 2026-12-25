#include "replay.h"

#define STILL_FRAMES 3

// Recording costs more than drawing, so it waits until the picture has settled.
bool replay_run(Replay *r, uint32_t key)
{
    if (r->block && r->key == key) { rspq_block_run(r->block); return true; }
    r->still = r->last == key ? r->still + 1 : 0;
    r->last = key;
    r->recording = r->still >= STILL_FRAMES;
    if (!r->recording) return false;
    // The console may still be drawing from the old one.
    if (r->block) rdpq_call_deferred((void (*)(void *))rspq_block_free, r->block);
    r->block = NULL;
    r->key = key;
    r->still = 0;
    rspq_block_begin();
    return false;
}

void replay_end(Replay *r)
{
    if (!r->recording) return;
    r->recording = false;
    r->block = rspq_block_end();
    rspq_block_run(r->block);
}
