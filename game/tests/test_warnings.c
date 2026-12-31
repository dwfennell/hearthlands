// What a person is told in time: someone about to win, an enemy near a city, and what a choice would cost.
#include "world.h"
#include "../src/rules/ai.h"
#include "../src/rules/league.h"
#include "../src/rules/ties.h"
#include "../src/view/menu.h"
#include "../src/view/names.h"
#include "../src/view/player.h"
#include "../src/view/rival_card.h"

static Player p;
static int home, theirs;

static void ready(void)
{
    world();
    g.players[0].human = 1;
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    home = settle_at(0, 6, 6);
    theirs = settle_at(1, 30, 30);
    g.players[0].techs = g.players[0].late_techs = ~0u;
    g.players[0].researching = NO_TECH;
    g.cities[home].item = ITEM_UNIT(U_WARRIOR);
    g.land = 1000;
    player_start(&p, &g);
    p.screen = SCREEN_MAP;
}

static bool news_has(const char *words)
{
    for (int i = 0; i < p.news_count; i++) if (strstr(p.news[i], words)) return true;
    return false;
}

static void turn(void) { g.event_count = 0; p.screen = SCREEN_MAP; player_news(&p, &g); player_update(&p, &g, (Input){0}, 1 / 60.0f); }

static void a_win_by_land_comes_with_a_letter(void)
{
    ready();
    g.players[1].land = players_dominion(&g) * 10 - 50;             // five points short
    turn();
    CHECK(p.screen != SCREEN_LETTER && news_has("of the land"));
    turn();
    CHECK_MSG(!news_has("of the land"), "told once");
    g.players[1].land = players_dominion(&g) * 10;
    turn();
    CHECK_MSG(p.screen == SCREEN_LETTER && p.speaker == 1 && p.offer < 0 && strstr(p.letter[1], "land"), "%s", p.letter[1]);
    turn();
    CHECK(p.screen != SCREEN_LETTER && news_has("win by land"));
}

static void nobody_is_warned_of_themselves(void)
{
    ready();
    g.players[0].land = players_dominion(&g) * 10;
    turn();
    CHECK(p.screen != SCREEN_LETTER);
}

static void a_strangers_win_names_nobody(void)
{
    ready();
    g.players[0].relation[1] = g.players[1].relation[0] = UNMET;
    g.players[1].land = players_dominion(&g) * 10 - 50;
    turn();
    CHECK(!news_has("of the land"));
    g.players[1].land = players_dominion(&g) * 10;
    turn();
    CHECK(p.screen == SCREEN_LETTER && p.speaker < 0 && !strstr(p.letter[0], player_name(&g, 1)));
}

static void an_enemy_near_a_city_is_told_once(void)
{
    ready();
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    int foe = put(U_SWORDSMAN, 1, 9, 6);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].visible = 0;
    turn();
    CHECK_MSG(!news_has("near"), "nobody has seen them");
    g.tiles[6][9].visible = 1;
    turn();
    CHECK(news_has(city_name(&g, home)) && news_has("no Walls"));
    turn();
    CHECK(!news_has("near"));
    g.units[foe].active = false;
    turn();
    g.units[foe].active = true;
    g.cities[home].buildings |= 1u << B_WALLS;
    turn();
    CHECK(news_has("near") && !news_has("no Walls"));
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    p.alarmed = 0;
    turn();
    CHECK(!news_has("near"));
}

static void enough_offices_say_what_is_missing(void)
{
    char words[MENU_WIDTH + 2];
    ready();
    for (int i = 0; i < LEAGUE_LEAST; i++) league_welcome(&g, 0, settle_at(1, 6 + i % 5 * 8, 14 + i / 5 * 8));
    CHECK(league_words(&g, 0, words, sizeof words) && strstr(words, "wins in"));
    g.players[0].techs = g.players[0].late_techs = 0;
    CHECK_MSG(league_words(&g, 0, words, sizeof words) && strstr(words, "needs Economics"), "%s", words);
}

static void the_world_page_says_who_has_no_office(void)
{
    static Menu m;
    ready();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 1;
    g.players[0].techs = g.players[0].late_techs = 0;
    menu_world(&m, &g);
    CHECK(!strstr(m.note, "office"));
    g.players[0].techs = g.players[0].late_techs = ~0u;
    menu_world(&m, &g);
    CHECK_MSG(strstr(m.note, "office") && strstr(m.note, city_name(&g, theirs)), "%s", m.note);
    for (int i = 0; i < 5; i++) settle_at(1, 6 + i * 7, 20);
    menu_world(&m, &g);
    CHECK_MSG(strstr(m.note, "more") && strlen(m.note) <= MENU_WIDTH, "%s", m.note);
    for (int i = 0; i < g.city_count; i++) league_welcome(&g, 0, i);
    menu_world(&m, &g);
    CHECK(!strstr(m.note, "No office"));
}

static void leaving_an_ally_says_what_follows(void)
{
    static Menu m;
    ready();
    ties_ally_make(&g, 0, 1);
    menu_talk(&m, &g, 1);
    CHECK_MSG(strstr(m.note, "treaty") && strlen(m.note) <= TALK_WIDTH, "%s", m.note);
}

// The list opens on what the city would choose by itself, so that A never makes Settlers by accident.
static void an_idle_city_opens_on_a_sensible_choice(void)
{
    ready();
    g.cities[home].item = ITEM_NONE;
    int wants = ai_pick_item(&g, home, false);
    p.focus.cursor = g.cities[home].center;
    p.selected = -1;
    player_update(&p, &g, (Input){.a = true}, 1 / 60.0f);
    CHECK(p.screen == SCREEN_CITY && wants != ITEM_NONE);
    CHECK_MSG(menu_value(&p.menu) == wants, "%d, not %d", menu_value(&p.menu), wants);
}

static void storm(int city)
{
    Point at = g.cities[city].center;
    for (int i = 0; i < 40 && g.cities[city].owner == 1; i++) {
        int u = put(U_TANK, 0, at.x + 1, at.y);
        while (g.units[u].active && g.units[u].moves && g.cities[city].owner == 1 && combat_attack(&g, u, at) != FIGHT_NONE) {}
        g.units[u].active = false;
    }
    CHECK(g.cities[city].owner == 0);
}

static void taking_your_own_city_back_is_no_crime(void)
{
    ready();
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    g.cities[home].owner = 1;
    storm(home);
    CHECK(ties_deed(&g, 1, 0) != DEED_CITY);
    storm(theirs);
    CHECK(ties_deed(&g, 1, 0) == DEED_CITY);
}

int main(void)
{
    RUN(a_win_by_land_comes_with_a_letter); RUN(nobody_is_warned_of_themselves); RUN(a_strangers_win_names_nobody);
    RUN(an_enemy_near_a_city_is_told_once); RUN(enough_offices_say_what_is_missing); RUN(the_world_page_says_who_has_no_office);
    RUN(leaving_an_ally_says_what_follows); RUN(an_idle_city_opens_on_a_sensible_choice); RUN(taking_your_own_city_back_is_no_crime);
    return FINISH();
}
