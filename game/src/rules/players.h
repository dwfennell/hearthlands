// Players: treaties, money, learning, winning.
#ifndef PLAYERS_H
#define PLAYERS_H

#include <stddef.h>
#include "rules.h"

int  players_dominion(const Game *g);                       // percent of the land that wins
bool dominion_holds(const Game *g, int player);             // enough land, now
int  dominion_turns(const Game *g, int player);             // left to hold it before that wins
void dominion_take_turn(Game *g);                           // once a round, after the land is counted
int  land_holder(const Game *g, int x, int y);              // whose land it is, or NOBODY; also gaps inside it that do not count
bool at_war(const Game *g, int a, int b);
void event_add(Game *g, Event e);
bool tech_known(const Game *g, int player, int tech);       // true for NO_TECH
void tech_learn(Game *g, int player, int tech);
int  tech_count(const Game *g, int player);
bool tech_available(const Game *g, int player, int tech);
int  tech_age(const Game *g, int player);                    // 0 to AGES - 1: what its houses look like
int  tech_cost(const Game *g, int tech);
int  tech_progress(const Game *g, int player);              // percent of what is being studied
int  tech_turns(const Game *g, int player, int tech);       // until it is learned at this pace, or -1 if never
void players_meet(Game *g, int a, int b);
bool border_closed(const Game *g, int owner, int visitor);    // does its land keep them out?
bool war_allowed(const Game *g, int a, int b);              // not during a truce
int  player_capital(const Game *g, int player);         // the first city they founded, whoever holds it; or -1
int  player_capitals(const Game *g, int player);        // how many capitals they hold
void war_declare(Game *g, int a, int b, WarCause why);
void peace_make(Game *g, int a, int b);
void peace_buy(Game *g, int buyer, int seller, int gold);    // if the buyer has it
// What a kind of unit is like when this player has it.
static inline const OwnUnit *own_unit(const Game *g, int player)
{
    int people = player < MAX_PLAYERS ? g->players[player].people : 0;
    return people && people <= PEOPLES ? &OWN_UNIT[people - 1] : NULL;
}
static inline const UnitInfo *unit_info(const Game *g, int player, int type)
{
    const OwnUnit *own = own_unit(g, player);
    return own && own->type == type ? &own->info : &UNITS[type];
}
static inline const UnitInfo *unit_of(const Game *g, const Unit *u) { return unit_info(g, u->owner, u->type); }
static inline int unit_more(const Game *g, int player, int type)    // what only their own kind of it does
{
    const OwnUnit *own = own_unit(g, player);
    return own && own->type == type ? own->more : 0;
}
static inline const OwnBuilding *own_building(const Game *g, int player)
{
    int people = player < MAX_PLAYERS ? g->players[player].people : 0;
    return people && people <= PEOPLES ? &OWN_BUILDING[people - 1] : NULL;
}
static inline const BuildingInfo *building_info(const Game *g, int player, int type)
{
    const OwnBuilding *own = own_building(g, player);
    return own && own->type == type ? &own->info : &BUILDINGS[type];
}
static inline int building_more(const Game *g, int player, int type)
{
    const OwnBuilding *own = own_building(g, player);
    return own && own->type == type ? own->more : 0;
}
int  player_trait(const Game *g, int player, int trait);     // the percentage, or 0 if its people do not have it
int  wonder_city(const Game *g, int wonder);                // where it is, or -1
void wonder_place(Game *g, int wonder, int city);
int  wonder_holder(const Game *g, int wonder);              // the player whose city has it, or NOBODY
bool wonder_here(const Game *g, int city, int wonder);      // for those that help only their own city
bool wonder_in(const Game *g, int city);                    // any of them; a city can only build one
Point city_street(const Game *g, int city, int nth);         // a tile of it for something that stands there; see wonder_spot
bool wonder_spot(const Game *g, int wonder, Point *out);    // where it stands; false if nobody built it
void player_count_income(Game *g, int player);              // what a turn brings: gold_rate and science_rate
void player_take_turn(Game *g, int player);                 // gold, science, upkeep
void players_count_land(Game *g);                           // also scores
void players_check_alive(Game *g);
void players_check_win(Game *g);
int  good_tech(int good);                                    // what shows it, or NO_TECH
int  good_seen(const Game *g, int player, const Tile *t);   // the Good here, if they know how to find it
Prize tech_prize(const Game *g, int tech);                 // for whoever learns it first; none once someone has
bool player_holds(const Game *g, int player, int good);     // as of the last turn's end
int  player_cities(const Game *g, int player);
int  player_strength(const Game *g, int player);            // of all its soldiers

#endif
