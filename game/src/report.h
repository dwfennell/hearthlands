// "make AUTOPLAY=1 REPORT=1" builds game-auto-report.z64. It tells what is in the cartridge's save memory, and
// changes nothing there. tools/read_save.sh runs it on a copy of a save.
#ifndef REPORT_H
#define REPORT_H
#include "rules/city.h"
#include "rules/history.h"
#include "rules/players.h"
#include "rules/ties.h"
#include "rules/units.h"
#include "view/names.h"

#define tell_line(...) debugf("REPORT " __VA_ARGS__)

static void report_player(const Game *g, int player)
{
    static const char *RELATIONS[] = {"unmet", "peace", "war"};
    static const char *DEEDS[] = {[DEED_GIFT] = "a gift", [DEED_HELP] = "help", [DEED_CROWD] = "a city too close", [DEED_REFUSED] = "a refusal",
                                  [DEED_WAR] = "a war they began", [DEED_CITY] = "a city taken", [DEED_LEFT] = "being left by an ally"};
    const Player_State *p = &g->players[player];
    int cities = 0, people = 0, biggest = 0, men = 0;
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (c->owner != player || !c->population) continue;
        cities++, people += c->population;
        if (c->population > biggest) biggest = c->population;
    }
    for (int i = 0; i < g->unit_count; i++) if (g->units[i].active && g->units[i].owner == player && unit_is_soldier(g->units[i].type)) men += unit_men(&g->units[i]);
    tell_line("%s%s%s: land %d%%, score %d, %d cities, %d people (largest %d), %d soldiers, strength %d\n", people_name(g, player), p->human ? " (person)" : "", p->alive ? "" : " (gone)",
              g->land ? p->land * 100 / g->land : 0, p->score, cities, people, biggest, men, player_strength(g, player));
    tell_line("   gold %d (%+d), science %d (+%d), knows %d, learning %s\n", p->gold, p->gold_rate, p->science, p->science_rate, tech_count(g, player),
              p->researching == NO_TECH ? "nothing" : TECHNOLOGIES[p->researching].name);
    for (int o = 0; o < g->player_count; o++) {
        if (o == player || !p->relation[o]) continue;
        tell_line("   %s with %s for %d turns\n", RELATIONS[p->relation[o]], people_name(g, o), p->since[o]);
        if (p->human || !g->players[o].human) continue;
        tell_line("   feels %d about them: %s\n", ties_feeling(g, player, o), ties_reason(g, player, o));
        if (ties_deed(g, player, o)) tell_line("   remembers %s, from about turn %d\n", DEEDS[ties_deed(g, player, o)], ties_deed_turn(g, player, o));
    }
}

static void report_city(const Game *g, int city)
{
    const City *c = &g->cities[city];
    tell_line("   %s: %d of %d, food %+d, production %d, trade %d, making %s, %d joined, damage %d\n", city_name(g, city), c->population, city_room(g, c), c->food, c->production, c->trade,
              c->item == ITEM_NONE ? "nothing" : item_name(g, c->owner, c->item), city_links_used(c), c->damage);
    for (int b = 0; b < BUILDING_TYPES; b++) if (city_has(c, b)) tell_line("      has %s\n", building_info(g, c->owner, b)->name);
}

static void report_history(const Game *g)
{
    static const char *KINDS[] = {[NOTE_WAR] = "declares war on", [NOTE_PEACE] = "makes peace with", [NOTE_CITY] = "takes a city from", [NOTE_BEATEN] = "beats units of",
                                  [NOTE_SEIZED] = "captures workers of"};
    for (int i = 0; i < HISTORY_MOMENTS; i++) {
        if (!history_has(g, i)) continue;
        tell_line("turn %d\n", (i + 1) * HISTORY_EVERY);
        for (int p = 0; p < g->player_count; p++) {
            const Moment *m = &g->moments[i][p];
            tell_line("   %-12s land %2d%%, %2d cities, %3d people, science %3d, knows %2d, %2d soldiers, strength %d\n", people_name(g, p), m->land / 2, m->cities, m->people, m->science,
                      m->techs, m->soldiers, m->strength);
        }
    }
    for (int i = 0; i < HISTORY_NOTES && g->notes[i].kind != NOTE_NONE; i++) {
        const Note *n = &g->notes[i];
        const char *who = NOTE_WHO(n) == WILD ? "Raiders" : people_name(g, NOTE_WHO(n)), *other = NOTE_OTHER(n) == WILD ? "Raiders" : people_name(g, NOTE_OTHER(n));
        if (n->kind == NOTE_FOUNDED) tell_line("turn %d: %s found %s\n", n->turn, who, city_name(g, n->what));
        else if (n->kind == NOTE_GONE) tell_line("turn %d: %s are no more\n", n->turn, who);
        else tell_line("turn %d: %s %s %s (%d)\n", n->turn, who, KINDS[n->kind], other, n->what);
    }
}

static void report(void)
{
    for (int s = 0; s < SLOTS; s++) {
        if (!slots_info(&slots, s).used) continue;
        if (!slots_read(&slots, s, &game)) { tell_line("slot %d cannot be read\n", s + 1); continue; }
        const Game *g = &game;
        tell_line("SLOT %d: turn %d, map %ld, world %d, %d tiles across, difficulty %d, won by %d in way %d\n", s + 1, g->turn, (long)g->seed, g->world, map_size, g->difficulty, g->winner, g->win_kind);
        for (int p = 0; p < g->player_count; p++) report_player(g, p);
        for (int p = 0; p < g->player_count; p++) {
            if (!g->players[p].human) continue;
            tell_line("%s's cities and units\n", people_name(g, p));
            for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner == p && g->cities[i].population) report_city(g, i);
            for (int t = 0; t < UNIT_TYPES; t++) {
                int count = 0, hurt = 0;
                for (int i = 0; i < g->unit_count; i++) if (g->units[i].active && g->units[i].owner == p && g->units[i].type == t) count++, hurt += g->units[i].damage > 0;
                if (count) tell_line("   %d %s, %d hurt\n", count, unit_info(g, p, t)->name, hurt);
            }
            for (int t = 0; t < TECHS; t++) if (tech_known(g, p, t)) tell_line("   knows %s\n", TECHNOLOGIES[t].name);
        }
        report_history(g);
        for (int w = 0; w < WONDERS; w++) if (wonder_city(g, w) >= 0) tell_line("wonder %s in %s\n", WONDERS_OF_THE_WORLD[w].name, city_name(g, wonder_city(g, w)));
    }
    tell_line("END\n");
}

#endif
