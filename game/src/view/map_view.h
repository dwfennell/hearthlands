// Draws the map with 16-color sprites, back to front.
#ifndef MAP_VIEW_H
#define MAP_VIEW_H

#include "land.h"
#include "motion.h"

void map_view_init(void);
typedef enum { LOOK_NONE, LOOK_GO, LOOK_ATTACK, LOOK_CANNOT } AimLook;
typedef struct {
    const Game *game;
    const Motion *motion;
    const BuildAnims *anims;        // may be NULL
    Camera cam;
    Point cursor;
    int selected;                   // unit, or -1; the cursor turns red under it
    bool hide_cursor;
    LandView land;                  // which tiles to mark
    Point aim;                      // where the chosen unit would go,
    const Point *way;               // the places it would go through, the last of them being the aim,
    int way_count, way_today;       // and how many it can reach this turn
    bool no_borders;                // between peoples
    uint8_t aim_look;               // and what that would be: an AimLook
    int planning;                   // 1 + the city whose marker to show, or 0
} MapPicture;

void map_view_new_map(const Game *g);                            // before drawing another world
void map_view_draw(const MapPicture *p);                        // the frame must already be attached
void map_view_place(Camera cam, float x, float y, int *left, int *top);     // a tile's corner on screen

// Some land with a town and units on it, for the setup screen: 96 pixels wide and 40 high.
void map_view_scene(int team, int people, int other, bool coast, int x, int y);      // a town, its people's own unit and one other

#endif
