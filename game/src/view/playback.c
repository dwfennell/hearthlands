#include "playback.h"

#include <math.h>
#include <string.h>

// Inside the picture, with room for a whole building.
static bool on_screen(Camera cam, Point at)
{
    float x = at.x - cam.x, y = at.y - cam.y;
    return fabsf(x - y) * 16 < 140 && fabsf(x + y) * 8 < 96;
}

// The most changed city among the seen changes; its first change, or -1.
static int busiest_change(const Game *g)
{
    int count[MAX_CITIES] = {0}, best = -1;
    for (int i = 0; i < g->change_count; i++) {
        const Change *c = &g->changes[i];
        if (g->tiles[c->at.y][c->at.x].seen >> g->now & 1) count[c->city]++;
    }
    for (int i = 0; i < g->change_count; i++) {
        const Change *c = &g->changes[i];
        if (!(g->tiles[c->at.y][c->at.x].seen >> g->now & 1)) continue;
        if (best < 0 || count[c->city] > count[g->changes[best].city]) best = i;
    }
    return best;
}

static void list_changes(Playback *p, Camera cam)
{
    p->count = 0;
    for (int i = 0; i < p->after->change_count; i++) {
        Point at = p->after->changes[i].at;
        if ((p->after->tiles[at.y][at.x].seen >> p->after->now & 1) && on_screen(cam, at)) p->order[p->count++] = i;
    }
}

void playback_start(Playback *p, const Game *before, const Game *after, Camera cam)
{
    p->shown = *after;
    p->after = after;
    p->home = p->away = cam;
    p->pans = false;
    p->time = p->gap = p->total = 0;
    p->applied = 0;
    list_changes(p, cam);
    int busiest = p->count ? -1 : busiest_change(after);
    if (busiest >= 0) {
        p->pans = true;
        p->away = (Camera){after->changes[busiest].at.x, after->changes[busiest].at.y};
        list_changes(p, p->away);
    }
    if (!p->count) return;

    // Put the listed tiles back as they were; the rest is already up to date.
    for (int i = 0; i < p->count; i++) {
        Point at = after->changes[p->order[i]].at;
        uint8_t seen = after->tiles[at.y][at.x].seen;
        p->shown.tiles[at.y][at.x] = before->tiles[at.y][at.x];
        p->shown.tiles[at.y][at.x].seen = seen;
        p->shown.tiles[at.y][at.x].visible = after->tiles[at.y][at.x].visible;
    }
    if (p->count > 1) p->gap = fminf(BUILD_GAP, (ALL_SECONDS - BUILD_SECONDS) / (p->count - 1));
    p->total = (p->count - 1) * p->gap + BUILD_SECONDS + (p->pans ? 2 * PAN_SECONDS + PAN_HOLD : 0);
}

static float start_time(const Playback *p, int i) { return (p->pans ? PAN_SECONDS : 0) + i * p->gap; }

static void apply(Playback *p, const Change *c)
{
    Tile *t = &p->shown.tiles[c->at.y][c->at.x];
    if (c->kind == CHANGE_ROAD) t->road = 1;
    if (c->kind == CHANGE_RAIL) t->road = t->rail = 1, t->ruins = 0;
    if (c->kind == CHANGE_FARM) t->improved = 1, t->post = p->after->tiles[c->at.y][c->at.x].post;
    if (c->kind == CHANGE_BUILD) { t->density++; t->city = c->city; t->worked = t->ruins = 0; }
    if (c->kind == CHANGE_SHRINK && t->density && --t->density == 0) t->ruins = 1;
}

bool playback_update(Playback *p, float dt, bool skip)
{
    p->time += dt;
    if (skip || p->time >= p->total) {
        p->shown = *p->after;
        p->time = p->total;
        p->applied = p->count;
        p->away = p->home;
        return false;
    }
    while (p->applied < p->count && p->time >= start_time(p, p->applied))
        apply(p, &p->after->changes[p->order[p->applied++]]);
    return true;
}

const Game *playback_game(const Playback *p) { return &p->shown; }

void playback_anims(const Playback *p, BuildAnims *out)
{
    out->count = 0;
    for (int i = 0; i < p->applied && out->count < MAX_ANIMS; i++) {
        const Change *c = &p->after->changes[p->order[i]];
        float progress = (p->time - start_time(p, i)) / BUILD_SECONDS;
        if (c->kind == CHANGE_BUILD && progress < 1 && p->time < p->total)
            out->list[out->count++] = (BuildAnim){c->at, progress};
    }
}

Camera playback_camera(const Playback *p)
{
    if (!p->pans) return p->home;
    float out = fminf(p->time, p->total - p->time) / PAN_SECONDS;
    out = fmaxf(0, fminf(1, out));
    out = out * out * (3 - 2 * out);
    return (Camera){p->home.x + (p->away.x - p->home.x) * out, p->home.y + (p->away.y - p->home.y) * out, p->home.close};
}
