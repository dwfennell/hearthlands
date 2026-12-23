#include "game.h"

#include <string.h>
#include "city.h"
#include "map.h"
#include "rules.h"
#include "units.h"

static void add_settler(Game *g, Point at)
{
    g->settlers[g->settler_count++] = (Settler){at, SETTLER_MOVES, true};
    unit_reveal(g, at, SIGHT + 1);
}

// The closest free tile to a point. A good start always has one.
static Point nearby(const Game *g, Point at)
{
    for (int range = 1; range <= START_ROOM_RANGE; range++)
        for (int y = at.y - range; y <= at.y + range; y++)
            for (int x = at.x - range; x <= at.x + range; x++)
                if ((x != at.x || y != at.y) && unit_move_cost(g, (Point){x, y})) return (Point){x, y};
    return at;
}

void game_new(Game *g, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    map_generate(g, seed);
    g->turn = 1;
    Point start = map_start(g);
    add_settler(g, start);
    add_settler(g, nearby(g, start));
}

static void clear_old_ruins(Game *g)
{
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) {
            Tile *t = &g->tiles[y][x];
            if (t->ruins && g->turn + 1 - t->claimed >= RUINS_TURNS) t->ruins = t->claimed = 0;
        }
}

void game_end_turn(Game *g)
{
    g->change_count = 0;
    for (int i = 0; i < g->city_count; i++) city_take_turn(g, i);
    roads_update(g);
    clear_old_ruins(g);
    city_assign_workers(g);
    for (int i = 0; i < g->settler_count; i++) g->settlers[i].moves = SETTLER_MOVES;
    g->turn++;
}
