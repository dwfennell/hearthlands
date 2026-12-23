// Cursor steps and camera movement. No N64 calls here.
//
// The map is a diamond grid: screen right is +x -y and screen down is +x +y.
// Screen directions are -1, 0 or 1 on each axis, with y pointing down.
#ifndef CONTROLS_H
#define CONTROLS_H

#include "view_types.h"

#define DIAGONAL_WAIT 0.05f     // seconds to wait for a second direction
#define REPEAT_WAIT 0.3f
#define REPEAT_EVERY 0.1f
#define PAN_SPEED 12.0f         // tiles per second

typedef struct {
    Point dir;                  // direction held
    float wait;                 // time until the next step
    bool fresh;                 // held, but has not stepped yet
} Stepper;

typedef struct {
    Point cursor;
    Camera cam;
    bool panned;                // looking away from the cursor
} Focus;

Point stepper_update(Stepper *s, Point held, float dt);     // screen direction to step now
Point screen_to_map(Point dir);                             // one step on the map
void  focus_set(Focus *f, Point at);                        // jump there at once
void  focus_move(Focus *f, Point to);                       // ignored outside the map
void  focus_update(Focus *f, Point pan, float dt);          // pan, or ease to the cursor

#endif
