// The page with the history: a chart of one thing at a time, and the wars of this person below it.
// Until the game is over it shows of others only what a person could look up. No N64 calls here.
#ifndef HISTORY_PAGE_H
#define HISTORY_PAGE_H

#include "menu.h"
#include "world_map.h"

typedef enum { SHOW_LAND, SHOW_PEOPLE, SHOW_SCIENCE, SHOW_SOLDIERS, SHOWS } Show;

// Where the chart lies in the picture, which is as big as that of the world.
#define CHART_LEFT 24
#define CHART_RIGHT 184
#define CHART_TOP 10
#define CHART_BOTTOM 98
#define CHART_WARS (CHART_BOTTOM + 4)       // below it a bar for each war, in the color of the enemy
#define WAR_HIGH 4

void menu_history(Menu *m, const Game *g, int show);
bool history_shown(const Game *g, int player, int show);        // may this person see that line
int  history_most(const Game *g, int show);                     // at the top of the chart
int  history_x(const Game *g, int turn);                        // where a turn is
int  history_step(const Game *g);                               // turns between two marks
void history_paint(const Game *g, int show, uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2]);

#endif
