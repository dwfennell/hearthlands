// Scripted input for checking the game in an emulator without a controller.
// Built only by "make AUTOPLAY=1", which produces game-auto.z64.
#ifndef AUTOPLAY_H
#define AUTOPLAY_H

#include <libdragon.h>
#include "rules/game.h"
#include "view/player.h"
#include "view/timing.h"

typedef struct {
    float at;               // seconds since power-on
    const char *label;
    Point dir, pan;         // held until the next step
    bool a, b, r, l, z, start;
    bool mash;              // Start every frame until the next step, hurrying
    bool shot;              // write this frame to the log as a picture
    int robot;              // 1: a rival plays our side too; -1: stop that
} AutoStep;

static const AutoStep AUTO_STEPS[] = {
    {6, "title", .shot = true},
    {6.2f, "choose-new", .dir = {0, 1}},
    {6.4f, "new-game", .start = true},
    {7.5f, "start", .shot = true},
    {8, "found-first", .a = true},
    {8.5f, "city-menu", .shot = true},
    {9, "pick", .a = true},
    {9.5f, "robot", .robot = 1, .mash = true},
    {25, "early", .mash = true, .shot = true},
    {42, "rest", .robot = -1},                  // the frame rate with nothing going on
    {45, "middle", .shot = true},
    {45.5f, "close", .b = true},
    {46, "menu", .l = true},
    {46.5f, "menu-shot", .shot = true},
    {47, "menu-close", .b = true},
    {47.5f, "next", .r = true},
    {48, "next-shot", .shot = true},
    {48.5f, "act", .a = true},
    {49, "act-shot", .shot = true},
    {49.5f, "act-close", .b = true},
    {50, "robot-again", .robot = 1, .mash = true},
    {58, "late", .mash = true, .shot = true},
    {59, "done"},
};

static const char *auto_shot;            // the picture wanted, if any
static int auto_robot;

static Input autoplay(void)
{
    static unsigned step, frame;
    static AutoStep now;
    const unsigned count = sizeof AUTO_STEPS / sizeof AUTO_STEPS[0];
    Input in = {0};
    if (step < count && TICKS_TO_MS(get_ticks()) >= AUTO_STEPS[step].at * 1000) {
        now = AUTO_STEPS[step++];
        in = (Input){.a = now.a, .b = now.b, .r = now.r, .l = now.l, .z = now.z, .start = now.start};
        if (now.robot) auto_robot = now.robot;
        debugf("auto: %s\n", now.label);
        if (now.shot) auto_shot = now.label;
    }
    in.start |= now.mash && frame++ % 2;
    in.hurry = now.mash;
    in.dir = now.dir;
    in.pan = now.pan;
    return in;
}

static void autoplay_world(Game *g) { if (auto_robot) g->players[0].human = auto_robot < 0; }

// The longest single piece of work in each part of a turn.
static uint32_t auto_longest[TURN_DONE + 1];
static void autoplay_step(int phase, uint32_t ticks)
{
    if (ticks > auto_longest[phase]) auto_longest[phase] = ticks;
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

// Time spent on each part of drawing, averaged between log lines.
enum { PART_THINK, PART_MAP, PART_TEXT, PART_WAIT, PARTS };
static uint32_t auto_parts[PARTS], auto_mark, auto_frames;
static void autoplay_part(int part)
{
    uint32_t now = TICKS_READ();
    if (part >= 0) auto_parts[part] += TICKS_DISTANCE(auto_mark, now);
    auto_mark = now;
}

static void autoplay_log(int turn)
{
    static Timing timing = {.skip = 10};     // loading is not play
    static uint32_t last;
    uint32_t now = TICKS_READ();
    timing_add(&timing, TICKS_DISTANCE(last, now) * 1000.0f / TICKS_PER_SECOND);
    last = now;
    auto_frames++;
    if (!timing_log_due(&timing)) return;
    float fps, worst;
    timing_read(&timing, &fps, &worst);
    debugf("turn=%d fps=%.1f worst_ms=%.1f longest_us", turn, fps, worst);
    for (int i = 0; i < TURN_DONE; i++) debugf(" %lu", (unsigned long)TICKS_TO_US(auto_longest[i]));
    debugf(" parts_us");
    for (int i = 0; i < PARTS; i++) { debugf(" %lu", (unsigned long)(TICKS_TO_US(auto_parts[i]) / auto_frames)); auto_parts[i] = 0; }
    auto_frames = 0;
    debugf("\n");
}

#endif
