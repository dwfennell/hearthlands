// A short history of the game, kept in its save: how everyone did every few turns, and who fought whom.
// It changes nothing in play. A page in the menu draws it, and tools/read_save.sh tells it.
#ifndef HISTORY_H
#define HISTORY_H

#include "types.h"

Moment history_now(const Game *g, int player);      // how someone does at this moment
void history_take(Game *g);                         // after each turn: keeps a moment if one is due
void history_hear(Game *g, const Event *e);         // every event comes by
bool history_has(const Game *g, int moment);        // false for those before games had a history
int  history_count(const Game *g, NoteKind kind, int who, int other);      // of all those notes; other: or NOBODY for anyone

#endif
