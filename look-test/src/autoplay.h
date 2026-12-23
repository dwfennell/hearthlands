// Scripted input for checking the ROM in an emulator without a controller.
// Built only by "make AUTOPLAY=1", which produces looktest-auto.z64.
#ifndef AUTOPLAY_H
#define AUTOPLAY_H

#include <libdragon.h>

typedef struct {
    float at;               // seconds since power-on
    const char *label;
    int stick_x, stick_y;   // held until the next step
    bool a, l, z, c_up, c_down;
} AutoStep;

static const AutoStep AUTO_STEPS[] = {
    {12.40f, "paused-sprites", .a = true},
    {14, "paused-3d", .l = true},
    {16, "zoom1", .c_up = true},
    {18, "zoom2", .c_up = true},
    {21, "stress-3d-zoom2", .z = true},
    {24, "stress-3d-zoom1", .c_down = true},
    {27, "stress-3d-zoom0", .c_down = true},
    {31, "stress-sprites", .l = true},
    {34, "resumed-same-moment", .z = true},
    {36, "scroll-right-sprites", .stick_x = 80},
    {40, "scroll-down-sprites", .stick_y = -80},
    {44, "scroll-left-3d", .stick_x = -80, .l = true},
    {48, "scroll-up-3d", .stick_y = 80},
    {52, "playing-3d", .a = true},
    {56, "done"},
};

static void autoplay(joypad_buttons_t *pressed, joypad_inputs_t *in)
{
    static unsigned step;
    static AutoStep now;
    const unsigned count = sizeof AUTO_STEPS / sizeof AUTO_STEPS[0];
    *pressed = (joypad_buttons_t){0};
    if (step < count && TICKS_TO_MS(get_ticks()) >= AUTO_STEPS[step].at * 1000) {
        now = AUTO_STEPS[step++];
        pressed->a = now.a;
        pressed->l = now.l;
        pressed->z = now.z;
        pressed->c_up = now.c_up;
        pressed->c_down = now.c_down;
        debugf("auto: %s\n", now.label);
    }
    in->stick_x = now.stick_x;
    in->stick_y = now.stick_y;
}

#endif
