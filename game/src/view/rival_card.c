#include "rival_card.h"

#include <stdio.h>
#include <string.h>
#include "names.h"
#include "title.h"
#include "../rules/aim.h"
#include "../rules/players.h"
#include "../rules/league.h"
#include "../rules/rules.h"
#include "../rules/space.h"
#include "../rules/ties.h"

#include "say.h"

int rival_wars(const Game *g, int player)
{
    int wars = 0;
    for (int p = 0; p < g->player_count; p++) wars += p != player && p != g->now && g->players[p].alive && at_war(g, player, p);
    return wars;
}

bool memory_words(const Game *g, int player, char *out, int size)
{
    static const char *SAYS[] = {[DEED_GIFT] = "Your gift around turn %d was kind.", [DEED_HELP] = "You fought beside us around turn %d.",
        [DEED_CROWD] = "You settled too near around turn %d.", [DEED_REFUSED] = "You sent us away around turn %d.", [DEED_WAR] = "You attacked us around turn %d.",
        [DEED_CITY] = "You took our city around turn %d.", [DEED_LEFT] = "You left our alliance around turn %d."};
    int deed = ties_deed(g, player, g->now), turn = ties_deed_turn(g, player, g->now);
    if (deed == DEED_NONE || g->players[player].human) return false;
    say_words(out, size, SAYS[deed], turn ? turn : 1);
    return true;
}

const char *cause_words(int cause)
{
    static const char *SAYS[CAUSES] = {[CAUSE_BORDER] = "Your cities stand too close to ours.", [CAUSE_ROOM] = "Our people need more land. We will take yours.",
        [CAUSE_GRUDGE] = "We have endured you long enough.", [CAUSE_WEAK] = "You are weak. Your cities are ours to take.",
        [CAUSE_FEAR] = "You will not win this world while we can fight.", [CAUSE_CAPITALS] = "One capital after another. Now it is yours.",
        [CAUSE_PAID] = "Others pay us well to fight you."};
    return cause > CAUSE_NONE && cause < CAUSES ? SAYS[cause] : "The time for talk is over.";
}

bool ship_words(const Game *g, int player, char *out, int size)
{
    int city = space_city(g, player), turns = space_turns(g, player);
    if (city < 0) return false;
    if (space_flying(g, player)) say_words(out, size, "%d turn%s left (%s)", turns, turns == 1 ? "" : "s", city_name(g, city));
    else say_words(out, size, "%d of %d parts (%s)", space_count(g, player), SHIP_PARTS, city_name(g, city));
    return true;
}

bool league_words(const Game *g, int player, char *out, int size)
{
    int offices = league_offices(g, player), turns = league_turns(g, player);
    if (!offices) return false;
    if (league_leads(g, player)) say_words(out, size, "%d offices, wins in %d turn%s", offices, turns, turns == 1 ? "" : "s");
    else if (offices >= league_needed(g, player)) say_words(out, size, "%d offices, needs %s", offices, TECHNOLOGIES[LEAGUE_TECH].name);
    else say_words(out, size, "%d of %d offices", offices, league_needed(g, player));
    return true;
}

const char *hope_words(const Game *g, int player)
{
    static const char *HOPES[WAYS] = {[WAY_LAND] = "They seem to want ever more land.", [WAY_CONQUEST] = "They put their trust in a strong army.",
                                      [WAY_SPACE] = "Their scholars look to the stars.", [WAY_LEAGUE] = "They court traders everywhere."};
    const Player_State *p = &g->players[player];
    return !p->alive || p->human || p->relation[g->now] == UNMET || g->turn < AIM_SHOWS ? NULL : HOPES[p->aim % WAYS];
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
    if (!end) say_words(out, size, "At peace with everyone");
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
    static const char *MOODS[] = {[MOOD_HOSTILE] = "hostile", [MOOD_COOL] = "cool", [MOOD_NEUTRAL] = "neutral", [MOOD_FRIENDLY] = "friendly"};
    Mood mood = ties_mood(g, player, g->now);
    if (mood == MOOD_ALLY) { out->kind = TIES_ALLY; SAY(out->ties, "ALLY"); }
    if (!o->human && out->kind != TIES_WAR) {
        if (out->kind == TIES_PEACE) { SAY(out->ties, "%s", MOODS[mood]); if (mood < MOOD_NEUTRAL) out->kind = TIES_ANGRY; }
        SAY(out->mood, "%s", ties_reason(g, player, g->now));
    }
    SAY(out->land, "%d%% land, %d capital%s", land, capitals, capitals == 1 ? "" : "s");
    SAY(out->army, "Army: %s", ratio > 130 ? "stronger" : ratio < 75 ? "weaker" : "equal");
    say_wars(g, player, out->wars, sizeof out->wars);
    ship_words(g, player, out->ship, sizeof out->ship);
    league_words(g, player, out->league, sizeof out->league);
}
