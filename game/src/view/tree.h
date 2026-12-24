// The tree of technologies: where each one stands, and what it says. No N64 calls.
#ifndef TREE_H
#define TREE_H

#include "menu.h"

#define TREE_COLUMNS 7
#define TREE_ROWS 6
#define TREE_LINES 5

typedef struct { uint8_t column, row; } TreePlace;
typedef struct { char lines[TREE_LINES][MENU_WIDTH + 2]; } TreeText;

TreePlace tree_place(int tech);
int  tree_move(int tech, Point step);                           // the one that way, or the same
int  tree_start(const Game *g, int player, int tech);           // what to study first on the way there; -1 if known
void tree_describe(TreeText *out, const Game *g, int tech);     // state, what it gives, what it leads to
bool research_words(const Game *g, char *out, int size);        // for the top of the screen; false when all is known

#endif
