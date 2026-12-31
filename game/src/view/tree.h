// The tree of technologies: where each one stands, and what it says. No N64 calls.
#ifndef TREE_H
#define TREE_H

#include "menu.h"

#define TREE_COLUMNS 11
#define TREE_ROWS 6
#define TREE_LINES 6
#define TREE_WIDE 90                // pixels from one column to the next
#define TREE_HIGH 17
#define TREE_BOX 70
#define TREE_WORDS 36               // letters in a line, beside the picture
#define TREE_ROOM 7                 // lines of that length there is room for

typedef struct { uint8_t column, row, lane; bool early; } TreePlace;
typedef struct { int x0, y0, turn, x1, y1; } TreePath;          // along at y0, up or down at turn, along at y1
typedef struct { char lines[TREE_LINES][MENU_WIDTH + 2]; } TreeText;

TreePlace tree_place(int tech);
TreePath tree_path(int need, int tech);                         // the line between two boxes; pixels from the first box's corner
int  tree_move(int tech, Point step);                           // the one that way, or the same
int  tree_start(const Game *g, int player, int tech);           // what to study first on the way there; -1 if known
bool tree_prize(char *out, int size, const Game *g, int tech);                 // what the first to learn it gets; false if nothing
void tree_describe(TreeText *out, const Game *g, int tech);     // state, what it gives, what it leads to
bool research_words(const Game *g, char *out, int size);        // for the top of the screen; false when all is known

#endif
