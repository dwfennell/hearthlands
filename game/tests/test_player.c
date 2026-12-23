#include <string.h>
#include "../src/rules/game.h"
#include "../src/rules/rules.h"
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
    g.settler_count = 2;
    g.settlers[0] = (Settler){{20, 20}, SETTLER_MOVES, true};
    g.settlers[1] = (Settler){{30, 20}, SETTLER_MOVES, true};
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
    CHECK(p.selected == 0 && cursor_at(20, 20) && hint_has("A:found city"));
}

static void selected_settler_moves_with_the_cursor(void)
{
    meadow();
    press((Input){.dir = {1, 1}});
    CHECK(g.settlers[0].at.x == 21 && g.settlers[0].at.y == 20 && cursor_at(21, 20));
}

static void blocked_settler_keeps_the_cursor(void)
{
    meadow();
    g.tiles[20][21].terrain = T_OCEAN;
    press((Input){.dir = {1, 1}});
    CHECK(g.settlers[0].at.x == 20 && cursor_at(20, 20));
}

static void b_lets_go_and_a_picks_up(void)
{
    meadow();
    press((Input){.b = true});
    CHECK(p.selected == -1 && hint_has("A:move settler"));
    press((Input){.dir = {1, 1}});
    CHECK(g.settlers[0].at.x == 20 && cursor_at(21, 20));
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
    CHECK(g.city_count == 1 && p.selected == -1 && hint_has("R:next settler"));
}

static void too_close_says_so(void)
{
    meadow();
    g.settlers[1].at = (Point){21, 20};
    press((Input){.a = true});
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
    g.settlers[0].active = g.settlers[1].active = false;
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
    g.settlers[0].moves = 1;
    press((Input){.dir = {1, 1}});
    CHECK(g.settlers[0].at.x == 20 && hint_has("Too few moves"));
    press((Input){.dir = {-1, -1}});
    CHECK(g.settlers[0].at.x == 19 && !hint_has("Too few moves"));
    g.settlers[0] = (Settler){{20, 20}, 1, true};
    press((Input){.dir = {1, 1}});
    press((Input){.start = true});
    CHECK(!hint_has("Too few moves"));
}

static void no_affordable_step_means_end_turn(void)
{
    meadow();
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) if (u || v) g.tiles[20 + v][20 + u].terrain = T_FOREST;
    g.settlers[0].moves = 1;
    CHECK(hint_has("START:end turn"));
}

static void boxed_in_says_so(void)
{
    meadow();
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) if (u || v) g.tiles[20 + v][20 + u].terrain = T_OCEAN;
    CHECK(hint_has("No way out"));
    CHECK(press((Input){.start = true}));
}

int main(void)
{
    RUN(starts_ready_to_go); RUN(selected_settler_moves_with_the_cursor); RUN(blocked_settler_keeps_the_cursor);
    RUN(b_lets_go_and_a_picks_up); RUN(a_founds_a_city); RUN(too_close_says_so); RUN(r_goes_to_the_next_settler);
    RUN(r_with_nobody_waiting_does_nothing); RUN(start_ends_the_turn_once); RUN(boxed_in_says_so); RUN(too_few_moves_says_so); RUN(no_affordable_step_means_end_turn);
    return FINISH();
}
