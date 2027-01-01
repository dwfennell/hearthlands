#include "tree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../rules/government.h"
#include "../rules/players.h"
#include "../rules/rules.h"
#include "../rules/units.h"
#include "names.h"
#include "city_card.h"
#include "unit_card.h"

_Static_assert(SQUAD_TECH == CASTLE_TECH && BORDER_TECH == CASTLE_TECH, "they share a line");
#include "say.h"

// Each one stands to the right of what it needs, no box covers a line, and few lines cross. The third number is
// the lane where the lines from it go up or down: just before what they lead to, or with `true`, just after it.
// A search found this order, and a test checks any change to it.
static const TreePlace PLACES[TECHS] = {
    [K_BRONZE] = {0, 1, 0}, [K_POTTERY] = {0, 2, 2}, [K_ARCHERY] = {0, 3, 3}, [K_MASONRY] = {0, 4, 0}, [K_RIDING] = {0, 5, 2},
    [K_SAILING] = {1, 0, 3}, [K_IRON] = {1, 1, 2}, [K_CURRENCY] = {1, 2, 1}, [K_WRITING] = {1, 3, 0},
    [K_NAVIGATION] = {2, 0, 3}, [K_GUILDS] = {2, 1, 2}, [K_PHILOSOPHY] = {2, 2, 3, true}, [K_MATHEMATICS] = {2, 3, 2}, [K_FEUDALISM] = {2, 4, 2},
    [K_LEARNING] = {3, 2, 3}, [K_CHIVALRY] = {3, 5, 1},
    [K_PRINTING] = {4, 2, 1}, [K_GUNPOWDER] = {4, 3, 0}, [K_AGRICULTURE] = {4, 4, 1},
    [K_ENGINEERING] = {5, 2, 0}, [K_METALLURGY] = {5, 3, 3}, [K_MEDICINE] = {5, 4, 3}, [K_TACTICS] = {5, 5, 3},
    [K_BANKING] = {6, 1, 1}, [K_STEAM] = {6, 2, 3},
    [K_INDUSTRY] = {7, 2, 3}, [K_RIFLING] = {7, 3, 2},
    [K_ECONOMICS] = {8, 1, 3}, [K_ELECTRICITY] = {8, 2, 1}, [K_COMBUSTION] = {8, 3, 0},
    [K_RADIO] = {9, 2, 2}, [K_FLIGHT] = {9, 3, 0},
    [K_COMPUTERS] = {10, 2, 0}, [K_ROCKETRY] = {10, 3, 0}};

TreePlace tree_place(int tech) { return PLACES[tech]; }

TreePath tree_path(int need, int tech)
{
    TreePlace from = PLACES[need], to = PLACES[tech];
    TreePath p = {from.column * TREE_WIDE + TREE_BOX, from.row * TREE_HIGH + 6, 0, to.column * TREE_WIDE, to.row * TREE_HIGH + 6};
    p.y1 += from.row < to.row ? -3 : from.row > to.row ? 3 : 0;     // lines from above and below come in apart
    p.turn = p.y0 == p.y1 ? p.x1 : from.early ? p.x0 + 3 + from.lane * 4 : p.x1 - 17 + from.lane * 4;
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

bool tree_prize(char *out, int size, const Game *g, int tech)
{
    static const Prize PRIZES[TECHS] = PRIZE_TABLE;
    const Prize *p = &PRIZES[tech];
    if (p->kind == PRIZE_UNIT) say_words(out, size, "%s %s", p->amount == U_KNIGHT ? "free" : "a free", unit_info(g, g->now, p->amount)->name);
    else if (p->kind) say_words(out, size, "%d %s", p->amount, p->kind == PRIZE_GOLD ? "gold" : "science");
    return p->kind;
}

void tree_describe(TreeText *out, const Game *g, int tech)
{
    static const struct { uint8_t tech; const char *what; const char *gives; uint8_t amount; } MORE[] = {
        {K_ENGINEERING, "Mines, lumber mills", "production", ENGINEERING_MORE}, {K_AGRICULTURE, "Farms, fisheries", "food", AGRICULTURE_MORE},
        {K_PRINTING, "Trading posts", "trade", PRINTING_MORE}};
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
        const UnitInfo *u = unit_info(g, g->now, i);
        if (u->tech != tech) continue;
        if (i == U_CARAVAN) SAY(out->lines[n++], "%s: Trades far away or helps a wonder", u->name);
        else if (i == U_CARRIER) SAY(out->lines[n++], "%s: %d planes fly from it", u->name, CARRIER_ROOM);
        else if (unit_capacity(i)) SAY(out->lines[n++], "%s: carries %d over the sea", u->name, unit_capacity(i));
        else {
            char stats[24];
            unit_stats(g, g->now, i, stats, sizeof stats);
            SAY(out->lines[n++], "%s:%*s%s", u->name, strlen(u->name) < 12 ? 12 - (int)strlen(u->name) : 1, "", stats);
        }
    }
    for (int i = 0; i < BUILDING_TYPES && n < TREE_LINES - 1; i++)
        if (building_info(g, g->now, i)->tech == tech) SAY(out->lines[n++], "%s: %s", building_info(g, g->now, i)->name, building_info(g, g->now, i)->help);
    for (int i = 0; i < SHIP_PARTS && n < TREE_LINES - 1; i++) if (SHIP[i].tech == tech) SAY(out->lines[n++], "%s: %s", SHIP[i].name, SHIP[i].help);
    if (tech == LEAGUE_TECH && n < TREE_LINES - 1) SAY(out->lines[n++], "Trade League: offices abroad can win");
    if (tech == RIVER_TECH && n < TREE_LINES - 1) SAY(out->lines[n++], "Rivers: as good as roads");
    if (tech == PORT_TECH && n < TREE_LINES - 1) SAY(out->lines[n++], "Caravans sail from port to port");
    if (tech == RAIL_TECH && n < TREE_LINES - 1) SAY(out->lines[n++], "Railroads: go %d times as far", RAIL_TIMES);
    if (tech == FORT_TECH && n < TREE_LINES - 1) SAY(out->lines[n++], "Forts: from workers, +%d%% defense", FORT_PERCENT);
    if (tech == CASTLE_TECH && n < TREE_LINES - 1) SAY(out->lines[n++], "Castles, squads, closed borders");      // one line, as there is no room for two
    for (unsigned i = 0; i < sizeof MORE / sizeof *MORE && n < TREE_LINES - 1; i++)
        if (MORE[i].tech == tech) SAY(out->lines[n++], "%s: +%d %s", MORE[i].what, MORE[i].amount, MORE[i].gives);
    for (int good = GOOD_LATE; good < GOODS && n < TREE_LINES - 1; good++)
        if (good_tech(good) == tech) SAY(out->lines[n++], "Shows %s on the map", good_name(good));
    for (int i = 0; i < GOVERNMENTS && n < TREE_LINES - 1; i++)
        if (GOVERNMENT[i].tech == tech) SAY(out->lines[n++], "%s: %.*s", GOVERNMENT[i].name, (int)strcspn(GOVERNMENT[i].good, ","), GOVERNMENT[i].good);    // the first thing
    for (int w = 0; w < WONDERS && n < TREE_LINES - 1; w++)
        if (WONDERS_OF_THE_WORLD[w].tech == tech) SAY(out->lines[n++], "%s: %s", WONDERS_OF_THE_WORLD[w].name, WONDERS_OF_THE_WORLD[w].help);
    char prize[MENU_WIDTH];
    if (n < TREE_LINES - 1 && tech_prize(g, tech).kind && tree_prize(prize, sizeof prize, g, tech)) SAY(out->lines[n++], "First to learn it: %s", prize);
    for (int i = 0; i < TECHS; i++)
        if (TECHNOLOGIES[i].needs[0] == tech || TECHNOLOGIES[i].needs[1] == tech) add_name(out->lines[n], sizeof out->lines[n], "Leads to ", TECHNOLOGIES[i].name);
    int rows = 0;                                               // the tree shows it too, so it goes where there is no room
    for (int i = 0; i <= n; i++)
        for (const char *rest = out->lines[i]; *rest; rows++) {
            int count = wrap_words(rest, TREE_WORDS - (rest == out->lines[i] ? 0 : 2));
            rest += count + (rest[count] == ' ');
        }
    if (rows > TREE_ROOM) out->lines[n][0] = 0;
}

bool research_words(const Game *g, char *out, int size)
{
    int now = g->players[g->now].researching, unrest = government_unrest_turns(g, g->now);
    if (unrest) { say_words(out, size, "Unrest: %d turn%s", unrest, unrest == 1 ? "" : "s"); return true; }
    if (now < TECHS) {
        int turns = tech_turns(g, g->now, now);
        if (turns < 0) say_words(out, size, "%s", TECHNOLOGIES[now].name);
        else say_words(out, size, "%s: %d turn%s", TECHNOLOGIES[now].name, turns, turns == 1 ? "" : "s");
        return true;
    }
    for (int t = 0; t < TECHS; t++) if (tech_available(g, g->now, t)) { say_words(out, size, "L:pick research"); return true; }
    return false;
}
