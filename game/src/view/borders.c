#include "borders.h"

#include "../rules/map.h"
#include "../rules/players.h"

#define ROWS 4

static uint8_t lines[MAP_MAX][MAP_MAX];             // the sides, and 16 times the owner
static int row;

static void look_at_row(const Game *g, int y)
{
    static const Point SIDE[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int x = 0; x < map_size; x++) {
        int owner = land_holder(g, x, y), sides = 0;
        for (int i = 0; i < 4 && owner < MAX_PLAYERS; i++) sides |= (land_holder(g, x + SIDE[i].x, y + SIDE[i].y) != owner) << i;
        lines[y][x] = sides ? owner << 4 | sides : 0;
    }
}

void borders_all(const Game *g) { for (int y = 0; y < map_size; y++) look_at_row(g, y); }

void borders_some(const Game *g)
{
    for (int i = 0; i < ROWS; i++, row++) {
        if (row >= map_size) row = 0;
        look_at_row(g, row);
    }
}

int border_at(int x, int y) { return lines[y][x] & 15; }
int border_owner(int x, int y) { return lines[y][x] >> 4; }
