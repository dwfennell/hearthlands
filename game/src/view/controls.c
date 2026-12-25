#include "controls.h"

#include <math.h>
#include "../rules/map.h"

#define FOLLOW_RATE 10.0f       // higher eases to the cursor faster

static bool same(Point a, Point b) { return a.x == b.x && a.y == b.y; }
static bool none(Point p) { return !p.x && !p.y; }

// True if `now` is what is left of a diagonal after lifting one direction.
static bool half_lifted(Point before, Point now)
{
    return before.x && before.y && !none(now) &&
           (now.x == before.x || now.y == before.y) && !(now.x && now.y);
}

Point stepper_update(Stepper *s, Point held, float dt)
{
    const Point nothing = {0, 0};
    if (none(held)) {
        Point tapped = s->fresh ? s->dir : nothing;     // lifted before its first step
        *s = (Stepper){0};
        return tapped;
    }
    if (!same(held, s->dir)) {
        if (half_lifted(s->dir, held)) {
            if (s->fresh) return nothing;               // still counts as the diagonal
            s->wait = REPEAT_WAIT;
        } else {
            if (!s->fresh) s->wait = DIAGONAL_WAIT;
            s->fresh = true;
        }
        s->dir = held;
    }
    s->wait -= dt;
    if (s->wait > 0) return nothing;
    s->wait += s->fresh ? REPEAT_WAIT : REPEAT_EVERY;
    s->fresh = false;
    return s->dir;
}

Point screen_to_map(Point dir)
{
    int x = dir.x + dir.y, y = dir.y - dir.x;
    if (dir.x && dir.y) { x /= 2; y /= 2; }
    return (Point){x, y};
}

static float clamp(float v) { return fmaxf(0, fminf(map_size - 1, v)); }

void focus_set(Focus *f, Point at)
{
    *f = (Focus){.cursor = at, .cam = {at.x, at.y}};
}

void focus_move(Focus *f, Point to)
{
    if (!map_inside(to.x, to.y)) return;
    f->cursor = to;
    f->panned = false;
}

void focus_update(Focus *f, Point pan, float dt)
{
    if (!none(pan)) {
        f->panned = true;
        f->cam.x = clamp(f->cam.x + (pan.x + pan.y) * PAN_SPEED * dt);
        f->cam.y = clamp(f->cam.y + (pan.y - pan.x) * PAN_SPEED * dt);
    } else if (!f->panned) {
        float share = 1 - expf(-FOLLOW_RATE * dt);
        f->cam.x += (f->cursor.x - f->cam.x) * share;
        f->cam.y += (f->cursor.y - f->cam.y) * share;
    }
}
