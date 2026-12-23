#ifndef VIEW_3D_H
#define VIEW_3D_H

#include "scene.h"

#define VIEW_3D_ZOOMS 3

void view_3d_init(void);
void view_3d_draw(const Scene *s, int zoom);   // needs a depth buffer attached; zoom 0..2

#endif
