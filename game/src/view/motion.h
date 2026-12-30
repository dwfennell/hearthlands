// Slides units from tile to tile and shows fights where they happen, so rivals'
// moves can be followed. No N64 calls here.
#ifndef MOTION_H
#define MOTION_H

#include "view_types.h"

#define SLIDE_SPEED 7.0f            // tiles per second
#define SLIDE_MAX 4.0f              // further than this is a jump, not a walk
#define CLASH_SECONDS 0.45f
#define FLIGHT_SECONDS 0.9f
#define MAX_CLASHES 8

typedef struct { Point at; float left; } Clash;
typedef struct { Point at; uint8_t type, owner; float left; } Flight;         // a plane passes over that place
typedef struct {
    float x[MAX_UNITS], y[MAX_UNITS];
    uint8_t who[MAX_UNITS];         // what stood in this place in the list
    Clash clashes[MAX_CLASHES];     // seen once CLASH_SECONDS are left
    Flight flight;                  // the last one
    int events;                     // how many have been seen
    float time;
} Motion;

void motion_reset(Motion *m, const Game *g);
void motion_update(Motion *m, const Game *g, float dt);
bool motion_busy(const Motion *m, const Game *g, Camera cam);   // something is moving in the picture
bool motion_in_view(Camera cam, float x, float y);

#endif
