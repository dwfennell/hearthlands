#include "standings.h"

#include "names.h"
#include "say.h"
#include "../rules/league.h"
#include "../rules/players.h"
#include "../rules/space.h"

static bool known(const Game *g, int player) { return player == g->now || g->players[player].relation[g->now] != UNMET; }

static int land_of(const Game *g, int player) { return g->players[player].land * 100 / (g->land ? g->land : 1); }

// Until they win if nobody stops them, or -1 if that is not near.
static int turns_to_win(const Game *g, int player)
{
    int turns = -1;
    if (!g->players[player].alive) return -1;
    if (dominion_holds(g, player)) turns = dominion_turns(g, player);
    if (space_flying(g, player) && (turns < 0 || space_turns(g, player) < turns)) turns = space_turns(g, player);
    if (league_leads(g, player) && (turns < 0 || league_turns(g, player) < turns)) turns = league_turns(g, player);
    return turns;
}

bool standings_due(const Game *g)
{
    int others = 0;
    if (g->turn < STANDINGS_FROM || g->turn % STANDINGS_EVERY || g->win_kind != WIN_NONE || !g->players[g->now].alive) return false;
    for (int p = 0; p < g->player_count; p++) others += p != g->now && g->players[p].alive && known(g, p);
    return others > 0;
}

// What else they have on the way to a win, the most telling first.
static void add_line(Menu *m, const Game *g, int player)
{
    char more[24] = "";
    int turns = turns_to_win(g, player), offices = league_offices(g, player), capitals = player_capitals(g, player);
    if (turns >= 0) SAY(more, "wins in %d turn%s", turns, turns == 1 ? "" : "s");
    else if (space_city(g, player) >= 0) SAY(more, "%d of %d ship parts", space_count(g, player), SHIP_PARTS);
    else if (offices) SAY(more, "%d of %d offices", offices, league_needed(g, player));
    else if (capitals > 1) SAY(more, "%d capitals", capitals);
    menu_add(m, player, false, "%d. %-12s %2d%% land%s%s", m->count + 1, player_name(g, player), land_of(g, player), more[0] ? "  " : "", more);
}

void menu_standings(Menu *m, const Game *g)
{
    int order[MAX_PLAYERS], count = 0, soon = -1;
    bool strangers = false;
    char title[MENU_WIDTH + 2];
    SAY(title, "The world on turn %d", g->turn);
    menu_clear(m, title);
    for (int p = 0; p < g->player_count; p++) {
        if (!g->players[p].alive) continue;
        int turns = turns_to_win(g, p);
        if (turns >= 0 && (soon < 0 || turns < turns_to_win(g, soon))) soon = p;
        if (!known(g, p)) { strangers = true; continue; }
        int at = count++;
        for (; at > 0 && land_of(g, order[at - 1]) < land_of(g, p); at--) order[at] = order[at - 1];
        order[at] = p;
    }
    for (int i = 0; i < count; i++) add_line(m, g, order[i]);
    if (!count) return;
    int first = order[0], lead = count > 1 ? land_of(g, first) - land_of(g, order[1]) : 0;
    if (soon >= 0) {
        int turns = turns_to_win(g, soon);
        if (soon == g->now) SAY(m->info[0], "You will win in %d turn%s.", turns, turns == 1 ? "" : "s");
        else if (known(g, soon)) SAY(m->info[0], "The %s will win in %d turn%s!", player_name(g, soon), turns, turns == 1 ? "" : "s");
        else SAY(m->info[0], "A stranger will win in %d turn%s!", turns, turns == 1 ? "" : "s");
    }
    else if (!lead) SAY(m->info[0], "It is close. Nobody leads.");
    else if (lead < WELL_AHEAD) SAY(m->info[0], first == g->now ? "It is close. You are just ahead." : "It is close. The %s are just ahead.", player_name(g, first));
    else SAY(m->info[0], first == g->now ? "You are well ahead, and likely to win." : "The %s are likely to win. Stop them!", player_name(g, first));
    if (strangers) SAY(m->info[1], "There are others you have not met.");
    SAY(m->note, "%d%% of the land wins.", players_dominion(g));
    m->at = -1;
    SAY(m->foot, "A:go on");
}
