#include "ties.h"

#include <stdlib.h>
#include "ai.h"
#include "players.h"
#include "league.h"
#include "rules.h"
#include "space.h"

#define MOST 8
#define SAME_ENEMY 2
#define NEAR_ARMY 2
#define FEAR 4                      // of someone about to win
#define FADE_TURNS 10               // deeds are forgotten one step at a time

// --- Feelings ---

// Deeds are kept as four bits for each player, from -8 to 7.
static int warmth(const Game *g, int player, int about)
{
    int four = g->players[player].warmth[about / 2] >> (about % 2 * 4) & 15;
    return four > 7 ? four - 16 : four;
}

#define WARMEST 7
static void set_warmth(Game *g, int player, int about, int to)
{
    uint8_t *two = &g->players[player].warmth[about / 2];
    int at = about % 2 * 4;
    to = to > WARMEST ? WARMEST : to < -8 ? -8 : to;
    *two = (*two & ~(15 << at)) | (to & 15) << at;
}

// Some peoples like each other from the start, others never will. It differs from game to game.
static int liking(const Game *g, int a, int b)
{
    static const int8_t LIKING[] = {-5, -4, -2, -1, 0, 0, 1, 2, 4, 5};
    int low = a < b ? a : b, high = a < b ? b : a;
    uint32_t mix = (g->seed ^ (uint32_t)(low * 4 + high + 1) * 0x9E3779B1u) * 0x85EBCA6Bu;
    return LIKING[(mix ^ mix >> 15) % (sizeof LIKING)];
}

static bool same_enemy(const Game *g, int a, int b)
{
    for (int o = 0; o < g->player_count; o++)
        if (o != a && o != b && g->players[o].alive && at_war(g, a, o) && at_war(g, b, o)) return true;
    return false;
}

static int apart(Point a, Point b)
{
    int dx = abs(a.x - b.x), dy = abs(a.y - b.y);
    return dx > dy ? dx : dy;
}

// Only cities the founder has seen count: nobody can keep away from what they do not know of.
int ties_crowds(const Game *g, int founder, Point at)
{
    int who = 0;
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (c->owner == founder || c->owner >= g->player_count || g->players[founder].relation[c->owner] == UNMET) continue;
        if (g->tiles[c->center.y][c->center.x].seen >> founder & 1 && apart(c->center, at) < CROWD_TILES) who |= 1 << c->owner;
    }
    return who;
}

void ties_founded(Game *g, int founder, Point at)
{
    int who = ties_crowds(g, founder, at);
    for (int o = 0; o < g->player_count; o++) if (who >> o & 1) ties_warm(g, o, founder, -CROWD_GRUDGE), ties_remember(g, o, founder, DEED_CROWD);
}

// Does a city that `about` founded stand too close to an older one of theirs?
static bool crowded(const Game *g, int player, int about)
{
    for (int i = 0; i < g->city_count; i++)
        for (int j = i + 1; j < g->city_count && g->cities[i].owner == player; j++)
            if (g->cities[j].owner == about && g->cities[j].name / 16 == about && apart(g->cities[i].center, g->cities[j].center) < CROWD_TILES) return true;
    return false;
}

static bool uneasy(const Game *g, int player, int about) { return g->players[player].wary >> about & 1 && !ties_allied(g, player, about); }

static bool feared(const Game *g, int about)
{
    if (g->players[about].land * 100 >= players_dominion(g) * 4 / 5 * (g->land ? g->land : 1)) return true;
    return space_city(g, about) >= 0 || league_leads(g, about) || league_near(g, about);
}

int ties_feeling(const Game *g, int player, int about)
{
    int f = liking(g, player, about) + warmth(g, player, about);
    if (same_enemy(g, player, about)) f += SAME_ENEMY;
    if (uneasy(g, player, about)) f -= NEAR_ARMY;
    if (feared(g, about)) f -= FEAR;
    return f > MOST ? MOST : f < -MOST ? -MOST : f;
}

bool ties_welcome(const Game *g, int host, int guest)
{
    if (ties_allied(g, host, guest)) return true;
    if (g->players[host].human && g->players[guest].human) return false;
    int player = g->players[host].human ? guest : host, about = host + guest - player;      // only rivals have feelings
    return liking(g, player, about) + warmth(g, player, about) + (same_enemy(g, player, about) ? SAME_ENEMY : 0) >= FRIENDLY_FROM;
}

Mood ties_mood(const Game *g, int player, int about)
{
    int f = ties_feeling(g, player, about);
    if (ties_allied(g, player, about)) return MOOD_ALLY;
    return f >= FRIENDLY_FROM ? MOOD_FRIENDLY : f < HOSTILE_BELOW ? MOOD_HOSTILE : f < COOL_BELOW ? MOOD_COOL : MOOD_NEUTRAL;
}

const char *ties_reason(const Game *g, int player, int about)
{
    int deeds = warmth(g, player, about), taste = liking(g, player, about);
    if (uneasy(g, player, about)) return "Your army is too near.";
    if (feared(g, about)) return "They fear you will win.";
    if (deeds < 0 && deeds <= taste) return crowded(g, player, about) ? "You settled too close." : "They have a grudge.";
    if (ties_feeling(g, player, about) < COOL_BELOW) return "They distrust you.";
    if (same_enemy(g, player, about)) return "You share an enemy.";
    if (deeds > 0 && deeds >= taste) return "They are grateful.";
    return taste > 0 ? "They like your ways." : "No strong feelings.";
}

void ties_warm(Game *g, int player, int about, int by) { set_warmth(g, player, about, warmth(g, player, about) + by); }

Deed ties_deed(const Game *g, int player, int about) { return about < MAX_PLAYERS ? g->players[player].deed[about].what : DEED_NONE; }
int  ties_deed_turn(const Game *g, int player, int about) { return g->players[player].deed[about].when * DEED_TURNS; }

#define DEED_FRESH 40               // turns in which only something worse takes its place
void ties_remember(Game *g, int player, int about, Deed what)
{
    if (player >= MAX_PLAYERS || about >= MAX_PLAYERS || player == about) return;
    if (what < ties_deed(g, player, about) && g->turn < ties_deed_turn(g, player, about) + DEED_FRESH) return;
    int when = (g->turn + DEED_TURNS / 2) / DEED_TURNS;
    g->players[player].deed[about].what = what;
    g->players[player].deed[about].when = when > 31 ? 31 : when;
}

void ties_fade(Game *g, int player)
{
    if (g->turn % FADE_TURNS) return;
    for (int o = 0; o < MAX_PLAYERS; o++) {
        int w = warmth(g, player, o);
        if (w > 0 && wonder_holder(g, W_BROADCAST) == o) continue;
        if (w) set_warmth(g, player, o, w > 0 ? w - 1 : w + 1);
    }
}

// --- Gifts ---

static void pay(Game *g, int from, int to, int gold)
{
    int most = INT16_MAX - g->players[to].gold;
    g->players[from].gold -= gold;
    g->players[to].gold += gold < most ? gold : most;
}

// Each one more, while they still remember the last, is worth less to them.
int ties_gift_price(const Game *g, int from, int to)
{
    int w = warmth(g, to, from);
    return (PRESENT_GOLD + g->turn) * (2 + (w > 0 ? w : 0)) / 20 * 10;
}

bool ties_content(const Game *g, int who, int with) { return warmth(g, who, with) >= WARMEST; }

bool ties_give(Game *g, int from, int to)
{
    if (ties_content(g, to, from)) return false;
    int price = ties_gift_price(g, from, to);
    if (g->players[from].gold < price || g->players[from].relation[to] != PEACE) return false;
    pay(g, from, to, price);
    ties_warm(g, to, from, PRESENT_WARMTH);
    ties_remember(g, to, from, DEED_GIFT);
    return true;
}

// --- Alliances: the upper half of `wary` ---

int ties_ally(const Game *g, int player)
{
    for (int o = 0; o < g->player_count; o++) if (ties_allied(g, player, o) && g->players[o].alive) return o;
    return -1;
}

bool ties_allied(const Game *g, int a, int b) { return a < MAX_PLAYERS && b < MAX_PLAYERS && g->players[a].wary >> (4 + b) & 1; }

bool ties_ally_allowed(const Game *g, int a, int b)
{
    return a != b && g->players[a].relation[b] == PEACE && ties_ally(g, a) < 0 && ties_ally(g, b) < 0 && ties_deed(g, a, b) != DEED_LEFT && ties_deed(g, b, a) != DEED_LEFT;
}

static void set_allied(Game *g, int a, int b, bool on)
{
    g->players[a].wary = (g->players[a].wary & ~(16 << b)) | (on ? 16 << b : 0);
    g->players[b].wary = (g->players[b].wary & ~(16 << a)) | (on ? 16 << a : 0);
    g->players[a].offers &= ~(1 << b);
    g->players[b].offers &= ~(1 << a);
}

void ties_ally_make(Game *g, int a, int b)
{
    if (!ties_ally_allowed(g, a, b)) return;
    set_allied(g, a, b, true);
    event_add(g, (Event){.kind = EVENT_ALLIED, .who = a, .other = b});
}

void ties_ally_end(Game *g, int by, int with)
{
    if (!ties_allied(g, by, with)) return;
    set_allied(g, by, with, false);
    g->players[by].since[with] = g->players[with].since[by] = 0;
    ties_warm(g, with, by, -LEFT_GRUDGE);
    ties_remember(g, with, by, DEED_LEFT);
    event_add(g, (Event){.kind = EVENT_ALLY_LEFT, .who = by, .other = with});
}

// --- Demands: the upper half of `offers` ---

bool ties_demands(const Game *g, int rival, int person) { return g->players[rival].offers >> (4 + person) & 1; }

void ties_demand(Game *g, int rival, int person) { g->players[rival].offers |= 16 << person; }

int ties_demand_price(const Game *g, int person)
{
    int most = DEMAND_GOLD + g->turn, gold = g->players[person].gold;
    return gold < DEMAND_LEAST ? 0 : (gold < most ? gold : most) / 10 * 10;
}

void ties_demand_answer(Game *g, int rival, int person, bool pays)
{
    if (!ties_demands(g, rival, person)) return;
    g->players[rival].offers &= ~(16 << person);
    if (pays) {
        pay(g, person, rival, ties_demand_price(g, person));
        g->players[rival].since[person] = g->players[person].since[rival] = 0;      // a new treaty
        ties_warm(g, rival, person, 1);
    } else {
        if (ties_demand_price(g, person)) {                 // nobody is blamed for an empty purse
            ties_warm(g, rival, person, -REFUSED_GRUDGE);
            ties_remember(g, rival, person, DEED_REFUSED);
        }
        g->players[rival].patience = PATIENCE_TURNS;
    }
}
