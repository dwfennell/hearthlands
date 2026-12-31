#include <stdbool.h>
#include <stdlib.h>
#include "check.h"
#include "../src/view/labels.h"

static const Area ROOM = {6, 22, 314, 207};

static bool overlap(Area a, Area b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1; }
static bool inside(Area a) { return a.x0 >= ROOM.x0 && a.x1 <= ROOM.x1 && a.y0 >= ROOM.y0 && a.y1 <= ROOM.y1; }
static bool same(Area a, Area b) { return a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1; }

static void a_name_with_room_stays(void)
{
    labels_start(ROOM);
    Area a = {100, 100, 160, 121};
    CHECK(same(labels_place(a), a));
}

static void names_are_not_cut_off_at_the_edges(void)
{
    const Area EDGES[] = {{-20, 100, 40, 121}, {290, 100, 350, 121}, {100, 10, 160, 31}, {100, 200, 160, 221}, {290, 200, 350, 221}};
    for (int i = 0; i < 5; i++) {
        labels_start(ROOM);
        Area at = labels_place(EDGES[i]);
        CHECK(inside(at));
        CHECK(at.x1 - at.x0 == 60 && at.y1 - at.y0 == 21);
    }
}

static void names_keep_clear_of_panels_and_each_other(void)
{
    labels_start(ROOM);
    Area corner = {240, 170, 320, 207};
    labels_avoid(corner);
    Area a = labels_place((Area){200, 180, 260, 201}), b = labels_place((Area){190, 176, 250, 197});
    CHECK(inside(a) && inside(b));
    CHECK(!overlap(a, corner) && !overlap(b, corner) && !overlap(a, b));
}

static void a_name_stays_by_its_city(void)
{
    labels_start(ROOM);
    labels_avoid((Area){0, 0, 320, 240});               // no room anywhere
    Area a = {100, 100, 160, 121};
    CHECK(same(labels_place(a), a));
    srand(3);
    for (int round = 0; round < 500; round++) {
        labels_start(ROOM);
        for (int i = 0; i < 60; i++) {                  // more than it remembers, too
            int x = 20 + rand() % 220, y = 30 + rand() % 140;
            Area at = labels_place((Area){x, y, x + 60, y + 21});
            CHECK(inside(at) && abs(at.x0 - x) + abs(at.y0 - y) <= LABEL_MOVE);
        }
    }
}

int main(void)
{
    RUN(a_name_with_room_stays); RUN(names_are_not_cut_off_at_the_edges);
    RUN(names_keep_clear_of_panels_and_each_other); RUN(a_name_stays_by_its_city);
    return FINISH();
}
