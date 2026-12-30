#include "motion.h"

#include <math.h>
#include <string.h>
#include "../rules/units.h"

static uint8_t identity(const Unit *u) { return u->active ? 1 + u->type * SEATS + u->owner : 0; }

static void place(Motion *m, const Game *g, int i)
{
    m->x[i] = g->units[i].at.x;
    m->y[i] = g->units[i].at.y;
    m->who[i] = identity(&g->units[i]);
}

void motion_reset(Motion *m, const Game *g)
{
    memset(m, 0, sizeof *m);
    for (int i = 0; i < g->unit_count; i++) place(m, g, i);
    m->events = g->event_count;
}

static void add_clash(Motion *m, Point at, float wait)
{
    int slot = 0;
    for (int i = 0; i < MAX_CLASHES; i++) if (m->clashes[i].left < m->clashes[slot].left) slot = i;
    m->clashes[slot] = (Clash){at, CLASH_SECONDS + wait};
}

void motion_update(Motion *m, const Game *g, float dt)
{
    m->time += dt;
    for (int i = 0; i < g->unit_count; i++) {
        float dx = g->units[i].at.x - m->x[i], dy = g->units[i].at.y - m->y[i], d = hypotf(dx, dy), step = SLIDE_SPEED * dt;
        if (m->who[i] != identity(&g->units[i]) || d > SLIDE_MAX || d <= step) { place(m, g, i); continue; }
        m->x[i] += dx / d * step;
        m->y[i] += dy / d * step;
    }
    for (int i = 0; i < MAX_CLASHES; i++) m->clashes[i].left = fmaxf(0, m->clashes[i].left - dt);
    m->flight.left = fmaxf(0, m->flight.left - dt);
    if (g->event_count < m->events) m->events = 0;          // a new turn began
    for (; m->events < g->event_count; m->events++) {
        const Event *e = &g->events[m->events];
        bool fight = e->kind == EVENT_FIGHT || e->kind == EVENT_SHOT;
        if (!fight || !(g->tiles[e->at.y][e->at.x].visible >> g->now & 1)) continue;
        bool plane = unit_is_plane(e->what);
        add_clash(m, e->at, plane ? FLIGHT_SECONDS / 2 : 0);
        if (plane) m->flight = (Flight){e->at, e->what, e->who, FLIGHT_SECONDS};
    }
}

bool motion_in_view(Camera cam, float x, float y)
{
    float dx = x - cam.x, dy = y - cam.y;
    int size = cam.close ? 2 : 1;
    return fabsf(dx - dy) * 16 * size < 150 && fabsf(dx + dy) * 8 * size < 100;
}

bool motion_busy(const Motion *m, const Game *g, Camera cam)
{
    for (int i = 0; i < MAX_CLASHES; i++)
        if (m->clashes[i].left > 0 && motion_in_view(cam, m->clashes[i].at.x, m->clashes[i].at.y)) return true;
    if (m->flight.left > 0 && motion_in_view(cam, m->flight.at.x, m->flight.at.y)) return true;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || (m->x[i] == u->at.x && m->y[i] == u->at.y)) continue;
        if ((u->owner == g->now || (g->tiles[u->at.y][u->at.x].visible >> g->now & 1)) && motion_in_view(cam, u->at.x, u->at.y)) return true;
    }
    return false;
}
