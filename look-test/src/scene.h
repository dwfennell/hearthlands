// The city both looks draw: map, growth sequence and time. No N64 calls here.
#ifndef SCENE_H
#define SCENE_H

#include <stdbool.h>
#include <stdint.h>

#define SCENE_SIZE 16
#define STEP_SECONDS 0.75f   // time between growth events
#define BUILD_SECONDS 0.5f   // scaffolding to finished building
#define HOLD_SECONDS 3.0f    // pause on the finished city before looping

#define SCENE_MAX_EVENTS 96

typedef enum { T_OCEAN, T_COAST, T_GRASS, T_PLAINS, T_FOREST, T_HILLS, T_MOUNTAIN } Terrain;

typedef struct {
    Terrain terrain;
    bool river, field;
    uint8_t density;    // 0 = no building, 1 huts, 2 houses, 3 dense town
    uint8_t variant;    // 0..3, fixed per tile
    float build;        // 0..1 progress of the current building; 1 = finished
} TileView;

typedef struct {
    float time;
    bool paused, stress;
    float cam_x, cam_y;
    // Private: computed once by scene_init.
    int event_count;
    uint8_t reached[SCENE_SIZE][SCENE_SIZE][4];     // event at which a tile reached each density
    uint16_t fields[SCENE_MAX_EVENTS][SCENE_SIZE];  // one bit per tile, after each event
} Scene;

void     scene_init(Scene *s);
void     scene_update(Scene *s, float dt);
void     scene_scroll(Scene *s, float dx, float dy);   // in tiles
TileView scene_tile(const Scene *s, int x, int y);     // any x, y is valid
int      scene_city_tiles(const Scene *s);

#endif
