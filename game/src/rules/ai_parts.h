// What the parts of a rival's mind share with each other, and with nobody else.
#pragma once
#include <stdlib.h>
#include "ai.h"
#include "ai_numbers.h"
#include "combat.h"
#include "map.h"
#include "path.h"
#include "players.h"
#include "rules.h"
#include "units.h"

#define NO_UNIT -1

static inline const Nature *nature_of(const Game *g, int player) { return &NATURE[g->players[player].nature % PEOPLES]; }
static inline bool aims(const Game *g, int player, WinWay a) { return g->players[player].aim == a; }
// The trait a rival leads with decides how it plays.
static inline Trait lead_trait(const Game *g, int player) { return PEOPLE[g->players[player].nature % PEOPLES].traits[0]; }
static inline bool habit(const Game *g, int player, Trait t) { return lead_trait(g, player) == t; }
// But both of its traits show on the map, in its land and its army, and no two peoples have the same two. Only for
// rivals: the workers of people do what is best for anyone.
static inline bool has_way(const Game *g, int player, Trait t) { return !g->players[player].human && (habit(g, player, t) || PEOPLE[g->players[player].nature % PEOPLES].traits[1] == t); }
// On Gentle, rivals make war without the last of their cunning.
static inline bool gentle(const Game *g) { return !g->difficulty; }
static inline bool raids_early(const Game *g, int player) { return habit(g, player, FIERCE) && g->turn < RAID_UNTIL; }

// Units move in rounds: those who shoot, so the others find the enemy hurt, and then the
// others. On a march, soldiers who found their own people in the way try again, twice.
// Before all that, several who can reach the same enemy attack it together: see ai_fight_together.
typedef enum { ROUND_BATTLE, ROUND_SHOOT, ROUND_MOVE, ROUND_AGAIN, ROUND_LAST } Round;

typedef enum { AI_LOOK, AI_LANDS, AI_GUARD, AI_SITES, AI_PLAN, AI_ROUTE, AI_CITIES, AI_ROADS, AI_FORTS, AI_UNITS, AI_DONE } AiPhase;

// Rebuilt every turn, so none of it needs saving.
typedef struct {
    uint8_t player, phase;
    int index, steps;
    int16_t danger[MAP_MAX][MAP_MAX];     // enemy attack strength that could land here
    int8_t site[MAP_MAX][MAP_MAX];        // worth as a city, or -1
    int8_t tight[MAP_MAX][MAP_MAX];       // the same for places too near another city to be a site
    int best_site, sites;
    Point room[MAX_CITIES];                 // where cities would fit beside each other, of those sites
    int rooms;
    PathField route;                        // to the target city, or to the rally point
    uint8_t post[MAX_UNITS];                // the city this unit guards, or NO_CITY
    uint8_t guards[MAX_CITIES];
    Point taken[MAX_CITIES];                // sites already promised to a settler
    int taken_count, searchers;     // searchers: soldiers sent this turn to look for an enemy
    int threatened;                         // the city most in danger, or -1
    int16_t worry[MAX_CITIES];              // strength of soldiers in sight who stand near it, at war or not
    int wary;                               // the city with most reason to worry, or -1
    int16_t seen_men[SEATS][UNIT_TYPES];    // soldiers, boats and planes of others in sight now
    int16_t best_guard[MAX_PLAYERS];    // the soldier on foot of each that would hold a city best, of those it sees, or NO_UNIT
    int16_t open_guns[SEATS];               // and how many of them shoot, and stand outside their towns
    uint8_t held_more[UNIT_TYPES];          // percent more that a soldier of each type is worth against those it may fight, when they come,
    uint8_t met_more[UNIT_TYPES];           // and percent more that they have when it goes to them
    int catch_worth, rider_share;           // more for quick soldiers; percent of what may come that rides
    int foe_boats, foe_planes;
    int saving;                             // gold for better arms where they matter most
    bool outarmed;                          // someone near is much stronger
    bool charge;                            // enough of the army stands before the target
    // The sea.
    uint8_t region[MAP_MAX][MAP_MAX];     // which piece of land, or 0
    bool home[256];                         // regions with a city of its own
    uint8_t region_sites[256];              // good city sites in each
    Point far_site;                         // the best one that needs a boat
    int far_sites, far_worth;
    int eyed;                               // whom it would like to attack, or -1
    bool overseas, sea_foes;                // the target needs boats; enemy boats in sight
    int boats;
    int to_come;                            // soldiers who are still on their way to them
    bool last_boat;                         // nobody else is, and those aboard are enough
    bool muster;                            // it gets ready for a war over the sea
    int travelers;                          // soldiers who are not on guard, ashore or afloat
    int round;                      // of the units: see Round
    PathField doors;                        // to enemy cities where no soldier stands
    int door_count;                         // how many there are, or -1 while nobody has looked
    Point forts[MAX_CITIES];                // where workers should build one, or a castle
    int fort_count;
    int chores;                             // tiles that are worth improving
    PathField *seeking;                     // the field being worked out, a piece at a time
    PathField gather, board, dock, pickup, landing, shore;      // see ai_plan_sea
} Ai;
extern Ai ai;

static inline int far(Point a, Point b)
{
    int dx = abs(a.x - b.x), dy = abs(a.y - b.y);
    return dx > dy ? dx : dy;
}

static inline bool mine(const Game *g, int city) { return g->cities[city].owner == ai.player; }
static inline bool sees(const Game *g, Point p) { return g->tiles[p.y][p.x].visible >> ai.player & 1; }
static inline int region_at(Point p) { return ai.region[p.y][p.x]; }
static inline bool knows(const Game *g, int player, Point p) { return g->tiles[p.y][p.x].seen >> player & 1; }

// Who stands there, as far as that player can tell: nobody, where it cannot see.
static inline int seen_soldier(const Game *g, int player, Point p) { return g->tiles[p.y][p.x].visible >> player & 1 ? unit_soldier_at(g, p) : -1; }
static inline int seen_civilian(const Game *g, int player, Point p) { return g->tiles[p.y][p.x].visible >> player & 1 ? unit_civilian_at(g, p) : -1; }

// Behind walls nobody is looking over, somebody stands: with them it is about this many times as strong as its
// people alone. And if good soldiers are about, one of those.
#define UNSEEN_GUARD 2
int ai_center_defense(const Game *g, int city);            // ai_look.c: as far as it can tell
static inline int center_defense(const Game *g, int city) { return ai_center_defense(g, city); }

// ai_cities.c: a people's own kind of soldier, while it knows nothing better, or NULL
const OwnUnit *ai_own_soldier(const Game *g, int player);
bool ai_in_its_prime(const Game *g, int player);           // and that one is made for attacking

// ai_slips.c: what makes rivals easier below Hard
typedef enum { SLIP_ITEM, SLIP_TECH, SLIP_GOLD, SLIP_WORK, SLIP_BATTLE, SLIP_SETTLE, SLIP_ROAM, SLIP_ORDERS, SLIP_PLAN, SLIPS } SlipKind;
int ai_misjudges(const Game *g, int player, SlipKind kind, int about);     // how far off it rates a choice; 0 on Hard and for people
bool ai_forgets(const Game *g, int player, SlipKind kind, int about);      // to think of it this turn

// ai_look.c
void ai_look_for_gathering(Game *g);
void ai_look(const Game *g);
void ai_look_at_lands(const Game *g);
void ai_weigh_sites(const Game *g, int row);
bool ai_sails(const Unit *u);
void ai_seek(const Game *g, bool sea, const Point *goals, int count, int limit, PathField *out);
void ai_seek_at_sea(const Game *g, const Point *goals, int count, PathField *out);

// ai_talk.c
bool ai_is_capital(const Game *g, int city);
bool ai_can_sail(const Game *g);
bool ai_within_walking(const Game *g, int other);
int ai_riches(const Game *g, int player);
void ai_talk(Game *g);
int ai_race_alarm(const Game *g, int other);               // 0, or how much they are to be stopped from winning

// ai_ahead.c
int ai_ahead(const Game *g, int city);

// ai_plans.c
bool ai_is_army(const Game *g, int unit);
void ai_plan(Game *g);
bool ai_raiding(const Game *g);
void ai_set_out(Game *g);
void ai_find_route(Game *g);
void ai_assign_guards(const Game *g);

// ai_cities.c
void ai_weigh_foes(const Game *g);
void ai_save_for_arms(const Game *g);
bool ai_new_arms(Game *g, int unit);
int ai_galleys_making(const Game *g, int player);
bool ai_wants_tall(const Game *g, int city);
void ai_run_city(Game *g, int city);
void ai_buy(Game *g);

// ai_land.c
extern int16_t ai_foes[MAX_UNITS];
extern int ai_foe_count;
extern Point ai_stands[FINDS];
extern int ai_stand_count;
typedef struct { int unit; PathField field; } Trail;
extern Trail ai_trail;
bool ai_walk(Game *g, int unit, PathField field);
bool ai_set_out_for(Game *g, int unit, const Point *goals, int count, int limit);
bool ai_go_on(Game *g, int unit);
void ai_walk_around(Game *g, int unit, PathField field);
void ai_list_foes(const Game *g, int player);
bool ai_enemy_near(const Game *g, int player, Point at, int range);
bool ai_go_home(Game *g, int unit);
#define DANGER_NEAR 3               // an enemy this close may be here next turn
bool ai_guarded(const Game *g, int player, Point at);
bool ai_hide(Game *g, int unit);
bool ai_own_fort(const Game *g, Point p);
void ai_plan_forts(const Game *g);
bool ai_man_fort(Game *g, int unit);
void ai_list_idle_land(const Game *g, int player);
bool ai_work(Game *g, int unit);

// ai_sea.c
bool ai_wants_ride(const Game *g, int unit);
void ai_plan_sea(const Game *g, int part);
bool ai_ride(Game *g, int unit);
bool ai_go_look(Game *g, int unit, Point *goals, int count, int reach, bool split);
bool ai_explore_sea(Game *g, int unit);
bool ai_run_galley(Game *g, int unit);
bool ai_run_warship(Game *g, int unit);
bool ai_needs_carrier(const Game *g);        // its war is out of reach for planes from its cities
bool ai_board_carrier(Game *g, int plane);

// ai_units.c
bool ai_settle(Game *g, int unit);
void ai_list_finds(const Game *g);
bool ai_explore(Game *g, int unit);
bool ai_find_attack(const Game *g, int unit, Point *out);
bool ai_holds_city(const Game *g, int unit);
bool ai_safe_to_leave(const Game *g, int unit, Point enemy);
bool ai_fight(Game *g, int unit);

// ai_battles.c
bool ai_stay_away(Point at);
bool ai_fight_together(Game *g);
