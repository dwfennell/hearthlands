// The whole game state. No N64 calls anywhere in rules/.
#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>
#include <stdint.h>

#define MAP_SIZE 48
#define MAX_CITIES 32
#define MAX_SETTLERS 16
#define MAX_CHANGES 128
#define NO_CITY 0xFF

typedef enum { T_OCEAN, T_COAST, T_GRASS, T_PLAINS, T_FOREST, T_HILLS, T_MOUNTAIN } Terrain;
typedef struct { int8_t x, y; } Point;

typedef struct {
    uint8_t terrain : 3, river : 1, road : 1, seen : 1, ruins : 1;
    uint8_t density : 2, worked : 1;
    uint8_t city;           // owner of a built or worked tile, or NO_CITY
    uint16_t claimed;       // built: order it was built in; ruins: turn it fell; else 0
} Tile;

typedef struct {
    Point center;
    uint16_t population, food_store, growths, tiles;
    int16_t food, production, trade;    // per turn, after feeding citizens
} City;

typedef struct { Point at; uint8_t moves; bool active; } Settler;

typedef enum { CHANGE_BUILD, CHANGE_SHRINK, CHANGE_ROAD } ChangeKind;
typedef struct { ChangeKind kind; Point at; uint8_t city; } Change;

typedef struct {
    uint32_t seed, rng;
    uint16_t turn, claims;
    uint8_t city_count, settler_count, change_count;
    Tile tiles[MAP_SIZE][MAP_SIZE];     // [y][x]
    City cities[MAX_CITIES];
    Settler settlers[MAX_SETTLERS];
    Change changes[MAX_CHANGES];        // what the last turn did, in order
} Game;

#endif
