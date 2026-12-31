#include "labels.h"

#include <stdbool.h>
#include <stdlib.h>

#define MOST 40
static Area room, taken[MOST];
static int count;

void labels_start(Area a) { room = a, count = 0; }
void labels_avoid(Area a) { if (count < MOST) taken[count++] = a; }

static bool overlap(const Area *a, const Area *b) { return a->x0 < b->x1 && b->x0 < a->x1 && a->y0 < b->y1 && b->y0 < a->y1; }

static Area moved(Area a, int x, int y) { return (Area){a.x0 + x, a.y0 + y, a.x1 + x, a.y1 + y}; }

// The shortest way out of whatever is there already, a few times over.
static Area clear(Area from)
{
    Area at = from;
    for (int tries = 0; tries < 4; tries++) {
        const Area *in = NULL;
        for (int i = 0; i < count && !in; i++) if (overlap(&at, &taken[i])) in = &taken[i];
        if (!in) return at;
        const struct { int x, y; } ways[] = {{0, in->y1 - at.y0}, {0, in->y0 - at.y1}, {in->x0 - at.x1, 0}, {in->x1 - at.x0, 0}};
        Area best = from;
        int least = LABEL_MOVE + 1;
        for (int i = 0; i < 4; i++) {
            Area to = moved(at, ways[i].x, ways[i].y);
            int far = abs(to.x0 - from.x0) + abs(to.y0 - from.y0);
            if (far < least && to.x0 >= room.x0 && to.x1 <= room.x1 && to.y0 >= room.y0 && to.y1 <= room.y1) least = far, best = to;
        }
        if (least > LABEL_MOVE) return from;
        at = best;
    }
    return from;                        // too crowded: better on top of another than far from its city
}

Area labels_place(Area wanted)
{
    int right = wanted.x0 < room.x0 ? room.x0 - wanted.x0 : wanted.x1 > room.x1 ? room.x1 - wanted.x1 : 0;
    int down = wanted.y0 < room.y0 ? room.y0 - wanted.y0 : wanted.y1 > room.y1 ? room.y1 - wanted.y1 : 0;
    Area at = clear(moved(wanted, right, down));
    labels_avoid(at);
    return at;
}
