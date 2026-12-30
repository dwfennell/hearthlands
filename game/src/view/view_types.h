// Shared by the view files. No N64 calls here.
#ifndef VIEW_TYPES_H
#define VIEW_TYPES_H

#include "../rules/types.h"

typedef struct { float x, y; bool close; } Camera;                  // the tile at screen center; close: everything twice as big

#define MAX_ANIMS 16
typedef struct { Point at; float progress; } BuildAnim;             // progress 0 to 1
typedef struct { int count; BuildAnim list[MAX_ANIMS]; } BuildAnims;

#endif
