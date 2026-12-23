// Every number worth tuning, in one place.
#ifndef RULES_H
#define RULES_H

// Map: shares are percentages of land unless noted.
#define LAND_PERCENT 48             // of the whole map, before tidying
#define MOUNTAIN_PERCENT 6
#define HILLS_PERCENT 13
#define FOREST_PERCENT 24           // of what is left after high ground
#define PLAINS_PERCENT 30           // of what is left after high ground
#define COAST_PERCENT 60            // of low land beside the ocean
#define RIVERS_WANTED 6
#define RIVER_MIN_LENGTH 7
#define LANDMASS_MIN 60             // tiles; smaller areas are islets
#define ISLET_MIN 6                 // smaller ones sink

// Start position.
#define START_ROOM_RANGE 2
#define START_ROOM_MIN 8            // buildable tiles within that range
#define START_SEA_BONUS 30          // worth this many tiles of extra room


// Settlers.
#define SETTLER_MOVES 2
#define SIGHT 2                     // tiles revealed around settlers and cities
#define CITY_SPACING 3              // least distance between city centers

// Cities.
#define FIELD_RANGE 2               // citizens work this far from any city tile
#define SURPLUS_WANTED 2            // food first until this much is left over
#define STORE_BASE 6                // food needed to grow: base + a share of population
#define STORE_PERCENT 180           // that share, in percent
#define DENSITY_MAX 3
#define ENCLOSED_SIDES 3            // sides built or unbuildable before a tile gets denser
#define RUINS_TURNS 5
#define ROAD_RANGE 6                // gap between two cities that a road will cross
#define TOUCHING_TRADE 2            // for each city that touches this one

// Food, production, trade.
#define YIELD_CENTER {2, 1, 1}
#define YIELD_RIVER {1, 0, 1}       // added to the terrain
#define YIELD_TABLE { \
    [T_OCEAN] = {0, 0, 0}, [T_COAST] = {1, 0, 2}, [T_GRASS] = {2, 0, 0}, [T_PLAINS] = {1, 1, 0}, \
    [T_FOREST] = {1, 2, 0}, [T_HILLS] = {0, 2, 0}, [T_MOUNTAIN] = {0, 0, 0} }

// Where cities like to spread. Each neighbor already in the city adds 1.
#define SCORE_TABLE { [T_COAST] = 2, [T_GRASS] = 2, [T_PLAINS] = 2, [T_FOREST] = 0, [T_HILLS] = -1 }
#define SCORE_RIVER 3
#define SCORE_ROAD 2                // beside a road
#define SCORE_JITTER 3              // random, from 0 to one less than this

#endif
