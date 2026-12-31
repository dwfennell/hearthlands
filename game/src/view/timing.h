// Frame timing, for the test builds. No N64 calls here.
#ifndef TIMING_H
#define TIMING_H

#include <stdbool.h>

#define TIMING_FRAMES 60
#define TIMING_SKIP 3       // frames to ignore after something unrelated slows one down

typedef struct {
    float ms[TIMING_FRAMES];
    int next, count, skip;
    float since_log;
} Timing;

void timing_reset(Timing *t);                               // on any change of view
void timing_add(Timing *t, float ms);
void timing_read(const Timing *t, float *fps, float *worst_ms);
bool timing_log_due(Timing *t);                             // true once a second

#endif
