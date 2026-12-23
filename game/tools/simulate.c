// Plays many games on the Mac and reports how big cities get.
// Each game has one city at the start and one at the best site 8 or more away.
#include <stdio.h>
#include <stdlib.h>
#include "../src/rules/game.h"
#include "../src/rules/map.h"
#include "../src/rules/units.h"

#define SEEDS 200
#define SEA_RANGE 3
#define APART 8

static const int CHECKPOINTS[] = {50, 100, 150, 200};
static int sizes[2][4][SEEDS * 2], people[2][4][SEEDS * 2], count[2][4];

static bool near_sea(const Game *g, Point p)
{
    for (int y = p.y - SEA_RANGE; y <= p.y + SEA_RANGE; y++)
        for (int x = p.x - SEA_RANGE; x <= p.x + SEA_RANGE; x++)
            if (!map_inside(x, y) || g->tiles[y][x].terrain == T_OCEAN) return true;
    return false;
}

static Point second_site(const Game *g, Point first)
{
    Point best = first;
    int best_score = -1;
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) {
            int dx = abs(x - first.x), dy = abs(y - first.y), score = map_site_score(g, x, y);
            if ((dx > dy ? dx : dy) < APART || score <= best_score) continue;
            best = (Point){x, y};
            best_score = score;
        }
    return best;
}

static int by_size(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

int main(void)
{
    static Game g;
    for (int seed = 1; seed <= SEEDS; seed++) {
        game_new(&g, seed);
        g.settlers[1].at = second_site(&g, g.settlers[0].at);
        unit_found(&g, 0);
        unit_found(&g, 1);
        for (int c = 0; c < 4; c++) {
            while (g.turn < CHECKPOINTS[c]) game_end_turn(&g);
            for (int i = 0; i < g.city_count; i++) {
                int inland = !near_sea(&g, g.cities[i].center), n = count[inland][c]++;
                sizes[inland][c][n] = g.cities[i].tiles;
                people[inland][c][n] = g.cities[i].population;
            }
        }
    }
    printf("tiles (people), median and lowest tenth\n");
    for (int inland = 0; inland < 2; inland++) {
        printf("%-8s %3d cities", inland ? "inland" : "coastal", count[inland][0]);
        for (int c = 0; c < 4; c++) {
            int n = count[inland][c];
            if (!n) continue;
            qsort(sizes[inland][c], n, sizeof(int), by_size);
            qsort(people[inland][c], n, sizeof(int), by_size);
            printf("   turn %d: %d (%d), %d", CHECKPOINTS[c], sizes[inland][c][n / 2], people[inland][c][n / 2], sizes[inland][c][n / 10]);
        }
        printf("\n");
    }
    return 0;
}
