#include <string.h>
#include "../src/rules/game.h"
#include "../src/rules/city.h"
#include "../src/rules/map.h"
#include "../src/rules/players.h"
#include "../src/rules/rules.h"
#include "../src/rules/units.h"
#include "../src/view/player.h"
#include "check.h"

static Game g;
static Player p;

// All grass, with settlers at (20, 20) and (30, 20), the first selected.
static void meadow(void)
{
    memset(&g, 0, sizeof g);
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x] = (Tile){.terrain = T_GRASS, .city = NO_CITY};
    g.turn = 1;
    g.unit_count = 2;
    g.units[0] = (Unit){{20, 20}, SETTLER_MOVES, true};
    g.units[1] = (Unit){{30, 20}, SETTLER_MOVES, true};
    player_start(&p, &g);
}

static bool press(Input in)
{
    bool end = player_update(&p, &g, in, 1 / 60.0f);
    for (int i = 0; i < 10; i++) end |= player_update(&p, &g, (Input){0}, 1 / 60.0f);
    return end;
}

static bool cursor_at(int x, int y) { return p.focus.cursor.x == x && p.focus.cursor.y == y; }
static bool hint_has(const char *text) { return strstr(player_hint(&p, &g), text) != NULL; }

static void starts_ready_to_go(void)
{
    meadow();
    CHECK(p.selected == 0 && cursor_at(20, 20) && hint_has("A:orders") && hint_has("found city"));
}

static void selected_settler_moves_with_the_cursor(void)
{
    meadow();
    press((Input){.dir = {1, 1}});
    CHECK(g.units[0].at.x == 21 && g.units[0].at.y == 20 && cursor_at(21, 20));
}

static void blocked_settler_keeps_the_cursor(void)
{
    meadow();
    g.tiles[20][21].terrain = T_OCEAN;
    press((Input){.dir = {1, 1}});
    CHECK(g.units[0].at.x == 20 && cursor_at(20, 20));
}

static void b_lets_go_and_a_picks_up(void)
{
    meadow();
    press((Input){.b = true});
    CHECK(p.selected == -1 && hint_has("A:move settler"));
    press((Input){.dir = {1, 1}});
    CHECK(g.units[0].at.x == 20 && cursor_at(21, 20));
    press((Input){.a = true});
    CHECK(p.selected == -1 && g.city_count == 0);
    press((Input){.dir = {-1, -1}});
    press((Input){.a = true});
    CHECK(p.selected == 0 && g.city_count == 0);
}

static void a_founds_a_city(void)
{
    meadow();
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_ORDERS && g.city_count == 0);              // no city by accident
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_CITY && player_menu(&p)->count > 2);        // what should it make?
    press((Input){.b = true});
    CHECK(g.city_count == 1 && p.selected == -1 && hint_has("R:next unit"));
}

static void too_close_says_so(void)
{
    meadow();
    g.units[1].at = (Point){21, 20};
    press((Input){.a = true});
    press((Input){.a = true});
    press((Input){.b = true});
    press((Input){.r = true});
    CHECK(p.selected == 1 && cursor_at(21, 20) && hint_has("Can't settle here"));
    press((Input){.a = true});
    CHECK(g.city_count == 1 && p.selected == 1);
}

static void r_goes_to_the_next_settler(void)
{
    meadow();
    press((Input){.r = true});
    CHECK(p.selected == 1 && cursor_at(30, 20));
    press((Input){.r = true});
    CHECK(p.selected == 0 && cursor_at(20, 20));
}

static void r_with_nobody_waiting_does_nothing(void)
{
    meadow();
    g.units[0].active = g.units[1].active = false;
    p.selected = -1;
    press((Input){.r = true});
    CHECK(p.selected == -1 && cursor_at(20, 20) && hint_has("START:end turn"));
}

static void start_ends_the_turn_once(void)
{
    meadow();
    int ends = 0;
    ends += player_update(&p, &g, (Input){.start = true}, 1 / 60.0f);
    for (int i = 0; i < 30; i++) ends += player_update(&p, &g, (Input){0}, 1 / 60.0f);
    CHECK(ends == 1);
}

static void too_few_moves_says_so(void)
{
    meadow();
    g.tiles[20][21].terrain = T_FOREST;
    g.units[0].moves = 1;
    press((Input){.dir = {1, 1}});
    CHECK(g.units[0].at.x == 20 && hint_has("Too few moves"));
    press((Input){.dir = {-1, -1}});
    CHECK(g.units[0].at.x == 19 && !hint_has("Too few moves"));
    g.units[0] = (Unit){{20, 20}, 1, true};
    press((Input){.dir = {1, 1}});
    press((Input){.start = true});
    CHECK(!hint_has("Too few moves"));
}

static void no_affordable_step_means_end_turn(void)
{
    meadow();
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) if (u || v) g.tiles[20 + v][20 + u].terrain = T_FOREST;
    g.units[0].moves = 1;
    g.units[1].moves = 0;
    CHECK(hint_has("START:end turn"));
}

static void boxed_in_says_so(void)
{
    meadow();
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) if (u || v) g.tiles[20 + v][20 + u].terrain = T_OCEAN;
    g.units[1].moves = 0;
    CHECK(hint_has("No way out"));
    CHECK(press((Input){.start = true}));
}

static void wait_a_moment(void) { for (int i = 0; i < 60; i++) player_update(&p, &g, (Input){0}, 1 / 60.0f); }

static void r_visits_everyone(void)
{
    meadow();
    CHECK(hint_has("R:next unit") && !hint_has("START"));
    press((Input){.r = true});
    CHECK(p.selected == 1 && g.units[0].moves && hint_has("START:end turn"));       // everyone has had a turn
    press((Input){.r = true});
    CHECK(p.selected == 0 && hint_has("START:end turn"));                           // going round again is fine
    CHECK(press((Input){.start = true}));
    player_news(&p, &g);
    CHECK(hint_has("R:next unit"));                                                 // a new turn asks again
}

static void r_visits_idle_cities_too(void)
{
    meadow();
    int city = unit_found(&g, 0);
    g.units[1].moves = 0;
    p.selected = -1;
    CHECK(hint_has("R:next city") && !hint_has("START"));
    press((Input){.r = true});
    CHECK(p.screen == SCREEN_CITY && p.city == city);
    press((Input){.b = true});                                                      // left idle on purpose
    CHECK(hint_has("START:end turn") && press((Input){.start = true}));
}

static void hold_lasts_and_wait_does_not(void)
{
    meadow();
    static Menu m;
    menu_orders(&m, &g, 0);
    int row = 0;
    while (row < m.count - 1 && !strstr(m.lines[row].text, "Hold")) row++;
    CHECK(strstr(m.lines[row].text, "Hold") != NULL);
    press((Input){.a = true});
    p.menu.at = row;
    press((Input){.a = true});                              // hold the first
    CHECK(p.selected == -1 && g.units[0].order != ORDER_NONE);
    press((Input){.r = true});
    CHECK(p.selected == 1);
    press((Input){.z = true});                              // the second waits
    game_end_turn(&g);
    player_news(&p, &g);
    CHECK(p.selected == -1 && unit_next_waiting(&g, -1) == 1);
                                // go to the first: it obeys again
    p.focus.cursor = g.units[0].at;
    press((Input){.a = true});
    press((Input){.dir = {1, 1}});
    CHECK(g.units[0].at.x == 21 && g.units[0].order == ORDER_NONE);
}

static void start_ends_early(void)
{
    meadow();
    CHECK(hint_has("R:next unit") && press((Input){.start = true}));
}

static void only_r_moves_on(void)               // with the setting off
{
    meadow(); g.players[0].by_hand = 1;                                               // out of moves
    g.units[0].type = U_SCOUT;
    g.units[0].moves = 1;
    press((Input){.dir = {-1, -1}});
    wait_a_moment();
    CHECK(!g.units[0].moves && p.selected == 0 && hint_has("R:next unit"));
    meadow(); g.players[0].by_hand = 1;                                               // after an order
    press((Input){.z = true});
    wait_a_moment();
    CHECK(p.selected == -1 && cursor_at(20, 20) && hint_has("R:next unit"));
    meadow(); g.players[0].by_hand = 1;                                               // after a city's choice
    for (int i = 0; i < 3; i++) press((Input){.a = true});
    CHECK(g.city_count == 1 && p.screen == SCREEN_MAP && p.selected == -1 && cursor_at(20, 20));
    game_end_turn(&g);                                      // at the start of a turn
    player_news(&p, &g);
    p.screen = SCREEN_MAP;
    CHECK(p.selected == -1 && cursor_at(20, 20) && hint_has("R:next unit"));
}

// Two players at war, with a spearman of ours facing a warrior.
static void standoff(void)
{
    meadow();
    g.player_count = 2;
    g.players[0] = (Player_State){.alive = 1, .human = 1, .gold = 500, .researching = K_POTTERY};
    g.players[1] = (Player_State){.alive = 1, .researching = NO_TECH};
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    g.units[0] = (Unit){{20, 20}, 2, true, .type = U_SWORDSMAN};
    g.units[1] = (Unit){{21, 20}, 2, true, .type = U_WARRIOR, .owner = 1};
    units_see(&g);
    player_start(&p, &g);
}

static void asks_before_attacking(void)
{
    standoff();
    press((Input){.dir = {1, 1}});
    CHECK(p.screen == SCREEN_ATTACK && strstr(player_menu(&p)->info[1], "%") && g.units[1].active);
    press((Input){.b = true});
    CHECK(p.screen == SCREEN_MAP && g.units[1].active && g.units[0].at.x == 20);
    press((Input){.dir = {1, 1}});
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_MAP && g.event_count == 1 && g.events[0].kind == EVENT_FIGHT);
}

static void start_does_nothing_in_a_menu(void)
{
    standoff();
    press((Input){.l = true});
    CHECK(p.screen == SCREEN_GAME && !press((Input){.start = true}));
    press((Input){.b = true});
    CHECK(p.screen == SCREEN_MAP && press((Input){.start = true}));
}

static void city_screen_sets_and_buys(void)
{
    standoff();
    g.units[1].active = false;
    g.units[0] = (Unit){{20, 20}, 2, true};
    player_start(&p, &g);
    press((Input){.a = true});
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_CITY && p.menu.count == 6 && p.menu.at == 1);        // settler, worker, scout, warrior, temple, wealth
    press((Input){.a = true});
    CHECK(g.cities[0].item == ITEM_UNIT(U_WORKER) && p.screen == SCREEN_MAP);
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_CITY);
    press((Input){.r = true});
    CHECK(g.players[0].gold < 500 && g.cities[0].build_store == city_item_cost(&g, 0, ITEM_UNIT(U_WORKER)));
    press((Input){.z = true});
    CHECK(g.cities[0].automatic);
}

static void warns_of_the_exhibition_once(void)
{
    standoff();
    int city = 0;
    g.city_count = 1;
    g.cities[city] = (City){.center = {30, 30}, .owner = 1, .item = ITEM_BUILDING(B_EXHIBITION), .population = 9};
    player_news(&p, &g);
    CHECK(p.news_count == 1 && strstr(p.news[0], "Exhibition"));
    player_news(&p, &g);
    CHECK(p.news_count == 0);
}

static void peace_offers_wait_for_an_answer(void)
{
    standoff();
    g.players[1].offers = 1;
    press((Input){0});
    CHECK(p.screen == SCREEN_LETTER);
    press((Input){.b = true});
    CHECK(at_war(&g, 0, 1) && !g.players[1].offers);
    g.players[1].offers = 1;
    press((Input){0});
    press((Input){.a = true});
    CHECK(!at_war(&g, 0, 1) && p.screen == SCREEN_MAP);
}

static void long_walks_carry_on(void)
{
    standoff();
    unit_go(&g, 0, (Point){20, 28});
    CHECK(g.units[0].order == ORDER_GOTO && g.units[0].at.y == 22);
    for (int i = 0; i < 6; i++) game_end_turn(&g);
    CHECK(!g.units[0].active || (g.units[0].at.y == 28 && g.units[0].order == ORDER_NONE));
}

// Random buttons for a long time must never break anything.
static void mashing_is_safe(void)
{
    for (int seed = 1; seed <= 4; seed++) {
        game_setup(&g, seed, 3, 1);
        player_start(&p, &g);
        uint32_t r = seed;
        for (int frame = 0; frame < 25000; frame++) {
            uint32_t n = rng_next(&r);
            Input in = {.dir = {(int)(n % 3) - 1, (int)(n / 3 % 3) - 1}, .a = n >> 8 & 1, .b = (n >> 9 & 7) == 0, .r = (n >> 12 & 7) == 0,
                        .l = (n >> 15 & 15) == 0, .z = (n >> 19 & 7) == 0, .start = (n >> 22 & 15) == 0};
            if (player_update(&p, &g, in, 0.05f)) { game_end_turn(&g); player_news(&p, &g); }
            CHECK(map_inside(p.focus.cursor.x, p.focus.cursor.y) && p.selected < g.unit_count);
            CHECK(p.menu.count == 0 || p.menu.at < p.menu.count);
            if (p.quit) { p.quit = false; p.screen = SCREEN_MAP; }
        }
        CHECK_MSG(g.turn > 20, "only turn %d", g.turn);
    }
}

// --- Found in review ---

static void a_seized_unit_is_let_go(void)
{
    standoff();
    CHECK(p.selected == 0);
    g.units[0].owner = 1;
    press((Input){.dir = {-1, -1}});
    CHECK(p.selected == -1 && g.units[0].at.x == 20 && g.units[0].at.y == 20);
}

static void refusing_peace_lasts_a_while(void)
{
    standoff();
    g.units[2] = (Unit){{10, 10}, 2, true};
    g.units[3] = (Unit){{35, 35}, 2, true, .owner = 1};
    g.unit_count = 4;
    unit_found(&g, 2);
    unit_found(&g, 3);
    int letters = 0;
    for (int turn = 0; turn < 10; turn++) {
        g.players[1].since[0] = g.players[0].since[1] = 100;
        game_end_turn(&g);
        press((Input){0});
        if (p.screen == SCREEN_LETTER && p.offer == 1) { letters++; press((Input){.b = true}); }
        p.screen = SCREEN_MAP;
    }
    CHECK_MSG(letters == 1, "%d letters", letters);
}

static void disbanding_asks_first(void)
{
    standoff();
    press((Input){.a = true});
    press((Input){.dir = {0, -1}});
    press((Input){.a = true});
    CHECK(g.units[0].active && p.screen == SCREEN_DISBAND);
    press((Input){.b = true});
    CHECK(g.units[0].active && p.screen == SCREEN_MAP);
    press((Input){.a = true});
    press((Input){.dir = {0, -1}});
    press((Input){.a = true});
    press((Input){.a = true});
    CHECK(!g.units[0].active);
}

static bool news_has(const char *text)
{
    for (int i = 0; i < p.news_count; i++) if (strstr(p.news[i], text)) return true;
    return false;
}

static void news_comes_two_lines_at_a_time(void)
{
    standoff();
    p.news_count = 0;
    for (int i = 0; i < 5; i++) player_tell(&p, (const char *[]){"one", "two", "three", "four", "five"}[i]);
    CHECK(p.news_count == 5 && NEWS_SHOWN == 2);
    for (int i = 0; i < 200 && news_has("one"); i++) player_update(&p, &g, (Input){0}, 0.05f);
    CHECK_MSG(p.news_count == 3 && !strcmp(p.news[0], "three"), "%d, %s", p.news_count, p.news[0]);
    for (int i = 0; i < 200 && news_has("three"); i++) player_update(&p, &g, (Input){0}, 0.05f);
    CHECK(p.news_count == 1 && !strcmp(p.news[0], "five"));
    for (int i = 0; i < 200; i++) player_update(&p, &g, (Input){0}, 0.05f);
    CHECK(p.news_count == 0);
}

static void shots_and_meetings_are_told(void)
{
    standoff();
    g.events[g.event_count++] = (Event){.kind = EVENT_SHOT, .who = 1, .other = 0, .what = U_ARCHER, .foe = U_SPEARMAN, .extra = 1};
    player_news(&p, &g);
    CHECK(news_has("Spearmen"));
    standoff();
    g.events[g.event_count++] = (Event){.kind = EVENT_MET, .who = 0, .other = 1};       // while walking
    press((Input){0});
    CHECK(news_has("You meet"));
}

static void the_defeated_still_see_the_ending(void)
{
    standoff();
    g.players[0].alive = 0;
    press((Input){0});
    CHECK(p.screen == SCREEN_LETTER);
    press((Input){.a = true});
    g.win_kind = WIN_SCORE;
    g.winner = 1;
    press((Input){0});
    CHECK(p.screen == SCREEN_ENDING);
}

static void small_cities_cannot_pick_settlers(void)
{
    standoff();
    g.units[1].active = false;
    g.units[0] = (Unit){{20, 20}, 2, true};
    int city = unit_found(&g, 0);
    static Menu m;
    menu_city(&m, &g, city);
    CHECK(m.lines[0].value == ITEM_UNIT(U_SETTLER) && !m.lines[0].on && strstr(m.note, "4 people"));
}

// Sea from x = 21, with a galley waiting beside the first settlers.
static void harbor(void)
{
    meadow();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 21; x < MAP_SIZE; x++) g.tiles[y][x] = (Tile){.terrain = T_OCEAN, .city = NO_CITY, .sea = 1};
    g.player_count = 1;
    g.players[0].alive = g.players[0].human = 1;
    g.units[1] = (Unit){{21, 20}, 5, true, .type = U_GALLEY};
}

static void walking_onto_a_boat_boards_it(void)
{
    harbor();
    press((Input){.dir = {1, 1}});
    CHECK(unit_aboard(&g, 0) && p.selected == -1 && p.news_count == 1 && strstr(p.news[0], "aboard"));
    CHECK(hint_has("R:next unit"));
    press((Input){.r = true});
    CHECK(p.selected == 1);
    char info[60];
    player_info(&p, &g, info, sizeof info);
    CHECK(strstr(info, "1 aboard"));
}

static void pushing_at_the_shore_lands_them(void)
{
    harbor();
    unit_move(&g, 0, 1, 0);
    p.selected = 1;
    press((Input){.dir = {-1, -1}});
    CHECK(unit_aboard(&g, 0) && strstr(p.news[0], "next turn"));       // they boarded only now
    units_refresh(&g);
    p.news_count = 0;
    CHECK(hint_has("Push"));
    press((Input){.dir = {-1, -1}});
    CHECK(g.units[0].at.x == 20 && g.units[1].at.x == 21 && p.selected == 1);
}

static void passengers_can_be_picked_from_the_menu(void)
{
    harbor();
    unit_move(&g, 0, 1, 0);
    units_refresh(&g);
    p.selected = 1;
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_ORDERS && p.menu.lines[0].value == DO_CARGO && strstr(p.menu.lines[0].text, "Settlers"));
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_MAP && p.selected == 0);
    press((Input){.dir = {-1, 0}});
    CHECK(!unit_aboard(&g, 0));
}

static void disbanding_a_boat_mentions_who_is_aboard(void)
{
    harbor();
    g.units[0].type = U_WORKER;
    unit_move(&g, 0, 1, 0);
    units_refresh(&g);
    p.selected = 1;
    press((Input){.a = true});
    while (p.menu.at >= 0 && p.menu.lines[p.menu.at].value != DO_DISBAND) {
        int was = p.menu.at;
        menu_move(&p.menu, 1);
        if (p.menu.at <= was) break;
    }
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_DISBAND && strstr(p.menu.info[1], "aboard"));
    p.screen = SCREEN_MAP;
    p.selected = 0;
    press((Input){.a = true});
    for (int i = 0; i < p.menu.count; i++) CHECK(p.menu.lines[i].value != DO_AUTO);
}

static void capitals_are_told(void)
{
    standoff();
    g.units[2] = (Unit){{10, 10}, 2, true};
    g.units[3] = (Unit){{35, 35}, 2, true, .owner = 1};
    g.unit_count = 4;
    unit_found(&g, 2);
    int theirs = unit_found(&g, 3);
    static Menu m;
    menu_rivals(&m, &g);
    CHECK(strstr(m.info[1], "1 of 2 capitals"));
    g.events[g.event_count++] = (Event){.kind = EVENT_CAPTURE, .who = 1, .other = 2, .what = theirs};
    player_news(&p, &g);
    bool told = false;
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "capital") != NULL;
    CHECK(told);
}

// The page about rivals says what each is known for, and the cursor only visits rivals.
static void rivals_are_described(void)
{
    standoff();
    g.players[1].people = 1 + FROSTMERE;
    g.players[1].nature = FROSTMERE;
    static Menu m;
    menu_rivals(&m, &g);
    CHECK(m.count == 1 && strstr(m.about[0], "Slow to anger") && !m.about[1][0]);
    g.players[1].wary = 1;
    menu_rivals(&m, &g);
    CHECK(m.count == 1 && strstr(m.about[1], "wary"));
    g.events[g.event_count++] = (Event){.kind = EVENT_WARY, .who = 1, .other = 0};
    player_news(&p, &g);
    bool told = false;
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "wary of your army") != NULL;
    CHECK(told);
}

static void hold_stick(Point dir, int frames) { for (int i = 0; i < frames; i++) player_update(&p, &g, (Input){.dir = dir}, 1 / 60.0f); }

static void the_next_unit_comes_by_itself(void)
{
    meadow();
    press((Input){.dir = {1, 1}});
    wait_a_moment();
    CHECK(p.selected == 0 && g.units[0].moves);                                     // it can still move
    g.units[0].moves = 1;
    hold_stick((Point){1, 1}, 120);                                                 // the last step, and the stick is still held
    CHECK(p.selected == 0 && !g.units[0].moves && g.units[1].at.x == 30 && !hint_has("Too few moves"));
    press((Input){0});
    CHECK(p.selected == 0);                                                         // time to see where it went
    wait_a_moment();
    CHECK(p.selected == 1 && cursor_at(30, 20) && g.units[1].at.x == 30);
    press((Input){.z = true});
    wait_a_moment();
    CHECK(p.selected == -1 && hint_has("START:end turn"));                          // nobody is left, and the turn is still yours
}

static void orders_bring_the_next_unit_too(void)
{
    meadow();
    press((Input){.z = true});
    wait_a_moment();
    CHECK(p.selected == 1);
    meadow();
    press((Input){.a = true});
    press((Input){.a = true});                                                      // a city, and what it should make
    wait_a_moment();
    CHECK(p.screen == SCREEN_CITY && p.selected == -1);
    press((Input){.b = true});
    wait_a_moment();
    CHECK(p.screen == SCREEN_MAP && p.selected == 1);
}

// Whoever looks around or picks for themselves is left alone.
static void picking_yourself_comes_first(void)
{
    static const Input OTHER[] = {{.dir = {1, 1}}, {.pan = {1, 0}}, {.b = true}, {.l = true}};
    for (int i = 0; i < 4; i++) {
        meadow();
        press((Input){.z = true});
        press(OTHER[i]);
        if (p.screen != SCREEN_MAP) press((Input){.b = true});
        wait_a_moment();
        CHECK_MSG(p.selected == -1, "input %d", i);
    }
    meadow();
    g.units[g.unit_count++] = (Unit){{10, 10}, SETTLER_MOVES, true};
    press((Input){.r = true});                                                      // the first was passed over on purpose
    press((Input){.z = true});
    wait_a_moment();
    CHECK(p.selected == 2);
    press((Input){.z = true});
    wait_a_moment();
    CHECK(p.selected == -1 && !press((Input){0}));
}

static void a_new_turn_starts_with_someone(void)
{
    meadow();
    p.selected = -1;
    player_news(&p, &g);
    wait_a_moment();
    CHECK(p.selected == 0);
    g.players[0].by_hand = 1;
    p.selected = -1;
    player_news(&p, &g);
    wait_a_moment();
    CHECK(p.selected == -1);
}

static void cities_come_before_units(void)
{
    meadow();
    g.player_count = 1;
    g.players[0].human = g.players[0].alive = 1;
    int busy = unit_found(&g, 0);
    g.units[g.unit_count++] = (Unit){{40, 20}, SETTLER_MOVES, true};
    int idle = unit_found(&g, g.unit_count - 1);
    g.cities[busy].item = ITEM_UNIT(U_SCOUT);
    p.selected = 1;                                         // left from the turn before
    p.focus.cursor = g.cities[busy].center;
    player_news(&p, &g);
    strcpy(p.learned, "Learned: Pottery");
    wait_a_moment();
    CHECK(p.screen == SCREEN_RESEARCH);                     // first what to study
    press((Input){.b = true});
    wait_a_moment();
    CHECK(p.screen == SCREEN_CITY && p.city == idle);       // then the city with nothing to do, not the busy one
    press((Input){.b = true});
    wait_a_moment();
    CHECK(p.screen == SCREEN_MAP && p.selected == 1);       // then the units, and the city does not ask twice
}

static void a_busy_city_does_not_ask(void)
{
    meadow();
    int busy = unit_found(&g, 0);
    g.units[1].active = false;
    g.cities[busy].item = ITEM_UNIT(U_SCOUT);
    p.selected = -1;
    p.focus.cursor = g.cities[busy].center;
    player_news(&p, &g);
    p.learned[0] = 0;
    wait_a_moment();
    CHECK(p.screen == SCREEN_MAP && p.selected == -1 && !strncmp(player_hint(&p, &g), "START:end turn", 14));
}

// L opens a book. Sideways turns its pages, round and round, and B or L closes it from any of them.
static void the_menu_is_a_book(void)
{
    static const int PAGES[] = {SCREEN_CITIES, SCREEN_RIVALS, SCREEN_WONDERS, SCREEN_GOVERNMENT, SCREEN_HELP, SCREEN_GAME};
    meadow();
    press((Input){.l = true});
    CHECK(p.screen == SCREEN_GAME && p.menu.tab == 1);
    for (int i = 0; i < BOOK_TABS; i++) {
        press((Input){.dir = {1, 0}});
        press((Input){0});
        CHECK_MSG(p.screen == PAGES[i] && p.menu.tab == (i + 1) % BOOK_TABS + 1 && p.menu.at == 0, "page %d", i);
        CHECK(strlen(p.menu.note) <= MENU_WIDTH && strstr(p.menu.foot, "B:close"));
    }
    press((Input){.dir = {-1, 0}});
    press((Input){0});
    CHECK(p.screen == SCREEN_HELP);
    press((Input){.dir = {1, 1}});                  // a stick held down, but not straight
    press((Input){0});
    CHECK(p.screen == SCREEN_HELP && p.menu.at == 1);
    press((Input){.b = true});
    CHECK(p.screen == SCREEN_MAP);
}

// The tree goes back to where it was opened from.
static void the_tree_goes_back_to_the_book(void)
{
    meadow();
    press((Input){.l = true});
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_RESEARCH);
    press((Input){.b = true});
    CHECK(p.screen == SCREEN_GAME);
    press((Input){.b = true});
    CHECK(p.screen == SCREEN_MAP);
}

static void the_menu_turns_it_off(void)
{
    meadow();
    press((Input){.l = true});
    int row = 0;
    while (row < p.menu.count - 1 && p.menu.lines[row].value != GAME_NEXT) row++;
    CHECK(strstr(p.menu.lines[row].text, "by itself") && p.menu.count <= MENU_ROWS);
    p.menu.at = row;
    press((Input){.a = true});
    CHECK(g.players[0].by_hand == 1 && p.screen == SCREEN_GAME && strstr(p.menu.lines[row].text, "press R"));
    press((Input){.a = true});
    CHECK(g.players[0].by_hand == 0);
    press((Input){.dir = {0, 1}});
    CHECK(p.menu.lines[p.menu.at].value == GAME_WORK && strstr(p.menu.lines[p.menu.at].text, "Shown"));
    press((Input){.a = true});
    CHECK(g.players[0].hide_work == 1 && strstr(p.menu.lines[p.menu.at].text, "Hidden"));
}

int main(void)
{
    RUN(the_menu_is_a_book); RUN(the_tree_goes_back_to_the_book);
    RUN(the_next_unit_comes_by_itself); RUN(orders_bring_the_next_unit_too); RUN(picking_yourself_comes_first); RUN(a_new_turn_starts_with_someone); RUN(a_busy_city_does_not_ask); RUN(cities_come_before_units); RUN(the_menu_turns_it_off);
    RUN(r_visits_everyone); RUN(r_visits_idle_cities_too); RUN(start_ends_early); RUN(capitals_are_told); RUN(rivals_are_described); RUN(disbanding_a_boat_mentions_who_is_aboard); RUN(walking_onto_a_boat_boards_it); RUN(pushing_at_the_shore_lands_them); RUN(passengers_can_be_picked_from_the_menu); RUN(hold_lasts_and_wait_does_not); RUN(only_r_moves_on);
    RUN(a_seized_unit_is_let_go); RUN(refusing_peace_lasts_a_while); RUN(disbanding_asks_first);
    RUN(shots_and_meetings_are_told); RUN(the_defeated_still_see_the_ending); RUN(small_cities_cannot_pick_settlers);
    RUN(asks_before_attacking); RUN(start_does_nothing_in_a_menu); RUN(city_screen_sets_and_buys);
    RUN(warns_of_the_exhibition_once); RUN(peace_offers_wait_for_an_answer); RUN(long_walks_carry_on); RUN(mashing_is_safe);
    RUN(news_comes_two_lines_at_a_time); RUN(starts_ready_to_go); RUN(selected_settler_moves_with_the_cursor); RUN(blocked_settler_keeps_the_cursor);
    RUN(b_lets_go_and_a_picks_up); RUN(a_founds_a_city); RUN(too_close_says_so); RUN(r_goes_to_the_next_settler);
    RUN(r_with_nobody_waiting_does_nothing); RUN(start_ends_the_turn_once); RUN(boxed_in_says_so); RUN(too_few_moves_says_so); RUN(no_affordable_step_means_end_turn);
    return FINISH();
}
