// The pages of "Help" in the menu. No N64 calls here.
#ifndef HELP_H
#define HELP_H

#include "../rules/types.h"

#define HELP_WIDTH 31               // letters in a line
#define HELP_LINES 12               // below the title

typedef enum { HELP_START, HELP_WINNING, HELP_CITIES, HELP_GROWING, HELP_LAND, HELP_UNITS, HELP_WAR, HELP_SEA, HELP_LEARNING, HELP_BUTTONS, HELP_TOPICS } HelpTopic;
typedef struct {
    char title[HELP_WIDTH + 1], lines[HELP_LINES][HELP_WIDTH + 1];
    int count;
    bool cut;                       // there was more than fits
} HelpPage;

const char *help_topic(int topic);                                      // its name in the list
void help_page(HelpPage *page, const Game *g, int topic);

#endif
