#include <string.h>
#include "../src/rules/game.h"
#include "../src/rules/city.h"
#include "../src/rules/map.h"
#include "../src/rules/players.h"
#include "../src/rules/rules.h"
#include "../src/rules/ties.h"
#include "../src/rules/units.h"
#include "../src/view/names.h"
#include "../src/view/city_card.h"
#include "../src/view/player.h"
#include "../src/view/unit_card.h"
#include "../src/view/settings.h"
#include "../src/view/world_map.h"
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

static void walk(int x, int y) { press((Input){.dir = {x, y}}); press((Input){.a = true}); }      // points, then goes
static bool cursor_at(int x, int y) { return p.focus.cursor.x == x && p.focus.cursor.y == y; }
static bool hint_has(const char *text) { return strstr(player_hint(&p, &g), text) != NULL; }

static void wait_a_moment(void) { for (int i = 0; i < 60; i++) player_update(&p, &g, (Input){0}, 1 / 60.0f); }
static void hold_stick(Point dir, int frames) { for (int i = 0; i < frames; i++) player_update(&p, &g, (Input){.dir = dir}, 1 / 60.0f); }

static void starts_ready_to_go(void)
{
    meadow();
    CHECK(p.selected == 0 && cursor_at(20, 20) && hint_has("A:orders") && hint_has("found city"));
}

// The stick only points. A goes there, and the direction stays for the next step.
static void a_step_is_pointed_at_first(void)
{
    meadow();
    press((Input){.dir = {1, 1}});
    Aim aim = player_aim(&p, &g);
    CHECK(g.units[0].at.x == 20 && aim.kind == AIM_GO && aim.at.x == 21 && aim.at.y == 20 && hint_has("A:move  B:cancel"));
    press((Input){.b = true});
    CHECK(player_aim(&p, &g).kind == AIM_NONE && p.selected == 0 && g.units[0].at.x == 20 && hint_has("A:orders"));
    walk(1, 1);
    CHECK(g.units[0].at.x == 21 && g.units[0].at.y == 20 && cursor_at(21, 20) && player_aim(&p, &g).kind == AIM_GO);
    press((Input){.a = true});
    CHECK(g.units[0].at.x == 22 && player_aim(&p, &g).kind == AIM_NONE);
}

// Each push adds a step, B takes the last away, and A goes as far as the moves allow.
static void several_steps_make_a_plan(void)
{
    Point way[PLAN_STEPS];
    int today;
    meadow();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = g.tiles[y][x].visible = 1;
    for (int i = 0; i < 3; i++) press((Input){.dir = {1, 1}});
    press((Input){.dir = {1, 0}});
    CHECK(player_way(&p, &g, way, &today) == 4 && today == 2 && way[2].x == 23 && way[3].x == 24 && way[3].y == 19 && g.units[0].at.x == 20);
    CHECK(player_aim(&p, &g).kind == AIM_GO && player_aim(&p, &g).at.x == 24 && hint_has("A:go  B:undo"));
    press((Input){.b = true});
    CHECK(player_way(&p, &g, way, &today) == 3 && p.selected == 0);
    press((Input){.dir = {-1, -1}});                        // back the way it came
    CHECK(player_way(&p, &g, way, &today) == 2);
    press((Input){.dir = {-1, -1}});
    press((Input){.dir = {-1, -1}});                        // and the first step too, which leaves none
    CHECK(player_way(&p, &g, way, &today) == 0 && p.selected == 0);
    for (int i = 0; i < 3; i++) press((Input){.dir = {1, 1}});
    press((Input){.a = true});
    CHECK(g.units[0].at.x == 22 && !g.units[0].moves);
    // The rest waits for the next turn, for settlers too.
    units_refresh(&g);
    p.selected = -1;
    player_news(&p, &g);
    wait_a_moment();
    CHECK(p.selected == 0 && player_way(&p, &g, way, &today) == 1 && way[0].x == 23);
    press((Input){.a = true});
    CHECK(g.units[0].at.x == 23);
}

static void a_rolling_thumb_makes_one_step(void)
{
    Point way[PLAN_STEPS];
    int today;
    meadow();
    hold_stick((Point){1, 0}, 60);
    hold_stick((Point){1, 1}, 20);
    press((Input){0});
    CHECK(player_way(&p, &g, way, &today) == 1 && way[0].x == 21 && way[0].y == 20);
}

static void a_full_plan_takes_no_more(void)
{
    Point way[PLAN_STEPS];
    int today;
    meadow();
    for (int i = 0; i < PLAN_STEPS + 3; i++) press((Input){.dir = {1, 1}});
    CHECK(player_way(&p, &g, way, &today) == PLAN_STEPS && way[PLAN_STEPS - 1].x == 20 + PLAN_STEPS);
    for (int i = 0; i < PLAN_STEPS; i++) press((Input){.b = true});
    CHECK(p.selected == 0 && player_aim(&p, &g).kind == AIM_NONE && cursor_at(20, 20));
}

static void a_direction_with_a_counts_at_once(void)
{
    meadow();
    player_update(&p, &g, (Input){.dir = {1, 1}, .a = true}, 1 / 60.0f);
    CHECK(g.units[0].at.x == 21 && p.screen == SCREEN_MAP);
}

// A thumb leaves a diagonal one direction at a time.
static void letting_go_of_a_diagonal_keeps_it(void)
{
    meadow();
    hold_stick((Point){1, 1}, 20);
    hold_stick((Point){1, 0}, 4);
    press((Input){0});
    CHECK(player_aim(&p, &g).at.x == 21 && player_aim(&p, &g).at.y == 20);
}

static void soldiers_keep_their_direction(void)
{
    meadow();
    g.units[0].type = U_WARRIOR;
    g.units[0].moves = 1;
    walk(1, 1);
    CHECK(g.units[0].at.x == 21 && !g.units[0].moves);
    units_refresh(&g);
    p.selected = -1;
    player_news(&p, &g);
    wait_a_moment();
    CHECK(p.selected == 0 && player_aim(&p, &g).kind == AIM_GO && player_aim(&p, &g).at.x == 22);
    g.tiles[20][22].terrain = T_OCEAN;                      // but not into the sea
    player_news(&p, &g);
    CHECK(p.selected == 0 && player_aim(&p, &g).kind == AIM_NONE);
}

static void a_closed_border_says_so(void)
{
    meadow();
    g.player_count = 2;
    g.city_count = 1;
    g.cities[0] = (City){.owner = 1, .center = {40, 20}};
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 1, g.tiles[y][x].city = x > 20 ? 0 : NO_CITY;
    for (g.seed = 1; ties_welcome(&g, 1, 0); g.seed++) {}
    tech_learn(&g, 1, BORDER_TECH);
    press((Input){.dir = {1, 1}});
    CHECK_MSG(player_aim(&p, &g).kind == AIM_BORDER && hint_has("Closed:"), "%d %s", player_aim(&p, &g).kind, player_hint(&p, &g));
    press((Input){.a = true});
    CHECK(g.units[0].at.x == 20);
}

static void blocked_settler_keeps_the_cursor(void)
{
    meadow();
    g.tiles[20][21].terrain = T_OCEAN;
    press((Input){.dir = {1, 1}});
    CHECK(player_aim(&p, &g).kind == AIM_NO && hint_has("can't go there"));
    press((Input){.a = true});
    CHECK(g.units[0].at.x == 20 && cursor_at(20, 20) && p.screen == SCREEN_MAP);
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
    CHECK(p.selected == 1 && cursor_at(30, 20) && !player_asks(&p));
}

// R asks first, and ends the turn when pressed again.
static void r_asks_to_end_the_turn(void)
{
    char info[60];
    meadow();
    g.units[0].active = g.units[1].active = false;
    p.selected = -1;
    CHECK(hint_has("R:next turn"));
    CHECK(!press((Input){.r = true}) && player_asks(&p) && hint_has("R:end the turn"));
    player_info(&p, &g, info, sizeof info);
    CHECK(!strncmp(info, "Next turn?", 10));
    CHECK(!press((Input){.b = true}) && !player_asks(&p));
    press((Input){.r = true});
    press((Input){.dir = {1, 1}});                          // looking around puts it away
    CHECK(!player_asks(&p));
    press((Input){.r = true});
    wait_a_moment();
    CHECK(press((Input){.r = true}) && !player_asks(&p));
}

// Too quick to have read it.
static void the_question_must_be_seen(void)
{
    meadow();
    g.units[0].active = g.units[1].active = false;
    p.selected = -1;
    player_update(&p, &g, (Input){.r = true}, 1 / 60.0f);
    CHECK(!player_update(&p, &g, (Input){.r = true}, 1 / 60.0f) && player_asks(&p));
}

static void the_question_says_who_is_left(void)
{
    char info[60];
    meadow();
    press((Input){.r = true});
    press((Input){.r = true});                              // both were passed over
    player_info(&p, &g, info, sizeof info);
    CHECK(player_asks(&p) && strstr(info, "2 units"));
    press((Input){.b = true});
    CHECK(hint_has("R:next unit"));
    press((Input){.r = true});
    CHECK(p.selected == 0);
}

static void start_ends_the_turn_once(void)
{
    meadow();
    int ends = 0;
    ends += player_update(&p, &g, (Input){.start = true}, 1 / 60.0f);
    for (int i = 0; i < 30; i++) ends += player_update(&p, &g, (Input){0}, 1 / 60.0f);
    CHECK(ends == 1);
}

static void standoff(void);

// Pushing away from an enemy takes the attack back.
static void backing_off_is_not_a_step(void)
{
    standoff();
    p.selected = 0;
    press((Input){.dir = {1, 1}});
    CHECK(player_aim(&p, &g).kind == AIM_ATTACK);
    press((Input){.dir = {-1, -1}});
    CHECK(player_aim(&p, &g).kind == AIM_NONE && p.selected == 0);
}

static void too_few_moves_says_so(void)
{
    meadow();
    g.tiles[20][21].terrain = T_FOREST;
    g.units[0].moves = 1;
    walk(1, 1);
    CHECK(g.units[0].at.x == 20 && hint_has("Too few moves"));
    walk(-1, -1);
    CHECK(g.units[0].at.x == 19 && !hint_has("Too few moves"));
}

static void no_affordable_step_means_end_turn(void)
{
    meadow();
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) if (u || v) g.tiles[20 + v][20 + u].terrain = T_FOREST;
    g.units[0].moves = 1;
    g.units[1].moves = 0;
    CHECK(hint_has("R:next turn"));
}

static void boxed_in_says_so(void)
{
    meadow();
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) if (u || v) g.tiles[20 + v][20 + u].terrain = T_OCEAN;
    g.units[1].moves = 0;
    CHECK(hint_has("No way out"));
    CHECK(press((Input){.start = true}));
}

static void r_visits_everyone(void)
{
    meadow();
    CHECK(hint_has("R:next unit"));
    press((Input){.r = true});
    CHECK(p.selected == 1 && g.units[0].moves && hint_has("R:next turn"));          // everyone has had a turn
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
    CHECK(hint_has("R:next city"));
    press((Input){.r = true});
    CHECK(p.screen == SCREEN_CITY && p.city == city);
    press((Input){.b = true});                                                      // left idle on purpose
    CHECK((hint_has("R:next turn") || player_asks(&p)) && press((Input){.start = true}));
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
    walk(1, 1);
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
    walk(-1, -1);
    wait_a_moment();
    CHECK(!g.units[0].moves && !player_asks(&p) && p.selected == 0 && hint_has("R:next unit"));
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
    char info[60];
    standoff();
    press((Input){.dir = {1, 1}});
    player_info(&p, &g, info, sizeof info);
    CHECK(player_aim(&p, &g).kind == AIM_ATTACK && strstr(info, "Swordsmen against Warriors") && strstr(info, "% to win") && hint_has("A:attack"));
    press((Input){.b = true});
    CHECK(player_aim(&p, &g).kind == AIM_NONE && g.units[1].active && g.units[0].at.x == 20);
    walk(1, 1);
    CHECK(p.screen == SCREEN_MAP && g.event_count >= 1 && g.events[0].kind == EVENT_FIGHT);
}

// First the soldier at the center, then the townsfolk, and the screen says so.
static void a_siege_is_explained(void)
{
    char info[60];
    bool told = false;
    standoff();
    int city = unit_found(&g, unit_add(&g, U_SETTLER, 1, (Point){21, 20}));
    CHECK(city >= 0);
    g.units[0].type = U_TANK;
    units_see(&g);
    walk(1, 1);
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "Now beat the townsfolk") && strstr(p.news[i], city_name(&g, city));
    CHECK(told && g.cities[city].owner == 1 && !g.units[1].active);
    g.units[0].moves = 2;
    player_start(&p, &g);
    press((Input){.dir = {1, 1}});
    player_info(&p, &g, info, sizeof info);
    CHECK_MSG(strstr(info, "% to take ") && strstr(info, city_name(&g, city)), "%s", info);
    press((Input){.a = true});
    CHECK(g.cities[city].owner == 0);
}

// Pressing A again and again walks up to an enemy, and no further.
static void a_walk_never_ends_in_a_fight(void)
{
    standoff();
    g.units[0].at.x = 18;
    g.units[0].moves = 6;
    units_see(&g);
    walk(1, 1);
    press((Input){.a = true});
    CHECK(g.units[0].at.x == 20 && player_aim(&p, &g).kind == AIM_NONE);
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_ORDERS && !g.event_count);
}

// A plan may lead to an enemy, but the fight takes another press of A.
static void a_plan_stops_beside_an_enemy(void)
{
    standoff();
    g.units[0].at.x = 18;
    g.units[0].moves = 6;
    units_see(&g);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen |= 1, g.tiles[y][x].visible |= 1;
    for (int i = 0; i < 3; i++) press((Input){.dir = {1, 1}});
    CHECK(player_aim(&p, &g).kind == AIM_ATTACK && hint_has("A:walk up to them"));
    press((Input){.a = true});
    CHECK(g.units[0].at.x == 20 && !g.event_count && player_aim(&p, &g).kind == AIM_ATTACK && hint_has("A:attack"));
    press((Input){.a = true});
    CHECK(g.event_count && g.events[0].kind == EVENT_FIGHT);
}

static void a_city_says_what_it_made(void)
{
    standoff();
    g.units[1].active = false;
    g.units[0] = (Unit){{20, 20}, 2, true};
    CHECK(unit_found(&g, 0) == 0);
    g.land = MAP_SIZE * MAP_SIZE;
    CHECK(unit_found(&g, unit_add(&g, U_SETTLER, 1, (Point){40, 40})) == 1);            // or the game would be over
    g.cities[0].item = ITEM_UNIT(U_WARRIOR);
    g.cities[0].build_store = 500;
    player_start(&p, &g);
    game_end_turn(&g);
    player_news(&p, &g);
    wait_a_moment();
    CHECK_MSG(p.screen == SCREEN_CITY && player_made(&p, &g) == ITEM_UNIT(U_WARRIOR), "screen %d made %d", p.screen, player_made(&p, &g));
    press((Input){.a = true});
    CHECK(player_made(&p, &g) == ITEM_NONE && p.made[0] == ITEM_NONE);
}

// Settlers need people. Until there are enough, the city says what it waits for, once.
static void settlers_that_wait_say_so(void)
{
    standoff();
    g.units[1].active = false;
    g.units[0] = (Unit){{20, 20}, 2, true};
    unit_found(&g, 0);
    g.cities[0].item = ITEM_UNIT(U_SETTLER);
    g.cities[0].build_store = city_item_cost(&g, 0, ITEM_UNIT(U_SETTLER)) - 1;
    int told = 0;
    for (int turn = 0; turn < 2 && g.cities[0].population < SETTLER_CITY_MIN; turn++) {
        game_end_turn(&g);
        for (int i = 0; i < g.event_count; i++) told += g.events[i].kind == EVENT_FEW;
    }
    CHECK_MSG(told == 1 && g.cities[0].item == ITEM_UNIT(U_SETTLER), "told %d", told);
}

// A press of A meant for a unit does not choose for a city that has just opened.
static void a_stray_press_does_not_choose(void)
{
    standoff();
    g.units[1].active = false;
    g.units[0] = (Unit){{20, 20}, 2, true};
    unit_found(&g, 0);
    player_start(&p, &g);
    for (int i = 0; i < 60 && p.screen != SCREEN_CITY; i++) player_update(&p, &g, (Input){0}, 1 / 60.0f);
    player_update(&p, &g, (Input){.a = true}, 1 / 60.0f);
    CHECK(p.screen == SCREEN_CITY && g.cities[0].item == ITEM_NONE);
    wait_a_moment();
    press((Input){.a = true});
    CHECK(g.cities[0].item != ITEM_NONE);
    // Looking around only puts it off.
    g.cities[0].item = ITEM_NONE;
    p.screen = SCREEN_MAP;
    player_news(&p, &g);
    player_update(&p, &g, (Input){.pan = {1, 0}}, 1 / 60.0f);
    wait_a_moment();
    wait_a_moment();
    CHECK(p.screen == SCREEN_CITY);
}

// With nobody selected, Z brings the cursor to the middle of the picture.
static void z_brings_the_cursor(void)
{
    meadow();
    press((Input){.b = true});
    hold_stick((Point){0, 0}, 1);
    for (int i = 0; i < 60; i++) player_update(&p, &g, (Input){.pan = {0, 1}}, 1 / 60.0f);
    CHECK(p.selected == -1 && cursor_at(20, 20));
    int x = (int)(p.focus.cam.x + 0.5f), y = (int)(p.focus.cam.y + 0.5f);
    press((Input){.z = true});
    CHECK_MSG(cursor_at(x, y) && x > 25 && p.selected == -1, "%d,%d", p.focus.cursor.x, p.focus.cursor.y);
}

// The D-pad has its own work on the map, and moves about in lists like the stick.
static void the_pad_zooms_and_visits_cities(void)
{
    meadow();
    g.land = MAP_SIZE * MAP_SIZE;
    CHECK(!player_camera(&p).close);
    press((Input){.dir = {0, -1}, .pad = {0, -1}});
    CHECK(player_camera(&p).close && !player_aim(&p, &g).kind && p.selected == 0);          // the unit keeps waiting
    press((Input){.dir = {0, 1}, .pad = {0, 1}});
    CHECK(!player_camera(&p).close);
    press((Input){.dir = {1, 0}, .pad = {1, 0}});
    CHECK(p.selected == 0);                                                                   // there is no city yet
    unit_found(&g, 0);
    int second = 1, theirs = unit_add(&g, U_SETTLER, 1, (Point){25, 30});
    unit_found(&g, theirs);
    unit_found(&g, second);
    g.cities[0].item = g.cities[2].item = ITEM_UNIT(U_WARRIOR);
    p.selected = -1;
    p.focus.cursor = (Point){28, 20};
    press((Input){.pad = {1, 0}});
    CHECK(cursor_at(30, 20));                                                                 // the nearest
    press((Input){.pad = {1, 0}});
    CHECK(cursor_at(20, 20));                                                                 // round again, past the rival's
    press((Input){.pad = {-1, 0}});
    CHECK(cursor_at(30, 20));
    p.close = true;
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_CITY && !player_camera(&p).close);                                // to see all its land
    int row = p.menu.at;
    press((Input){.dir = {0, 1}, .pad = {0, 1}});
    CHECK(p.menu.at != row && p.close);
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
    CHECK(p.screen == SCREEN_CITY && p.menu.count == 5 && p.menu.at == 1);        // settler, worker, scout, warrior, wealth
    press((Input){.a = true});
    CHECK(g.cities[0].item == ITEM_UNIT(U_WORKER) && p.screen == SCREEN_MAP);
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_CITY);
    press((Input){.r = true});
    CHECK(g.players[0].gold < 500 && g.cities[0].build_store == city_item_cost(&g, 0, ITEM_UNIT(U_WORKER)));
    press((Input){.z = true});
    CHECK(g.cities[0].automatic);
}

static void warns_when_a_ship_is_near(void)
{
    standoff();
    g.city_count = 1;
    g.cities[0] = (City){.center = {30, 30}, .owner = 1, .population = 9};
    city_add(&g.cities[0], B_LAUNCH);
    g.players[1].flight = 1 + 8;
    player_news(&p, &g);
    CHECK(p.news_count == 0);
    g.players[1].flight = 1 + 2;
    player_news(&p, &g);
    CHECK(p.news_count == 1 && strstr(p.news[0], "2 turns left"));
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
    walk(1, 1);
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
    walk(-1, -1);
    CHECK(unit_aboard(&g, 0) && strstr(p.news[0], "next turn"));       // they boarded only now
    units_refresh(&g);
    p.news_count = 0;
    CHECK(hint_has("Point at shore"));
    walk(-1, -1);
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
    walk(-1, 0);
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
    CHECK(m.count == 1 && strstr(m.about[0], "Slow to anger") && strstr(m.about[1], "Ice Guard, Frost Keep"));
    g.players[1].wary = 1;
    menu_rivals(&m, &g);
    CHECK(m.count == 1 && strstr(m.about[1], "wary"));
    g.events[g.event_count++] = (Event){.kind = EVENT_WARY, .who = 1, .other = 0};
    player_news(&p, &g);
    bool told = false;
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "wary of your army") != NULL;
    CHECK(told);
}

static void the_next_unit_comes_by_itself(void)
{
    meadow();
    walk(1, 1);
    wait_a_moment();
    CHECK(p.selected == 0 && g.units[0].moves);                                     // it can still move
    g.units[0].moves = 1;
    hold_stick((Point){1, 1}, 10);
    player_update(&p, &g, (Input){.dir = {1, 1}, .a = true}, 1 / 60.0f);
    hold_stick((Point){1, 1}, 120);                                                 // the last step, and the stick is still held
    CHECK(p.selected == 0 && !g.units[0].moves && g.units[1].at.x == 30 && !hint_has("Too few moves"));
    press((Input){0});
    CHECK(p.selected == 0);                                                         // time to see where it went
    wait_a_moment();
    CHECK(p.selected == 1 && cursor_at(30, 20) && g.units[1].at.x == 30);
    press((Input){.z = true});
    wait_a_moment();
    CHECK(p.selected == -1 && player_asks(&p) && g.turn == 1);                      // nobody is left: next turn?
    CHECK(press((Input){.r = true}));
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
        CHECK_MSG(p.selected == -1 && !player_asks(&p), "input %d", i);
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
    CHECK(p.screen == SCREEN_MAP && p.selected == -1 && player_asks(&p));
}

static int dot_at(uint8_t dots[WORLD_MAP_H][WORLD_MAP_W / 2], int x, int y)
{
    int left, top;
    world_map_place(x, y, &left, &top);
    return dots[top][left / 2] & 15;
}

// The page shows only what was seen, and C and A go to another place from there.
static void the_world_has_a_page(void)
{
    static uint8_t dots[WORLD_MAP_H][WORLD_MAP_W / 2];
    meadow();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 0;
    world_map_paint(&g, dots);
    CHECK(dot_at(dots, 10, 10) == DOT_NONE && world_map_seen(&g) == 0);
    for (int y = 0; y < MAP_SIZE / 2; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 1;
    g.units[0].at = (Point){12, 12};
    int home = unit_found(&g, 0);
    p.selected = -1;
    world_map_paint(&g, dots);
    CHECK(home >= 0 && dot_at(dots, 12, 12) == DOT_CAPITAL && dot_at(dots, 4, 5) == DOT_LAND + g.tiles[5][4].terrain);
    CHECK(dot_at(dots, 4, 40) == DOT_NONE && world_map_seen(&g) == 50);
    CHECK(dot_at(dots, 0, 0) != DOT_NONE && dot_at(dots, MAP_SIZE - 1, 0) != DOT_NONE);
    press((Input){.l = true});
    press((Input){.dir = {1, 0}});
    press((Input){0});
    CHECK(p.screen == SCREEN_WORLD && p.menu.tab == WORLD_TAB && strstr(p.menu.note, "50%"));
    Point before = p.focus.cursor;
    for (int i = 0; i < 60; i++) press((Input){.pan = {0, 1}});
    press((Input){.b = true});
    CHECK(p.screen == SCREEN_MAP && p.focus.cursor.x == before.x && !p.focus.panned);
    p.screen = SCREEN_WORLD;
    p.focus.panned = true;
    p.focus.cam = (Camera){20.2f, 7.9f};
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_MAP && p.focus.cursor.x == 20 && p.focus.cursor.y == 8);
}

// L opens a book. Sideways turns its pages, round and round, and B or L closes it from any of them.
static void the_menu_is_a_book(void)
{
    static const int PAGES[] = {SCREEN_WORLD, SCREEN_CITIES, SCREEN_RIVALS, SCREEN_WONDERS, SCREEN_GOVERNMENT, SCREEN_HELP, SCREEN_GAME};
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
    press((Input){.dir = {0, 1}});
    press((Input){.a = true});
    CHECK(settings.no_music == 1 && !settings.no_sounds && strstr(p.menu.lines[p.menu.at].text, "Off") && p.screen == SCREEN_GAME);
    press((Input){.dir = {0, 1}});
    press((Input){.a = true});
    CHECK(settings.no_sounds == 1);
    settings = (Settings){0};
}

// The panel is narrow, and the bar below has one line for the chosen order.
static void orders_fit_their_panel(void)
{
    static const uint8_t NEAR[] = {U_WARRIOR, U_MUSKETEER, U_WORKER};
    for (int type = 0; type < UNIT_TYPES; type++)
        for (int known = 0; known < 2; known++)
            for (int near = 0; near < 3; near++) {
                standoff();
                g.players[0].techs = known ? ~0u : 0;
                g.players[0].gold = known * 5000;
                g.units[0].type = type;
                g.units[0].damage = 4;
                g.units[0].moves = UNITS[type].moves;
                g.units[1].type = NEAR[near];
                Menu m = {0};
                menu_orders(&m, &g, 0);
                CHECK(m.count >= 3 && !strcmp(m.title, UNITS[type].name));
                for (m.at = 0; m.at < m.count; m.at++) {
                    menu_orders(&m, &g, 0);
                    CHECK_MSG(strlen(m.lines[m.at].text) <= ORDER_WIDTH, "%s", m.lines[m.at].text);
                    CHECK_MSG(m.note[0] && strlen(m.note) <= MENU_WIDTH, "%s: %s", m.lines[m.at].text, m.note);
                }
            }
}

static int order_line(int value)
{
    for (int i = 0; i < p.menu.count; i++) if (p.menu.lines[i].value == value) return i;
    return -1;
}

// Upgrades are always listed, with what is still missing.
static void upgrades_say_what_they_need(void)
{
    standoff();
    g.units[1].active = false;
    g.units[0].type = U_WARRIOR;
    g.units[0].moves = UNITS[U_WARRIOR].moves;
    g.players[0].gold = 0;
    press((Input){.a = true});
    int spears = order_line(DO_UPGRADE), swords = order_line(DO_UPGRADE_ALSO);
    CHECK(spears >= 0 && swords >= 0 && !p.menu.lines[swords].on && strstr(p.menu.lines[swords].text, "Swordsmen"));
    p.menu.at = swords;
    press((Input){.a = true});
    CHECK(g.units[0].type == U_WARRIOR && p.screen == SCREEN_ORDERS && strstr(p.menu.note, TECHNOLOGIES[UNITS[U_SWORDSMAN].tech].name));
    g.players[0].techs |= 1u << UNITS[U_SWORDSMAN].tech;
    press((Input){0});
    CHECK_MSG(strstr(p.menu.note, "in one of your cities"), "%s", p.menu.note);
}

static void ranks_are_told(void)
{
    standoff();
    g.units[0].type = U_KNIGHT;
    g.units[0].wins = VETERAN_WINS - 1;
    g.units[1].damage = 9;
    walk(1, 1);
    bool told = false;
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "Veteran") != NULL;
    UnitCard card;
    unit_card(&g, 0, &card);
    CHECK(told && strstr(card.rank, "Veteran") && card.fights && card.learned == 0);
}

static void a_plan_leads_past_our_own(void)
{
    Point way[PLAN_STEPS];
    int today;
    meadow();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = g.tiles[y][x].visible = 1;
    unit_place(&g, 1, (Point){21, 19});              // to the right on the screen
    press((Input){.dir = {1, 0}});
    CHECK(player_aim(&p, &g).kind == AIM_PASS && hint_has("Go on past them") && player_way(&p, &g, way, &today) == 1 && !today);
    press((Input){.a = true});
    CHECK(g.units[0].at.x == 20);                           // no place to stop
    press((Input){.dir = {1, 0}});
    CHECK(player_aim(&p, &g).kind == AIM_GO && player_way(&p, &g, way, &today) == 2 && today == 2 && hint_has("A:go"));
    press((Input){.dir = {-1, 0}});
    CHECK(player_aim(&p, &g).kind == AIM_PASS);
    press((Input){.dir = {1, 0}});
    g.units[0].moves = 1;
    CHECK(player_aim(&p, &g).kind == AIM_FAR && hint_has("Too few moves"));
    g.units[0].moves = 2;
    press((Input){.a = true});
    CHECK(g.units[0].at.x == 22 && g.units[1].at.x == 21);
}

// A city of theirs at (20, 20) with a bomber, and warriors of the enemy at (26, 20).
static int airfield(void)
{
    meadow();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = g.tiles[y][x].visible = 1;
    g.player_count = 2;
    g.players[0].alive = g.players[1].alive = g.players[0].human = true;
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    g.units[1].active = false;
    int city = unit_found(&g, 0);
    g.cities[city].item = ITEM_WEALTH;
    int bomber = unit_add(&g, U_BOMBER, 0, (Point){20, 20});
    unit_add(&g, U_WARRIOR, 1, (Point){26, 20});
    g.units[bomber].moves = 1;
    player_start(&p, &g);
    return bomber;
}

static void a_plane_points_anywhere_near(void)
{
    int bomber = airfield();
    CHECK(p.selected == bomber && hint_has("Point where to fly"));
    press((Input){.dir = {1, 1}});
    press((Input){.dir = {1, 1}});
    CHECK(player_aim(&p, &g).kind == AIM_LOOK && player_aim(&p, &g).at.x == 22 && hint_has("fly there and look"));
    press((Input){.dir = {-1, -1}});
    CHECK(player_aim(&p, &g).at.x == 21);
    press((Input){.b = true});
    CHECK(player_aim(&p, &g).kind == AIM_NONE && p.selected == bomber && cursor_at(20, 20));
    for (int i = 0; i < 20; i++) press((Input){.dir = {1, 1}});
    CHECK(player_aim(&p, &g).at.x == 20 + AIR_REACH);          // as far as it goes
    press((Input){.dir = {-1, -1}});
    press((Input){.dir = {-1, -1}});
    char info[64];
    player_info(&p, &g, info, sizeof info);
    CHECK_MSG(player_aim(&p, &g).kind == AIM_ATTACK && hint_has("A:strike") && strstr(info, "of 10 damage"), "%s", info);
    press((Input){.a = true});
    CHECK(g.units[2].damage || !g.units[2].active);
    CHECK(g.units[bomber].at.x == 20 && !g.units[bomber].moves && p.selected < 0 && cursor_at(26, 20));
}

static void held_units_can_be_called(void)
{
    int bomber = airfield();
    press((Input){.z = true});
    CHECK(g.units[bomber].order == ORDER_FORTIFY && p.selected < 0);
    g.units[bomber].moves = 1;
    focus_set(&p.focus, (Point){20, 20});
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_CITY);
    CityCard card;
    city_card(&g, 0, &card);
    CHECK_MSG(strstr(card.buttons, "L:wake"), "%s", card.buttons);
    press((Input){.l = true});
    CHECK(p.screen == SCREEN_MAP && p.selected == bomber && g.units[bomber].order == ORDER_NONE);
}

static void shot_down_planes_are_told(void)
{
    int bomber = airfield();
    g.cities[0].owner = 0;
    g.event_count = 0;
    event_add(&g, (Event){.kind = EVENT_SHOT_DOWN, .who = 1, .other = 0, .what = U_BOMBER, .foe = NOBODY, .at = {26, 20}});
    event_add(&g, (Event){.kind = EVENT_SHOT_DOWN, .who = 0, .other = 1, .what = U_FIGHTER, .foe = NOBODY, .at = {20, 20}});
    player_news(&p, &g);
    CHECK_MSG(p.news_count >= 2 && strstr(p.news[0], "shoot down your Bomber") && strstr(p.news[1], "You shoot down a Fighter"), "%s|%s", p.news[0], p.news[1]);
    (void)bomber;
}

// Someone on the way answers on houses as on open land, or a city under siege keeps its own soldiers from the player.
static void those_on_the_way_answer_in_town(void)
{
    airfield();
    int soldier = unit_add(&g, U_WARRIOR, 0, (Point){20, 20});
    g.units[soldier].moves = 1;
    g.units[soldier].order = ORDER_GOTO;
    g.units[soldier].goal = (Point){10, 20};
    press((Input){.b = true});
    for (int i = 0; i < g.unit_count; i++) if (i != soldier && g.units[i].owner == 0) g.units[i].moves = 0;
    focus_set(&p.focus, (Point){20, 20});
    CHECK_MSG(hint_has("A:select"), "%s", player_hint(&p, &g));
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_MAP && p.selected == soldier && g.units[soldier].order == ORDER_GOTO);
}

static void go_to(int x, int y)
{
    press((Input){.a = true});
    for (int i = 0; i < p.menu.count && strcmp(p.menu.lines[p.menu.at].text, "Go to..."); i++) press((Input){.dir = {0, 1}});
    press((Input){.a = true});
    focus_set(&p.focus, (Point){x, y});
    press((Input){.a = true});
}

static bool told(const char *text) { return p.news_count && strstr(p.news[p.news_count - 1], text); }

static void a_blocked_way_says_why(void)
{
    // The next tile is taken, then the mountains go all the way.
    meadow();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = g.tiles[y][x].visible = 1;
    for (int y = 0; y < MAP_SIZE; y++) if (y != 20) g.tiles[y][21].terrain = T_MOUNTAIN;
    for (int y = 0; y < MAP_SIZE; y++) g.tiles[y][28].terrain = T_MOUNTAIN;
    g.units[1].at = (Point){21, 20};
    go_to(21, 20);
    CHECK_MSG(g.units[0].at.x == 20 && told("Someone stands in the way"), "%s", p.news[0]);
    go_to(35, 20);
    CHECK_MSG(told("There is no way there"), "%s", p.news[0]);
}

static void a_long_way_through_closed_land_says_so(void)
{
    a_closed_border_says_so();
    g.players[0].alive = g.players[0].human = true;
    press((Input){.b = true});
    if (p.selected != 0) press((Input){.a = true});
    go_to(25, 20);
    CHECK_MSG(told("Closed borders are in the way"), "%s", p.news[p.news_count - 1]);
}

static void a_letter_does_not_answer_for_the_scholars(void)
{
    standoff();
    strcpy(p.learned, "Learned: Bronze");
    g.players[1].offers |= 1;
    press((Input){0});
    CHECK(p.screen == SCREEN_LETTER);
    press((Input){.b = true});
    CHECK_MSG(p.screen == SCREEN_RESEARCH, "screen %d", p.screen);
    press((Input){.b = true});
    CHECK(p.screen == SCREEN_MAP);
}

int main(void)
{
    RUN(those_on_the_way_answer_in_town); RUN(a_blocked_way_says_why); RUN(a_long_way_through_closed_land_says_so); RUN(a_letter_does_not_answer_for_the_scholars);
    RUN(a_plane_points_anywhere_near); RUN(held_units_can_be_called); RUN(shot_down_planes_are_told);
    RUN(orders_fit_their_panel); RUN(upgrades_say_what_they_need); RUN(ranks_are_told);
    RUN(the_menu_is_a_book); RUN(the_world_has_a_page); RUN(the_tree_goes_back_to_the_book);
    RUN(the_next_unit_comes_by_itself); RUN(orders_bring_the_next_unit_too); RUN(picking_yourself_comes_first); RUN(a_new_turn_starts_with_someone); RUN(a_busy_city_does_not_ask); RUN(cities_come_before_units); RUN(the_menu_turns_it_off);
    RUN(r_visits_everyone); RUN(r_visits_idle_cities_too); RUN(start_ends_early); RUN(capitals_are_told); RUN(rivals_are_described); RUN(disbanding_a_boat_mentions_who_is_aboard); RUN(walking_onto_a_boat_boards_it); RUN(pushing_at_the_shore_lands_them); RUN(passengers_can_be_picked_from_the_menu); RUN(hold_lasts_and_wait_does_not); RUN(only_r_moves_on);
    RUN(a_seized_unit_is_let_go); RUN(refusing_peace_lasts_a_while); RUN(disbanding_asks_first);
    RUN(shots_and_meetings_are_told); RUN(the_defeated_still_see_the_ending); RUN(small_cities_cannot_pick_settlers);
    RUN(asks_before_attacking); RUN(start_does_nothing_in_a_menu); RUN(city_screen_sets_and_buys);
    RUN(warns_when_a_ship_is_near); RUN(peace_offers_wait_for_an_answer); RUN(long_walks_carry_on); RUN(several_steps_make_a_plan); RUN(a_rolling_thumb_makes_one_step); RUN(a_full_plan_takes_no_more); RUN(a_plan_stops_beside_an_enemy); RUN(a_city_says_what_it_made); RUN(settlers_that_wait_say_so); RUN(a_stray_press_does_not_choose); RUN(z_brings_the_cursor); RUN(the_pad_zooms_and_visits_cities); RUN(mashing_is_safe);
    RUN(news_comes_two_lines_at_a_time); RUN(starts_ready_to_go); RUN(a_step_is_pointed_at_first); RUN(a_direction_with_a_counts_at_once); RUN(letting_go_of_a_diagonal_keeps_it); RUN(soldiers_keep_their_direction); RUN(a_walk_never_ends_in_a_fight); RUN(blocked_settler_keeps_the_cursor); RUN(a_closed_border_says_so);
    RUN(a_siege_is_explained); RUN(b_lets_go_and_a_picks_up); RUN(a_founds_a_city); RUN(too_close_says_so); RUN(r_goes_to_the_next_settler);
    RUN(r_asks_to_end_the_turn); RUN(the_question_must_be_seen); RUN(the_question_says_who_is_left); RUN(start_ends_the_turn_once); RUN(boxed_in_says_so); RUN(too_few_moves_says_so); RUN(backing_off_is_not_a_step); RUN(no_affordable_step_means_end_turn);
    RUN(a_plan_leads_past_our_own);
    return FINISH();
}
