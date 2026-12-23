// Shared by the view files. No N64 calls here.
#ifndef VIEW_TYPES_H
#define VIEW_TYPES_H

#include "../rules/types.h"

typedef struct { float x, y; } Camera;                              // the tile at screen center
typedef struct { bool active; Point at; float progress; } BuildAnim; // progress 0 to 1

#endif
