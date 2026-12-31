// The words and numbers about a rival, beside the leader's picture.
#ifndef RIVAL_CARD_H
#define RIVAL_CARD_H

#include "../rules/types.h"

typedef enum { TIES_UNMET, TIES_GONE, TIES_TREATY, TIES_PEACE, TIES_WAR, TIES_ANGRY, TIES_ALLY } Ties;

typedef struct {
    int people;                     // whose leader to show, or ANYONE for somebody you have not met
    char name[24], ties[16];
    const char *title, *leader;     // "Captain", "Oru"; empty for somebody you have not met
    char land[32], army[24];        // land: with the capitals they hold
    char wars[48];                  // whom they fight, as far as you know
    char mood[40];                  // why they feel that way about you; empty for a person or in a war
    char ship[48];                  // how far they are in the space race, or empty
    char league[48];                // or in the Trade League
    uint8_t kind;                   // a Ties
} RivalCard;

void rival_card(const Game *g, int player, RivalCard *out);
bool memory_words(const Game *g, int player, char *out, int size);     // what they remember of the one at the controller; false if nothing
const char *cause_words(int cause);                 // why they go to war with you, a WarCause
bool ship_words(const Game *g, int player, char *out, int size);       // false with no launch site
bool league_words(const Game *g, int player, char *out, int size);     // false with no office
const char *hope_words(const Game *g, int player);     // what a rival seems to be after, or NULL
int  rival_wars(const Game *g, int player);         // how many they have with others than you

#endif
