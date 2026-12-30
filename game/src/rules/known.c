#include "known.h"

#include <string.h>
#include "map.h"

#define WIDE (MAP_MAX + 4)                  // two more all around, where nothing is unknown
static uint8_t seen[WIDE][WIDE];            // [y + 2][x + 2]
static bool edge[MAP_MAX][MAP_MAX];
static Point list[MAP_MAX * MAP_MAX];
static int listed, whose = -1;
static Point low, high;                     // where something has been revealed since the last time

static int smaller(int a, int b) { return a < b ? a : b; }
static int larger(int a, int b) { return a > b ? a : b; }

static void nothing_new(void) { low = (Point){MAP_MAX, MAP_MAX}; high = (Point){-1, -1}; }

void known_forget(void) { whose = -1; }

void known_reveal(int player, int x, int y)
{
    if (player != whose) return;
    low = (Point){smaller(low.x, x), smaller(low.y, y)};
    high = (Point){larger(high.x, x), larger(high.y, y)};
}

static bool at_edge(int x, int y)
{
    if (!seen[y + 2][x + 2]) return false;
    for (int v = 0; v <= 4; v += 2) for (int u = 0; u <= 4; u += 2) if (!seen[y + v][x + u]) return true;
    return false;
}

const Point *known_edge(const Game *g, int player, int *count)
{
    if (whose != player) {
        whose = player;
        listed = 0;
        memset(seen, 1, sizeof seen);
        memset(edge, 0, sizeof edge);
        low = (Point){0, 0};
        high = (Point){map_size - 1, map_size - 1};
    }
    if (high.x >= 0) {
        for (int y = low.y; y <= high.y; y++) for (int x = low.x; x <= high.x; x++) seen[y + 2][x + 2] = g->tiles[y][x].seen >> player & 1;
        int kept = 0;
        for (int i = 0; i < listed; i++) {
            Point at = list[i];
            if ((edge[at.y][at.x] = at_edge(at.x, at.y))) list[kept++] = at;
        }
        listed = kept;
        for (int y = larger(low.y - 2, 1); y <= smaller(high.y + 2, map_size - 2); y++)
            for (int x = larger(low.x - 2, 1); x <= smaller(high.x + 2, map_size - 2); x++) {
                if (edge[y][x] || !at_edge(x, y)) continue;
                edge[y][x] = true;
                list[listed++] = (Point){x, y};
            }
        nothing_new();
    }
    *count = listed;
    return list;
}
