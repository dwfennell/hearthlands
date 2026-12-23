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


// Settlers.
#define SETTLER_MOVES 2
#define SIGHT 2                     // tiles revealed around settlers and cities
#define CITY_SPACING 3              // least distance between city centers

#endif
