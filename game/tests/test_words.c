// Every message has to fit its line, with the longest names there are.
#include <string.h>
#include "../src/rules/game.h"
#include "../src/rules/city.h"
#include "../src/rules/players.h"
#include "../src/rules/rules.h"
#include "../src/rules/units.h"
#include "../src/view/menu.h"
#include "../src/view/names.h"
#include "../src/view/player.h"
#include "../src/view/say.h"
#include "../src/view/seats.h"
#include "../src/view/standings.h"
#include "check.h"

static Game g;
static Player p;

// Two peoples with cities called Twilight Hill, and a third with long names of its own.
static void long_names(int rival)
{
    memset(&g, 0, sizeof g);
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x] = (Tile){.terrain = T_GRASS, .city = NO_CITY, .seen = 0xF, .visible = 0xF};
    g.turn = 150;
    g.player_count = 3;
    for (int o = 0; o < 3; o++) {
        int people = o == 1 ? rival : o == 0 ? DUSKMARCH : TIDEWARDENS;
        g.players[o] = (Player_State){.alive = true, .human = !o, .nature = people, .people = 1 + people, .gold = 500, .researching = NO_TECH};
        for (int k = 0; k < 3; k++) g.players[o].relation[k] = PEACE;
        g.cities[o] = (City){.center = {10 + o * 15, 20}, .owner = o, .name = 14, .population = 100, .buildings = 1u << B_LAUNCH};
        g.tiles[20][10 + o * 15] = (Tile){.terrain = T_GRASS, .density = 1, .city = o, .seen = 0xF, .visible = 0xF};
    }
    g.city_count = 3;
    player_start(&p, &g);
}

static void hear(Event e)
{
    g.events[0] = e;
    g.event_count = 1;
    p.heard_count = p.events_seen = 0;
    memset(&say_cut, 0, sizeof say_cut);
    player_news(&p, &g);
    if (say_cut.count) CHECK_MSG(false, "%d: %s", (int)strlen(say_cut.last), say_cut.last);
}

static void news_fits(void)
{
    for (int rival = 0; rival < PEOPLES; rival++)
        for (int kind = 0; kind <= EVENT_PRESENT; kind++)
            for (int side = 0; side < 3; side++) {
                int who = side == 0 ? 0 : 1, other = side == 0 ? 1 : side == 1 ? 0 : 2;
                bool unit = kind == EVENT_FIGHT || kind == EVENT_SHOT || kind == EVENT_SEIZED || kind == EVENT_RANK || kind == EVENT_SHOT_DOWN || kind == EVENT_SHUT_OUT || kind == EVENT_BROKE;
                int whats = unit ? UNIT_TYPES : kind == EVENT_TECH || kind == EVENT_FIRST ? TECHS : kind == EVENT_GOVERNMENT ? GOVERNMENTS : kind == EVENT_WAR ? CAUSES
                    : kind == EVENT_VILLAGE ? 4 : kind == EVENT_BUILT ? ITEM_PART(SHIP_PARTS) : 1;
                for (int what = 0; what < whats; what++)
                    for (int extra = 0; extra < 2; extra++) {
                        if (kind == EVENT_BROKE && extra && what >= BUILDING_TYPES) continue;
                        long_names(rival);
                        Event e = {.kind = kind, .who = who, .other = other, .what = what, .extra = extra, .foe = kind == EVENT_BROKE || kind == EVENT_BEATEN ? 0 : kind == EVENT_COVERED ? T_GRASS : unit ? what : NOBODY, .at = {10, 20}};
                        if (kind == EVENT_RANK) e.extra = extra ? RANK_ELITE : RANK_VETERAN;
                        else if (extra && (kind == EVENT_CARAVAN || kind == EVENT_BEATEN || kind == EVENT_SACKED || kind == EVENT_VILLAGE || kind == EVENT_PRESENT)) e.extra = 255;
                        hear(e);
                    }
            }
}

// What waits for an answer, and every reason for a war.
static void letters_fit(void)
{
    for (int rival = 0; rival < PEOPLES; rival++)
        for (int kind = 0; kind < 3 + CAUSES; kind++) {
            long_names(rival);
            memset(&say_cut, 0, sizeof say_cut);
            g.players[0].score = 60000;
            g.players[0].land = 4000;
            p.screen = SCREEN_MAP;
            if (kind == 0) g.players[1].offers = 1;
            else if (kind == 1) g.players[1].offers = 1 << 4;
            else g.players[1].relation[0] = g.players[0].relation[1] = WAR;
            if (kind == 2) g.players[1].offers = 1;
            if (kind > 2) p.war_from = 1, p.war_why = kind - 3;
            if (kind == 0) g.players[1].warmth[0] = 0xFF;
            player_update(&p, &g, (Input){0}, 1 / 60.0f);
            CHECK_MSG(!say_cut.count, "%d: %s", (int)strlen(say_cut.last), say_cut.last);
            if (kind) CHECK_MSG(p.screen == SCREEN_LETTER, "no letter %d", kind);
        }
}

// The game is saved as a turn begins, so whoever goes on later has to be asked again.
static void going_on_asks_what_to_study(void)
{
    static Seats s;
    long_names(TIDEWARDENS);
    seats_start(&s, &g);
    player_update(&s.people[0], &g, (Input){0}, 1 / 60.0f);
    CHECK_MSG(s.people[0].screen == SCREEN_RESEARCH, "screen %d", s.people[0].screen);
}

static void fits(const char *where)
{
    if (say_cut.count) CHECK_MSG(false, "%s, %d: %s", where, (int)strlen(say_cut.last), say_cut.last);
    memset(&say_cut, 0, sizeof say_cut);
}

static void the_menus_fit(void)
{
    static Menu m;
    for (int rule = 0; rule < GOVERNMENTS; rule++)
        for (int people = 0; people < PEOPLES; people++) {
            long_names(people);
            memset(&say_cut, 0, sizeof say_cut);
            for (int o = 0; o < 2; o++) g.players[o].techs = g.players[o].late_techs = ~0u, g.players[o].government = rule;
            g.players[0].changing = people % 2 ? 3 : 0;
            g.players[0].becoming = (rule + 1) % GOVERNMENTS;
            g.players[0].gold = 9999;
            g.players[0].gold_rate = -999;
            for (int at = 0; at < 10; at++) {
                m.at = at; menu_game(&m, &g); fits("game");
                m.at = at; menu_government(&m, &g); fits("rule");
                m.at = at; menu_rivals(&m, &g); fits("rivals");
                m.at = at; menu_talk(&m, &g, 1); fits("talk");
                m.at = at; menu_cities(&m, &g); fits("cities");
                m.at = at; menu_world(&m, &g); fits("world");
            }
            for (int leader = 0; leader < 3; leader++)
                for (int land = 10; land <= 90; land += 10)         // just ahead, well ahead and about to win
                    for (int met = 0; met < 2; met++) {
                        g.land = 1000;
                        for (int o = 0; o < 3; o++) g.players[o].land = o == leader ? land * 10 : 90;
                        g.players[2].relation[0] = met ? PEACE : UNMET;
                        menu_standings(&m, &g); fits("standings");
                    }
            for (int at = 0; at < 40; at++) {
                m.at = at; menu_wonders(&m, &g); fits("wonders");
                m.at = at; menu_city(&m, &g, 0); fits("city");
            }
        }
}

static void orders_fit(void)
{
    static Menu m;
    char words[MENU_WIDTH + 2];
    for (int type = 0; type < UNIT_TYPES; type++)
        for (int land = 0; land < 6; land++) {
            long_names(TIDEWARDENS);
            g.players[0].techs = g.players[0].late_techs = ~0u;
            Tile *t = &g.tiles[20][20];
            t->terrain = land % 3 == 0 ? T_GRASS : land % 3 == 1 ? T_FOREST : T_HILLS;
            t->improved = land > 2;
            t->post = land == 3;
            int unit = unit_add(&g, type, 0, (Point){20, 20});
            memset(&say_cut, 0, sizeof say_cut);
            for (int at = 0; at < 14; at++) { m.at = at; menu_orders(&m, &g, unit); fits(UNITS[type].name); }
            p.selected = -1;
            p.focus.cursor = (Point){20, 20};
            for (int order = 0; order <= ORDER_RAIL; order++) {
                g.units[unit].order = order;
                g.units[unit].damage = 0;
                player_info(&p, &g, words, sizeof words);
                fits(UNITS[type].name);
            }
        }
}

int main(void)
{
    RUN(news_fits); RUN(letters_fit); RUN(going_on_asks_what_to_study); RUN(the_menus_fit); RUN(orders_fit);
    return FINISH();
}
