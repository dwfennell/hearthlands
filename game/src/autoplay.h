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
    bool mash, skip;        // Start, or B, every frame until the next step
    bool shot;              // write this frame to the log as a picture
} AutoStep;

static const AutoStep AUTO_STEPS[] = {
    {2, "title", .shot = true},
    {4, "new-game", .start = true},
    {4.6f, "start", .shot = true},
    {5, "found-first", .a = true},
    {6, "next-settler", .r = true},
    {6.5f, "walk-1", .dir = {1, 1}},
    {7.5f, "walk-2", .dir = {1, 1}, .start = true},
    {8.5f, "walk-3", .dir = {1, 1}, .start = true},
    {9.5f, "walk-4", .dir = {1, 1}, .start = true},
    {10.5f, "found-second", .a = true},
    {11, "turns", .mash = true},
    {23, "city-info", .shot = true},
    {25, "fast", .mash = true, .skip = true},
    {28, "turns-later", .shot = true},
    {28.5f, "turns-later-2", .mash = true},
    {36, "look-away", .pan = {1, 0}},
    {39, "turns-away", .mash = true},
    {45, "faster", .mash = true, .skip = true},
    {48, "done", .shot = true},
};

static const char *auto_shot;            // the picture wanted, if any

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
        if (now.shot) auto_shot = now.label;
    }
    in.start |= now.mash;
    in.b |= now.skip;
    in.dir = now.dir;
    in.pan = now.pan;
    return in;
}

// Writes a finished frame as text. tools/shots.py turns the log into PNGs.
static void autoplay_capture(const surface_t *frame)
{
    static char line[320 * 4 + 1];
    if (!auto_shot) return;
    debugf("SHOT %s\n", auto_shot);
    for (int y = 0; y < 240; y++) {
        const uint16_t *row = (const uint16_t *)((uintptr_t)(frame->buffer + y * frame->stride) | 0xA0000000);
        for (int x = 0; x < 320; x++) snprintf(line + x * 4, 5, "%04x", row[x]);
        for (int x = 0; x < 320 * 4; x += 160) debugf("PX%.160s\n", line + x);
    }
    debugf("ENDSHOT\n");
    auto_shot = NULL;
}

static void autoplay_log(int turn)
{
    static Timing timing = {.skip = 10};     // loading is not play
    static uint32_t last;
    uint32_t now = TICKS_READ();
    timing_add(&timing, TICKS_DISTANCE(last, now) * 1000.0f / TICKS_PER_SECOND);
    last = now;
    if (!timing_log_due(&timing)) return;
    float fps, worst;
    timing_read(&timing, &fps, &worst);
    debugf("turn=%d fps=%.1f worst_ms=%.1f\n", turn, fps, worst);
}

#endif
