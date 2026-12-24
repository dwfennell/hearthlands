// The text and panels on top of the map.
#ifndef HUD_H
#define HUD_H

#include "player.h"
#include "title.h"

void hud_init(void);
void hud_draw_pass(const Game *g, bool working, bool own_controller);      // hides the map between two people
void hud_draw_title(const Title *t);
void hud_draw(const Game *shown, const Player *p, const Game *now, Camera cam, const char *busy);
void hud_draw_cities(const Game *g, Camera cam);

#endif
