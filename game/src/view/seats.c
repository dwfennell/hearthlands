#include "seats.h"

#include "../rules/game.h"

void seats_start(Seats *s, Game *g)
{
    for (int p = 0; p < MAX_PLAYERS; p++) {
        g->now = p;
        player_start(&s->people[p], g);
    }
    g->now = 0;
    game_next_person(g);
}

// Passes on what happened. Then the list is empty, so it cannot run over or be told twice.
static void everyone_hears(Seats *s, Game *g, int but)
{
    for (int p = 0; p < g->player_count; p++) if (p != but) player_hear(&s->people[p], g, p);
    g->event_count = 0;
}

bool seats_end_turn(Seats *s, Game *g)
{
    everyone_hears(s, g, g->now);
    g->players[g->now].moved = 1;
    return !game_next_person(g);
}

void seats_begin_turn(Seats *s, Game *g)
{
    everyone_hears(s, g, MAX_PLAYERS);
    if (g->turn <= 1 && !s->people[g->now].heard_count) return;         // keeps the welcome
    player_news(&s->people[g->now], g);
}
