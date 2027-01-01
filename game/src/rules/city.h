// Cities: working the land, growing, shrinking, making things, roads.
#ifndef CITY_H
#define CITY_H

#include "types.h"

typedef struct { int8_t food, production, trade; } Yield;
typedef enum { LIMIT_NONE, LIMIT_CONTENT, LIMIT_WATER } CityLimit;

Yield tile_yield(const Game *g, int player, const Tile *t);                // what a citizen working it brings in
Yield improve_yield(const Game *g, int player, const Tile *t, bool post);  // what improving it adds, or a trading post there
static inline bool land_takes_post(int terrain) { return terrain >= T_GRASS && terrain <= T_HILLS; }
bool city_middle(const City *c, int x, int y);   // beside the center: kept for houses, not farms
bool city_has(const City *c, BuildingType b);
void city_add(City *c, BuildingType b);
void city_lose(City *c, BuildingType b);
void city_helpers(const Game *g, bool helped[MAX_CITIES]);   // which ones have workers in town, lending a hand
int  city_reaching(const Game *g, int x, int y);              // whose people could work that open tile: the nearest houses decide
bool city_can_build_at(const Game *g, int city, Point at);    // new houses beside its own, or taller ones
Point city_spot(const City *c);                 // the marker: where it builds when it grows
void city_plan(Game *g, int city);              // puts the marker somewhere it can build, if it is not
void city_steer(Game *g, int city, Point at);   // moves the marker; onto a house, the city goes on building up, onto land, out
void city_set_tall(Game *g, int city, bool tall);
int  city_crafts(const Game *g, int city);       // people with no land to work, who make things in town
int  city_store_size(const Game *g, const City *c);            // food needed for the next growth
int  city_content_limit(const Game *g, const City *c);         // people it has room for, with water enough
int  city_room(const Game *g, const City *c);                  // and without an aqueduct, no more than DRY_POPULATION
int  city_links_used(const City *c);                           // cities joined to it, as far as they count
CityLimit city_limit(const Game *g, const City *c);            // what stops it growing now
int  city_turns_to_grow(const Game *g, const City *c);         // 0: no room, -1: not enough food
void city_assign_workers(Game *g);              // every city; also refreshes their yields
void workers_prepare(Game *g);                  // the same in parts: once, then each city
unsigned workers_times(void);        // how often the land has been handed out, to know when it has been again
void workers_city(Game *g, int city);
void city_take_turn(Game *g, int city);         // eat, then grow or shrink
bool city_join(Game *g, int city, int unit);                // settlers standing in it stay and live there; false if they cannot
void city_shrink(Game *g, int city, bool ruins);            // the newest tile steps down
void city_shrink_at(Game *g, int city, Point at, bool ruins);
void change_add(Game *g, ChangeKind kind, Point at, int city);   // for showing the turn

bool city_dock(const Game *g, int city, bool must_be_free, Point *out);     // a sea tile beside it
int  city_item_cost(const Game *g, int city, int item);     // less with the right goods
const char *item_name(const Game *g, int player, int item);     // as this player calls it
const char *city_lacks(const Game *g, int city, int item);     // what a building needs first, besides its technology, or NULL
bool city_can_make(const Game *g, int city, int item);
int  city_production(const Game *g, const City *c);         // each turn, with bonuses
int  city_turns_to_make(const Game *g, int city, int item); // 999 if never
void city_set_item(Game *g, int city, int item);
int  city_buy_cost(const Game *g, int city);                // 0 if it cannot be bought
bool city_buy(Game *g, int city);
bool city_send_out(Game *g, int city, int type);            // a new unit for free; false if there is no room
void city_produce(Game *g, int city);                       // end of turn

#endif
