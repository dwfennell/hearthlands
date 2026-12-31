// Where the names of cities go, so that they can all be read. No N64 calls.
#ifndef LABELS_H
#define LABELS_H

#include <stdint.h>

#define LABEL_MOVE 36               // how far a name may go; further off it would seem to be another city's

typedef struct { int16_t x0, y0, x1, y1; } Area;

void labels_start(Area room);       // they all stay inside it
void labels_avoid(Area a);          // something they must keep clear of
Area labels_place(Area wanted);     // the nearest place that is free, which is then taken

#endif
