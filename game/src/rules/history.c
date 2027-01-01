#include "history.h"

#include <string.h>
#include "players.h"
#include "units.h"

_Static_assert(HISTORY_MOMENTS * HISTORY_EVERY <= UINT8_MAX, "a turn does not fit in a note");

#define PAIR(who, other) ((who) << 4 | (other))

Moment history_now(const Game *g, int player)
{
    const Player_State *p = &g->players[player];
    int people = 0, cities = 0, soldiers = 0;
    if (!p->alive) return (Moment){0};
    for (int i = 0; i < g->city_count; i++)
        if (g->cities[i].owner == player && g->cities[i].population) cities++, people += g->cities[i].population;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->active && u->owner == player && unit_is_soldier(u->type)) soldiers += unit_men(u);
    }
    return (Moment){.people = people, .science = p->science_rate > 0 ? p->science_rate : 0, .strength = player_strength(g, player),
                    .land = g->land ? p->land * 200 / g->land : 0, .cities = cities, .soldiers = soldiers > UINT8_MAX ? UINT8_MAX : soldiers,
                    .techs = tech_count(g, player)};
}

void history_take(Game *g)
{
    int moment = g->turn / HISTORY_EVERY - 1;
    if (g->turn % HISTORY_EVERY || moment < 0 || moment >= HISTORY_MOMENTS) return;
    for (int p = 0; p < g->player_count; p++) g->moments[moment][p] = history_now(g, p);
}

bool history_has(const Game *g, int moment)
{
    for (int p = 0; p < g->player_count; p++) if (g->moments[moment][p].people) return true;
    return false;
}

static int note_count(const Game *g)
{
    int count = 0;
    while (count < HISTORY_NOTES && g->notes[count].kind != NOTE_NONE) count++;
    return count;
}

static void note(Game *g, NoteKind kind, int who, int other, int what)
{
    int count = note_count(g);
    if (count == HISTORY_NOTES) memmove(g->notes, g->notes + 1, --count * sizeof g->notes[0]);      // the oldest goes
    g->notes[count] = (Note){g->turn, kind, PAIR(who, other), what};
}

// Losses add up in one note for each war, or there would be no room.
static void tally(Game *g, NoteKind kind, int who, int other)
{
    for (int i = note_count(g) - 1; i >= 0; i--) {
        Note *n = &g->notes[i];
        if (n->kind == kind && n->pair == PAIR(who, other)) { if (n->what < UINT8_MAX) n->what++; return; }
        if (n->kind == NOTE_WAR && (n->pair == PAIR(who, other) || n->pair == PAIR(other, who))) break;
    }
    note(g, kind, who, other, 1);
}

void history_hear(Game *g, const Event *e)
{
    bool both = e->who < SEATS && e->other < SEATS;
    if (g->turn > HISTORY_MOMENTS * HISTORY_EVERY || e->who >= SEATS) return;
    switch ((EventKind)e->kind) {
    case EVENT_WAR: if (both) note(g, NOTE_WAR, e->who, e->other, e->what); break;
    case EVENT_PEACE: if (both) note(g, NOTE_PEACE, e->who, e->other, 0); break;
    case EVENT_CAPTURE: if (both) note(g, NOTE_CITY, e->who, e->other, e->what); break;
    case EVENT_FOUNDED: note(g, NOTE_FOUNDED, e->who, e->who, e->what); break;
    case EVENT_DESTROYED: note(g, NOTE_GONE, e->who, e->who, 0); break;
    case EVENT_SEIZED: if (both) tally(g, NOTE_SEIZED, e->who, e->other); break;
    case EVENT_SHOT_DOWN: if (both) tally(g, NOTE_BEATEN, e->who, e->other); break;
    case EVENT_FIGHT:                                   // the townspeople are no unit
        if (both && !e->extra) tally(g, NOTE_BEATEN, e->other, e->who);
        else if (both && e->foe != NOBODY) tally(g, NOTE_BEATEN, e->who, e->other);
        break;
    case EVENT_SHOT: if (both && e->extra) tally(g, NOTE_BEATEN, e->who, e->other); break;
    default: break;
    }
}

int history_count(const Game *g, NoteKind kind, int who, int other)
{
    int total = 0;
    for (int i = 0; i < HISTORY_NOTES && g->notes[i].kind != NOTE_NONE; i++) {
        const Note *n = &g->notes[i];
        if (n->kind != kind || NOTE_WHO(n) != who || (other != NOBODY && NOTE_OTHER(n) != other)) continue;
        total += kind == NOTE_SEIZED || kind == NOTE_BEATEN ? n->what : 1;
    }
    return total;
}
