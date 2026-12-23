// Players: treaties, money, learning, winning.
#ifndef PLAYERS_H
#define PLAYERS_H

#include "types.h"

bool at_war(const Game *g, int a, int b);
void event_add(Game *g, Event e);
bool tech_known(const Game *g, int player, int tech);       // true for NO_TECH
bool tech_available(const Game *g, int player, int tech);
int  tech_cost(const Game *g, int tech);
void players_meet(Game *g, int a, int b);
bool war_allowed(const Game *g, int a, int b);              // not during a truce
void war_declare(Game *g, int a, int b);
void peace_make(Game *g, int a, int b);
int  income_percent(const Game *g, int player);             // less or more for rivals
void player_take_turn(Game *g, int player);                 // gold, science, upkeep
void players_count_land(Game *g);                           // also scores
void players_check_alive(Game *g);
void players_check_win(Game *g);
int  player_cities(const Game *g, int player);
int  player_strength(const Game *g, int player);            // of all its soldiers

#endif
