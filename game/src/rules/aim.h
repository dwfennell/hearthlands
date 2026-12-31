// How a rival means to win. It settles on one way for a while, and all it does leans toward that.
#ifndef AIM_H
#define AIM_H

#include "types.h"

#define AIM_FROM 40                 // the first turn anyone has a plan
#define AIM_SHOWS 80                // and when it can be told: until then nearly all of them build up an army
#define AIM_EVERY 10                // turns until it thinks again

// What it goes by when it picks one, as whole numbers.
typedef enum { FACT_TURN, FACT_WORLD, FACT_LARGE, FACT_LAND, FACT_LAND_BEST, FACT_CITIES, FACT_CITIES_BEST, FACT_POWER, FACT_POWER_BEST, FACT_POWER_LEAST,
               FACT_SCIENCE, FACT_SCIENCE_BEST, FACT_GOLD, FACT_MADE, FACT_MADE_BEST, FACT_TECHS, FACT_TECHS_BEST, FACT_SHIP_TURNS, FACT_LEAGUE_TURNS, FACT_OFFICES,
               FACT_CAPITALS, FACT_WARS, FACT_ALIVE, FACT_PEOPLE, FACTS } Fact;

void aim_facts(const Game *g, int player, int16_t out[FACTS]);
WinWay  aim_pick(const Game *g, int player);          // the best for this player now
void aim_think(Game *g, int player);               // at the start of its turn: keeps the plan it has, or changes it

#endif
