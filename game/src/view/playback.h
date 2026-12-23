// Plays back what a turn changed, one building at a time. No N64 calls here.
#ifndef PLAYBACK_H
#define PLAYBACK_H

#include "view_types.h"

#define BUILD_SECONDS 0.5f          // scaffolding, then the building
#define BUILD_GAP 0.15f             // between the starts of two buildings
#define ALL_SECONDS 1.5f            // every building on screen is done by then
#define PAN_SECONDS 0.4f            // each way
#define PAN_HOLD 0.3f               // to take it in before going back

typedef struct {
    Game shown;                     // what to draw now
    const Game *after;              // must stay unchanged while playing
    Camera home, away;
    bool pans;
    float time, gap, total;
    uint8_t order[MAX_CHANGES];     // the changes worth animating
    int count, applied;
} Playback;

// Shows what changed on screen. If nothing did, looks at the busiest city instead.
void playback_start(Playback *p, const Game *before, const Game *after, Camera cam);
bool playback_update(Playback *p, float dt, bool skip);     // false when finished
const Game *playback_game(const Playback *p);
void playback_anims(const Playback *p, BuildAnims *out);    // everything being built now
Camera playback_camera(const Playback *p);

#endif
