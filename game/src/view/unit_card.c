#include "unit_card.h"

#include <stdio.h>
#include "../rules/rules.h"
#include "../rules/units.h"

#define SAY(out, ...) snprintf(out, sizeof (out), __VA_ARGS__)

const char *rank_name(Rank rank)
{
    static const char *NAMES[RANKS] = {"Recruit", "Veteran", "Elite"};
    return NAMES[rank];
}

const char *squad_word(const Unit *u) { return u->squad ? " squad" : ""; }

void unit_card(const Game *g, int unit, UnitCard *out)
{
    const Unit *u = &g->units[unit];
    const UnitInfo *t = &UNITS[u->type];
    int wins = unit_wins(u), better = unit_rank_percent(u);
    Rank rank = unit_rank(u);
    *out = (UnitCard){.fights = !unit_is_civilian(u->type), .health = HEALTH - u->damage};
    out->learned = rank == RANK_ELITE ? 100 : rank == RANK_VETERAN ? (wins - VETERAN_WINS) * 100 / (ELITE_WINS - VETERAN_WINS) : wins * 100 / VETERAN_WINS;
    char more[8] = "";
    if (u->squad) SAY(more, " +%d%%", SQUAD_PERCENT);
    SAY(out->attack, "Attack %d%s", t->attack, more);
    SAY(out->defense, "Defense %d%s", t->defense, more);
    if (unit_is_plane(u->type)) SAY(out->moves, "Flies %d tiles", t->range);
    else SAY(out->moves, "Moves %d of %d", u->moves, t->moves);
    if (better) SAY(out->rank, "%s +%d%%", rank_name(rank), better);
    else SAY(out->rank, "%s", rank_name(rank));
}
