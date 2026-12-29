#include "tree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../rules/government.h"
#include "../rules/players.h"
#include "../rules/rules.h"
#include "../rules/units.h"

#define SAY(where, ...) snprintf(where, sizeof where, __VA_ARGS__)

// Each one stands to the right of what it needs, no box covers a line, and few lines cross. The last number is
// the lane where the lines from it go up or down. A search found this order; a test checks any change to it.
static const TreePlace PLACES[TECHS] = {
    [K_BRONZE] = {0, 0, 1},     [K_ARCHERY] = {0, 1, 1},    [K_POTTERY] = {0, 2, 0},     [K_MASONRY] = {0, 4, 3},   [K_RIDING] = {0, 5, 0},
    [K_CURRENCY] = {1, 0, 3},   [K_IRON] = {1, 1, 1},       [K_SAILING] = {1, 2, 0},     [K_WRITING] = {1, 3, 0},
    [K_GUILDS] = {2, 0, 0},     [K_NAVIGATION] = {2, 1, 1}, [K_PHILOSOPHY] = {2, 2, 1},  [K_MATHEMATICS] = {2, 3, 0}, [K_FEUDALISM] = {2, 4, 1},
    [K_BANKING] = {3, 1, 2},    [K_LEARNING] = {3, 3, 0},
    [K_GUNPOWDER] = {4, 3, 0},  [K_CHIVALRY] = {4, 4, 2},
    [K_METALLURGY] = {5, 2, 3}, [K_TACTICS] = {5, 3, 0},    [K_INDUSTRY] = {6, 1, 3}};

TreePlace tree_place(int tech) { return PLACES[tech]; }

TreePath tree_path(int need, int tech)
{
    TreePlace from = PLACES[need], to = PLACES[tech];
    TreePath p = {from.column * TREE_WIDE + TREE_BOX, from.row * TREE_HIGH + 6, 0, to.column * TREE_WIDE, to.row * TREE_HIGH + 6};
    p.y1 += from.row < to.row ? -3 : from.row > to.row ? 3 : 0;     // lines from above and below come in apart
    p.turn = p.y0 == p.y1 ? p.x1 : p.x1 - 17 + from.lane * 4;
    return p;
}

int tree_move(int tech, Point step)
{
    TreePlace from = PLACES[tech];
    int best = tech, nearest = 1000;
    for (int t = 0; t < TECHS; t++) {
        int dx = PLACES[t].column - from.column, dy = PLACES[t].row - from.row, d;
        if (step.x) {
            if (dx * step.x <= 0) continue;
            d = abs(dx) * 10 + abs(dy);
        } else {
            if (dx || dy * step.y <= 0) continue;
            d = abs(dy);
        }
        if (d < nearest) nearest = d, best = t;
    }
    return best;
}

int tree_start(const Game *g, int player, int tech)
{
    if (tech_known(g, player, tech)) return -1;
    for (int n = 0; n < 2; n++) {
        int need = TECHNOLOGIES[tech].needs[n];
        if (!tech_known(g, player, need)) return tree_start(g, player, need);
    }
    return tech;
}

static void add_name(char *line, int size, const char *start, const char *name)
{
    int n = strlen(line);
    snprintf(line + n, size - n, "%s%s", n ? ", " : start, name);
}

void tree_describe(TreeText *out, const Game *g, int tech)
{
    const TechInfo *t = &TECHNOLOGIES[tech];
    memset(out, 0, sizeof *out);
    int turns = tech_turns(g, g->now, tech), n = 1;
    if (tech_known(g, g->now, tech)) SAY(out->lines[0], "%s: Known", t->name);
    else if (tech_available(g, g->now, tech)) {
        if (turns < 0) SAY(out->lines[0], "%s: no science yet", t->name);
        else SAY(out->lines[0], "%s: %d turn%s", t->name, turns, turns == 1 ? "" : "s");
    } else {
        char needs[MENU_WIDTH + 2] = "";
        for (int i = 0; i < 2; i++) if (t->needs[i] != NO_TECH && !tech_known(g, g->now, t->needs[i])) add_name(needs, sizeof needs, "", TECHNOLOGIES[t->needs[i]].name);
        SAY(out->lines[0], "%s: Needs %s", t->name, needs);
    }
    for (int i = 0; i < UNIT_TYPES && n < TREE_LINES - 1; i++) {
        const UnitInfo *u = &UNITS[i];
        if (u->tech != tech) continue;
        if (i == U_CARAVAN) SAY(out->lines[n++], "%s: Trades far away or helps a wonder", u->name);
        else if (unit_capacity(i)) SAY(out->lines[n++], "%s: Carries %d units over the sea", u->name, unit_capacity(i));
        else SAY(out->lines[n++], "%s: attack %d defense %d%s", u->name, u->attack, u->defense, u->range > 1 ? " shoots" : u->moves > 2 && !unit_is_boat(i) ? " fast" : "");
    }
    for (int i = 0; i < BUILDING_TYPES && n < TREE_LINES - 1; i++)
        if (BUILDINGS[i].tech == tech) SAY(out->lines[n++], "%s: %s", BUILDINGS[i].name, BUILDINGS[i].help);
    if (tech == FORT_TECH && n < TREE_LINES - 1) SAY(out->lines[n++], "Forts: built by workers, +%d%% defense", FORT_PERCENT);
    if (tech == CASTLE_TECH && n < TREE_LINES - 1) SAY(out->lines[n++], "Castles: built by workers, +%d%% defense", CASTLE_PERCENT);
    for (int i = 0; i < GOVERNMENTS && n < TREE_LINES - 1; i++)
        if (GOVERNMENT[i].tech == tech) SAY(out->lines[n++], "%s: %s", GOVERNMENT[i].name, GOVERNMENT[i].good);
    for (int w = 0; w < WONDERS && n < TREE_LINES - 1; w++)
        if (WONDERS_OF_THE_WORLD[w].tech == tech) SAY(out->lines[n++], "%s: %s", WONDERS_OF_THE_WORLD[w].name, WONDERS_OF_THE_WORLD[w].help);
    for (int i = 0; i < TECHS; i++)
        if (TECHNOLOGIES[i].needs[0] == tech || TECHNOLOGIES[i].needs[1] == tech) add_name(out->lines[n], sizeof out->lines[n], "Leads to ", TECHNOLOGIES[i].name);
}

bool research_words(const Game *g, char *out, int size)
{
    int now = g->players[g->now].researching, unrest = government_unrest_turns(g, g->now);
    if (unrest) { snprintf(out, size, "Unrest: %d turn%s", unrest, unrest == 1 ? "" : "s"); return true; }
    if (now < TECHS) {
        int turns = tech_turns(g, g->now, now);
        if (turns < 0) snprintf(out, size, "%s", TECHNOLOGIES[now].name);
        else snprintf(out, size, "%s: %d turn%s", TECHNOLOGIES[now].name, turns, turns == 1 ? "" : "s");
        return true;
    }
    for (int t = 0; t < TECHS; t++) if (tech_available(g, g->now, t)) { snprintf(out, size, "L:pick research"); return true; }
    return false;
}
