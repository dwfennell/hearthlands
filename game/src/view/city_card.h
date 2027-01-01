// The words and numbers on the city screen, beside its list of things to make.
#ifndef CITY_CARD_H
#define CITY_CARD_H

#include "../rules/types.h"

#define CITY_LIST_WIDTH 21          // letters in a line of the list
#define CITY_LINE 48                // letters across the screen
#define CITY_BAR_WORDS 28           // letters beside a bar

typedef struct {
    char name[24], size[20], growth[CITY_LINE + 2], making[CITY_LINE + 2], buttons[CITY_LINE + 2];
    int food, production, trade;
    int grown, made;                // percent of the food for the next houses, and of what it makes
    bool stuck;                     // it cannot grow, and `growth` says why
} CityCard;

int  city_held(const Game *g, int city, int after);         // the next unit that holds there until called, or -1. Helpers do not count
void city_card(const Game *g, int city, CityCard *out);
bool city_work(const Game *g, int city, char *out, int size);      // "Walls (3)", for the map; false if there is nothing to say
int  wrap_words(const char *words, int width);          // how many letters go in the first line

#endif
