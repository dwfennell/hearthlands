#include "rival_card.h"

#include <stdio.h>
#include <string.h>
#include "names.h"
#include "title.h"
#include "../rules/players.h"
#include "../rules/rules.h"

#define SAY(where, ...) snprintf(where, sizeof where, __VA_ARGS__)

int rival_wars(const Game *g, int player)
{
    int wars = 0;
    for (int p = 0; p < g->player_count; p++) wars += p != player && p != g->now && g->players[p].alive && at_war(g, player, p);
    return wars;
}

static void say_wars(const Game *g, int player, char *out, int size)
{
    int end = 0;
    for (int p = 0; p < g->player_count; p++) {
        if (p == player || !g->players[p].alive || !at_war(g, player, p)) continue;
        bool stranger = p != g->now && g->players[g->now].relation[p] == UNMET;
        int n = snprintf(out + end, size - end, "%s%s", end ? ", " : "Fights ", p == g->now ? "you" : stranger ? "a stranger" : player_name(g, p));
        end = end + n < size ? end + n : size - 1;
    }
    if (!end) snprintf(out, size, "At peace with everyone");
}

void rival_card(const Game *g, int player, RivalCard *out)
{
    const Player_State *o = &g->players[player], *me = &g->players[g->now];
    memset(out, 0, sizeof *out);
    out->people = ANYONE;
    out->title = out->leader = "";
    if (o->alive && o->relation[g->now] == UNMET) { SAY(out->name, "Someone"); SAY(out->ties, "not met"); return; }
    out->people = o->nature % PEOPLES;
    SAY(out->name, "%s", player_name(g, player));
    out->title = LEADERS[out->people].title;
    out->leader = LEADERS[out->people].name;
    if (!o->alive) { out->kind = TIES_GONE; SAY(out->ties, "destroyed"); return; }
    int left = TRUCE_TURNS - me->since[player], land = o->land * 100 / (g->land ? g->land : 1);
    int ratio = (player_strength(g, player) + 10) * 100 / (player_strength(g, g->now) + 10), capitals = player_capitals(g, player);
    out->kind = at_war(g, g->now, player) ? TIES_WAR : left > 0 ? TIES_TREATY : TIES_PEACE;
    if (out->kind == TIES_TREATY) SAY(out->ties, "treaty %d", left);
    else SAY(out->ties, out->kind == TIES_WAR ? "WAR" : "peace");
    SAY(out->land, "%d%% land, %d capital%s", land, capitals, capitals == 1 ? "" : "s");
    SAY(out->army, "Army: %s", ratio > 130 ? "stronger" : ratio < 75 ? "weaker" : "equal");
    say_wars(g, player, out->wars, sizeof out->wars);
}
