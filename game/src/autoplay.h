// Scripted input for checking the game in an emulator without a controller.
// Built only by "make AUTOPLAY=1", which produces game-auto.z64.
#ifndef AUTOPLAY_H
#define AUTOPLAY_H

#include <libdragon.h>
#include "view/timing.h"

typedef struct {
    float at;               // seconds since power-on
    const char *label;
    Point dir, pan;         // held until the next step
    bool a, b, r, start;
} AutoStep;

static const AutoStep AUTO_STEPS[] = {
    {3, "start"},
    {5, "cursor-right", .dir = {1, 0}},
    {7, "cursor-diagonal", .dir = {1, 1}},
    {9, "cursor-to-edge", .dir = {-1, 0}},
    {14, "pan-right", .pan = {1, 0}},
    {17, "pan-down", .pan = {0, 1}},
    {20, "pan-left", .pan = {-1, 0}},
    {23, "pan-up", .pan = {0, -1}},
    {27, "let-go"},
    {28, "back-to-cursor", .dir = {1, 0}},
    {29, "done"},
};

static void autoplay(joypad_buttons_t *pressed, Point *dir, Point *pan)
{
    static unsigned step;
    static AutoStep now;
    const unsigned count = sizeof AUTO_STEPS / sizeof AUTO_STEPS[0];
    *pressed = (joypad_buttons_t){0};
    if (step < count && TICKS_TO_MS(get_ticks()) >= AUTO_STEPS[step].at * 1000) {
        now = AUTO_STEPS[step++];
        pressed->a = now.a;
        pressed->b = now.b;
        pressed->r = now.r;
        pressed->start = now.start;
        debugf("auto: %s\n", now.label);
    }
    *dir = now.dir;
    *pan = now.pan;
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
