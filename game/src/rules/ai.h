// Rivals: what computer players do with their turn.
#ifndef AI_H
#define AI_H

#include "types.h"

// How much each people cares for these, from 0 to 10. Their traits are in rules.h.
typedef struct { uint8_t war, expand, science; } Nature;
extern Nature NATURE[PEOPLES];              // not const, so the simulator can tune it

void ai_start(Game *g, int player);
#define AI_PHASES 10
int  ai_phase(void);                         // what the next step is about, for timing
bool ai_step(Game *g);                      // one small piece of work; false when finished
int  ai_pick_item(const Game *g, int city, bool soldiers);  // also runs the human's automatic cities
int  ai_pick_tech(const Game *g, int player);
void ai_workers_start(void);                // at the start of a turn
void ai_worker(Game *g, int unit);          // also runs the human's automatic workers
void ai_scout(Game *g, int unit);           // and automatic scouts
bool ai_accepts_peace(const Game *g, int player, int from);     // for nothing
#define PEACE_NEVER -1
int  ai_peace_price(const Game *g, int player, int from);       // gold, 0 for nothing, or PEACE_NEVER

bool ai_accepts_ally(const Game *g, int player, int from);

// What a rival says when a friend asks it to join a war.
typedef enum { JOIN_YES, JOIN_STRANGERS, JOIN_BUSY, JOIN_TREATY, JOIN_WARY, JOIN_FAR, JOIN_WEAK, JOIN_NO, JOIN_ANSWERS } JoinAnswer;
JoinAnswer ai_joins_war(const Game *g, int player, int from, int against);     // only between turns: it shares what ai_step remembers

#endif
