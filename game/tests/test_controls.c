#include <math.h>
#include "../src/view/controls.h"
#include "check.h"

#define FRAME (1 / 60.0f)
static const Point NONE = {0, 0}, RIGHT = {1, 0}, DOWN = {0, 1}, DOWN_RIGHT = {1, 1};

static bool same(Point a, Point b) { return a.x == b.x && a.y == b.y; }

// Holds a direction for a while; returns how many steps came out, and the last.
static int hold(Stepper *s, Point dir, float seconds, Point *last)
{
    int steps = 0;
    for (float t = 0; t < seconds - FRAME / 2; t += FRAME) {
        Point p = stepper_update(s, dir, FRAME);
        if (same(p, NONE)) continue;
        steps++;
        if (last) *last = p;
    }
    return steps;
}

static void every_direction_is_one_map_step(void)
{
    bool found[3][3] = {{0}};
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            Point p = screen_to_map((Point){x, y});
            CHECK(p.x >= -1 && p.x <= 1 && p.y >= -1 && p.y <= 1);
            found[p.y + 1][p.x + 1] = true;
        }
    for (int i = 0; i < 9; i++) CHECK(found[i / 3][i % 3]);     // so every tile can be reached
    CHECK(same(screen_to_map(RIGHT), (Point){1, -1}));
    CHECK(same(screen_to_map(DOWN), (Point){1, 1}));
    CHECK(same(screen_to_map(DOWN_RIGHT), (Point){1, 0}));
}

static void a_quick_tap_is_one_step(void)
{
    Stepper s = {0};
    Point last = NONE;
    int n = hold(&s, RIGHT, FRAME, &last) + hold(&s, NONE, 0.5f, &last);
    CHECK(n == 1 && same(last, RIGHT));
}

static void two_keys_make_one_diagonal(void)
{
    Stepper s = {0};
    Point last = NONE;
    int n = hold(&s, RIGHT, 2 * FRAME, &last);          // the second key lands late
    n += hold(&s, DOWN_RIGHT, 0.15f, &last);
    n += hold(&s, DOWN, 2 * FRAME, &last);              // and the first lifts early
    n += hold(&s, NONE, 0.5f, &last);
    CHECK_MSG(n == 1 && same(last, DOWN_RIGHT), "%d steps, last %d,%d", n, last.x, last.y);
}

static void holding_repeats(void)
{
    Stepper s = {0};
    CHECK(hold(&s, RIGHT, 0.3f, NULL) == 1);
    int n = hold(&s, RIGHT, 1.0f, NULL);
    CHECK_MSG(n >= 9 && n <= 11, "%d repeats in a second", n);
}

static void turning_steps_the_new_way(void)
{
    Stepper s = {0};
    Point last = NONE;
    hold(&s, RIGHT, 0.2f, NULL);
    CHECK(hold(&s, DOWN, 0.1f, &last) == 1 && same(last, DOWN));
}

static void cursor_stays_on_the_map(void)
{
    Focus f = {0};
    focus_set(&f, (Point){0, 5});
    focus_move(&f, (Point){-1, 5});
    CHECK(same(f.cursor, (Point){0, 5}));
    focus_move(&f, (Point){1, 5});
    CHECK(same(f.cursor, (Point){1, 5}));
}

static void panning_leaves_the_cursor(void)
{
    Focus f = {0};
    focus_set(&f, (Point){20, 20});
    for (int i = 0; i < 30; i++) focus_update(&f, RIGHT, FRAME);
    CHECK(same(f.cursor, (Point){20, 20}));
    CHECK_MSG(fabsf(f.cam.x - 26) < 0.1f && fabsf(f.cam.y - 14) < 0.1f, "at %.1f,%.1f", f.cam.x, f.cam.y);
    for (int i = 0; i < 60; i++) focus_update(&f, NONE, FRAME);
    CHECK(f.cam.x > 25);                                // stays where the player looked
    focus_move(&f, (Point){21, 20});
    for (int i = 0; i < 60; i++) focus_update(&f, NONE, FRAME);
    CHECK(fabsf(f.cam.x - 21) < 0.1f && fabsf(f.cam.y - 20) < 0.1f);
}

static void panning_stops_at_the_edges(void)
{
    Focus f = {0};
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            focus_set(&f, (Point){20, 20});
            for (int i = 0; i < 600; i++) focus_update(&f, (Point){x, y}, FRAME);
            CHECK(f.cam.x >= 0 && f.cam.y >= 0 && f.cam.x <= MAP_SIZE - 1 && f.cam.y <= MAP_SIZE - 1);
        }
}

int main(void)
{
    RUN(every_direction_is_one_map_step); RUN(a_quick_tap_is_one_step); RUN(two_keys_make_one_diagonal);
    RUN(holding_repeats); RUN(turning_steps_the_new_way); RUN(cursor_stays_on_the_map);
    RUN(panning_leaves_the_cursor); RUN(panning_stops_at_the_edges);
    return FINISH();
}
