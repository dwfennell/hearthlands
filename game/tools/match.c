// The rivals as they are now against an older version of them, two and two. Built by match.sh.
// Usage: match world first-seed games [difficulty], with the worlds numbered as in worlds.h
#include <stdio.h>
#include <stdlib.h>
#include "rules/ai.h"
#include "rules/game.h"
#include "rules/players.h"
#include "worlds.h"

void old_ai_start(Game *g, int player);
bool old_ai_step(Game *g);

static int old_seats, who;          // bit p of old_seats: player p thinks the old way

// game.c calls these in place of ai_start and ai_step.
void match_start(Game *g, int player);
bool match_step(Game *g);
void match_start(Game *g, int player) { who = player; if (old_seats >> who & 1) old_ai_start(g, player); else ai_start(g, player); }
bool match_step(Game *g) { return old_seats >> who & 1 ? old_ai_step(g) : ai_step(g); }

int main(int argc, char **argv)
{
    static Game g;
    static const int SEATINGS[] = {3, 12, 5, 10, 6, 9};
    if (argc < 4) return 1;
    int world = atoi(argv[1]), first = atoi(argv[2]), games = atoi(argv[3]), level = argc > 4 ? atoi(argv[4]) : 1, turns = 0, wins[2][WIN_LEAGUE + 1] = {{0}};
    for (int seed = first; seed < first + games; seed++) {
        game_setup_with(&g, &(GameSetup){.seed = seed, .players = 4, .difficulty = level, .world = tool_world(world), .size = tool_size(world), .people = {ANYONE, ANYONE, ANYONE, ANYONE}});
        g.players[0].human = 0;
        old_seats = SEATINGS[seed % 6];
        while (!g.win_kind) game_end_turn(&g);
        wins[old_seats >> g.winner & 1][g.win_kind]++;
        turns += g.turn;
    }
    printf("%d %d %d", world, games, turns);
    for (int old = 0; old < 2; old++) for (int k = 1; k <= WIN_LEAGUE; k++) printf(" %d", wins[old][k]);
    printf("\n");
    return 0;
}
