#include "timing.h"

void timing_reset(Timing *t)
{
    *t = (Timing){.skip = TIMING_SKIP};
}

void timing_add(Timing *t, float ms)
{
    t->since_log += ms / 1000;
    if (t->skip > 0) {
        t->skip--;
        return;
    }
    t->ms[t->next] = ms;
    t->next = (t->next + 1) % TIMING_FRAMES;
    if (t->count < TIMING_FRAMES) t->count++;
}

void timing_read(const Timing *t, float *fps, float *worst_ms)
{
    float total = 0;
    *worst_ms = 0;
    for (int i = 0; i < t->count; i++) {
        total += t->ms[i];
        if (t->ms[i] > *worst_ms) *worst_ms = t->ms[i];
    }
    *fps = total > 0 ? t->count * 1000 / total : 0;
}

bool timing_log_due(Timing *t)
{
    if (t->since_log < 1) return false;
    t->since_log = 0;
    t->skip = TIMING_SKIP;     // writing the log takes time of its own
    return true;
}
