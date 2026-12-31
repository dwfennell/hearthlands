// Several soldiers against one place: who should attack first, who next, and who had better wait.
// It reads the strengths from the game but changes nothing, and knows only the odds, not the luck to come.
#ifndef BATTLE_H
#define BATTLE_H

#include "types.h"

#define FIGHTERS 8                  // most that are weighed at once
#define HURT_WORTH 40               // percent of a soldier's worth for wearing it down all the way but not beating it
#define TOWN_WORTH 10               // the same for a city whose people fight; both of them mend

// prize: what taking the place is worth, on top of the soldier there; loss: how much its own soldiers
// count, in percent of what they cost.
void battle_begin(const Game *g, Point at, int prize, int loss);
bool battle_join(const Game *g, int unit);      // false if there is no room for it
int  battle_size(void);
void battle_leave(int unit);                    // it could not get there after all
// Who should attack now, as things stand, or -1: nobody, or not yet. Ask again after each fight.
int  battle_next(const Game *g);
int  battle_worth(void);                        // what battle_next hoped to gain, in the measure of the prize
int  battle_tried(void);                        // attacks worked out so far, to know how long it takes

#endif
