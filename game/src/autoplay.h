// Scripted input for checking the game in an emulator without a controller.
// Built only by "make AUTOPLAY=1", which produces game-auto.z64.
#ifndef AUTOPLAY_H
#define AUTOPLAY_H

#include <libdragon.h>
#include "view/player.h"
#include "view/timing.h"

typedef struct {
    float at;               // seconds since power-on
    const char *label;
    Point dir, pan;         // held until the next step
    bool a, b, r, start;
} AutoStep;

static const AutoStep AUTO_STEPS[] = {
    {3, "start"},
    {5, "found-first", .a = true},
    {6, "next-settler", .r = true},
    {7, "too-close", .a = true},
    {9, "walk", .dir = {1, 1}},
    {10, "walked"},
    {10.5f, "turn-2", .start = true},
    {11, "walk-2", .dir = {1, 1}},
    {12, "turn-3", .start = true, .dir = {1, 1}},
    {13, "turn-4", .start = true, .dir = {1, 1}},
    {14, "turn-5", .start = true, .dir = {0, 1}},
    {15, "found-second", .a = true},
    {17, "done"},
};

static Input autoplay(void)
{
    static unsigned step;
    static AutoStep now;
    const unsigned count = sizeof AUTO_STEPS / sizeof AUTO_STEPS[0];
    Input in = {0};
    if (step < count && TICKS_TO_MS(get_ticks()) >= AUTO_STEPS[step].at * 1000) {
        now = AUTO_STEPS[step++];
        in = (Input){.a = now.a, .b = now.b, .r = now.r, .start = now.start};
        debugf("auto: %s\n", now.label);
    }
    in.dir = now.dir;
    in.pan = now.pan;
    return in;
}

static void autoplay_log_speed(void)
{
    static Timing timing = {.skip = 10};     // loading is not play
    static uint32_t last;
    uint32_t now = TICKS_READ();
    timing_add(&timing, TICKS_DISTANCE(last, now) * 1000.0f / TICKS_PER_SECOND);
    last = now;
    if (!timing_log_due(&timing)) return;
    float fps, worst;
    timing_read(&timing, &fps, &worst);
    debugf("fps=%.1f worst_ms=%.1f\n", fps, worst);
}

#endif
