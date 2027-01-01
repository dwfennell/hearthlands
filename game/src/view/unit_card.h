// The words and numbers about a unit, beside its picture on the orders screen.
#ifndef UNIT_CARD_H
#define UNIT_CARD_H

#include "../rules/types.h"

#define ORDER_WIDTH 21              // letters in a line of the list of orders

typedef struct {
    char attack[16], defense[16], moves[16], rank[16];
    bool fights;                    // or it has only moves
    int health;                     // of HEALTH
    int learned;                    // percent of the way to the next rank
} UnitCard;

void unit_card(const Game *g, int unit, UnitCard *out);
const char *rank_name(Rank rank);
const char *squad_word(const Unit *u);       // to put after its name

void unit_stats(const Game *g, int player, int type, char *out, int size);      // "{ 5  } 4  ` 2": hud.c draws those signs as a sword, a shield and a boot

#endif
