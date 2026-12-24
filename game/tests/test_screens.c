// The title, saves, and moving pictures.
#include "check.h"

#include <string.h>
#include "../src/rules/game.h"
#include "../src/view/motion.h"
#include "../src/view/save_format.h"
#include "../src/view/title.h"

static Game g;
static Motion m;

static void saves_are_checked(void)
{
    static Game copy;
    game_setup(&g, 5, 4, 1);
    for (int i = 0; i < 20; i++) game_end_turn(&g);
    SaveHeader h = save_header(&g);
    memcpy(&copy, &g, SAVE_BYTES);
    CHECK(save_matches(&h, &copy));
    copy.players[1].gold ^= 1;
    CHECK(!save_matches(&h, &copy));
    copy.players[1].gold ^= 1;
    h.version++;
    CHECK(!save_matches(&h, &copy));
    memset(&h, 0, sizeof h);
    CHECK(!save_matches(&h, &copy));
}

// A loaded game must go on exactly as the original would have.
static void a_saved_game_goes_on_the_same(void)
{
    static Game copy;
    game_setup(&g, 9, 4, 1);
    for (int i = 0; i < 60; i++) game_end_turn(&g);
    memset(&copy, 0, sizeof copy);
    memcpy(&copy, &g, SAVE_BYTES);
    for (int i = 0; i < 20; i++) { game_end_turn(&g); game_end_turn(&copy); }
    CHECK(memcmp(&g, &copy, SAVE_BYTES) == 0);
}

static void units_slide_and_jumps_snap(void)
{
    memset(&g, 0, sizeof g);
    g.unit_count = 1;
    g.units[0] = (Unit){{10, 10}, 2, true};
    motion_reset(&m, &g);
    g.units[0].at.x = 11;
    motion_update(&m, &g, 0.05f);
    CHECK(m.x[0] > 10 && m.x[0] < 11 && motion_busy(&m, &g, (Camera){10, 10}) && !motion_busy(&m, &g, (Camera){40, 10}));
    for (int i = 0; i < 10; i++) motion_update(&m, &g, 0.05f);
    CHECK(m.x[0] == 11 && !motion_busy(&m, &g, (Camera){10, 10}));
    g.units[0].at.x = 30;
    motion_update(&m, &g, 0.01f);
    CHECK(m.x[0] == 30);
}

static void only_visible_fights_show(void)
{
    memset(&g, 0, sizeof g);
    motion_reset(&m, &g);
    g.events[g.event_count++] = (Event){.kind = EVENT_FIGHT, .at = {5, 5}};
    motion_update(&m, &g, 0.01f);
    CHECK(!motion_busy(&m, &g, (Camera){5, 5}));
    g.tiles[5][6].visible = 1;
    g.events[g.event_count++] = (Event){.kind = EVENT_FIGHT, .at = {6, 5}};
    motion_update(&m, &g, 0.01f);
    CHECK(motion_busy(&m, &g, (Camera){5, 5}));
    motion_update(&m, &g, 1);
    CHECK(!motion_busy(&m, &g, (Camera){5, 5}));
}

static const SlotInfo NONE[SLOTS];
static const SlotInfo TWO[SLOTS] = {{.used = 1, .turn = 7}, {0}, {.used = 1, .turn = 117, .world = WORLD_ISLANDS, .difficulty = 2, .rivals = 3}};
static const SlotInfo FULL[SLOTS] = {{.used = 1, .turn = 7}, {.used = 1, .turn = 200, .ended = 1}, {.used = 1, .turn = 117}};
static Title t;

static int row_with(const char *text)
{
    for (int i = 0; i < t.menu.count; i++) if (strstr(t.menu.lines[i].text, text)) return i;
    return -1;
}

static TitleChoice press(const char *text, Input in)
{
    CHECK_MSG(row_with(text) >= 0, "no line says %s", text);
    t.menu.at = row_with(text);
    return title_update(&t, in, 1234, 0.02f);
}

static void title_sets_up_a_game(void)
{
    title_start(&t, NONE, -1, 7);
    CHECK(title_update(&t, (Input){.start = true}, 0, 0.1f) == TITLE_NEW && t.slot == 0 && t.map == 7 && t.rivals == 3);
    CHECK(press("Rivals", (Input){.a = true}) == TITLE_WAITING && t.rivals == 0);
    press("Map", (Input){.a = true});
    CHECK(t.map == 1235);
}

static void title_lists_the_saved_games(void)
{
    title_start(&t, TWO, 2, 7);
    CHECK(row_with("1: Turn 7, one land, Gentle") == 0 && row_with("3: Turn 117, islands, Hard") == 1 && row_with("2:") < 0);
    CHECK(title_update(&t, (Input){.a = true}, 0, 0.1f) == TITLE_CONTINUE && t.slot == 2);      // starts on the newest
    title_start(&t, TWO, 2, 7);
    CHECK(press("1:", (Input){.start = true}) == TITLE_CONTINUE && t.slot == 0);
    title_start(&t, FULL, 0, 7);
    CHECK(row_with("2: Turn 200, one land, ended") == 1);
    for (int i = 0; i < t.menu.count; i++) CHECK(strlen(t.menu.lines[i].text) <= TITLE_WIDTH);
}

static void a_new_game_takes_an_empty_slot(void)
{
    title_start(&t, TWO, 2, 7);
    CHECK(press("New game", (Input){.a = true}) == TITLE_NEW && t.slot == 1);
}

// Before there was room for 480 units, there was room for 160, counted in a byte.
static void older_saves_still_open(void)
{
    static Game old;
    game_setup(&old, 9, 4, 1);
    for (int i = 0; i < 20; i++) game_end_turn(&old);
    static Game g;
    g = old;
    int units = old.unit_count;
    CHECK(units > 8);
    g.unit_count = 0;                                       // as version 2 left it
    g.world = units;
    memset(&g.units[OLD_MAX_UNITS], 0x5A, (MAX_UNITS - OLD_MAX_UNITS) * sizeof(Unit));      // never written
    SaveHeader h = {SAVE_MAGIC, 2, OLD_SAVE_BYTES, save_sum(&g, OLD_SAVE_BYTES)};
    CHECK(save_open(&h, &g));
    CHECK(g.unit_count == units && !memcmp(g.units, old.units, sizeof g.units) && g.turn == old.turn);
    g.cities[0].population++;
    CHECK(!save_open(&h, &g));                              // damaged
    SaveHeader now = save_header(&old);
    CHECK(save_open(&now, &old) && old.unit_count == units && old.world == WORLD_LAND);
}

static void a_saved_game_is_not_replaced_by_accident(void)
{
    title_start(&t, FULL, 1, 7);
    CHECK(press("New game", (Input){.start = true}) == TITLE_WAITING);
    CHECK(row_with("Keep") == 0 && t.menu.at == 0 && row_with("New game") < 0);
    for (int i = 0; i < t.menu.count; i++) CHECK(strlen(t.menu.lines[i].text) <= TITLE_WIDTH);
    CHECK(title_update(&t, (Input){.start = true}, 0, 0.1f) == TITLE_WAITING);
    CHECK(title_update(&t, (Input){.a = true}, 0, 0.1f) == TITLE_WAITING && row_with("New game") >= 0 && t.menu.at == 1);
    press("New game", (Input){.a = true});
    CHECK(title_update(&t, (Input){.b = true}, 0, 0.1f) == TITLE_WAITING && row_with("New game") >= 0);
    press("New game", (Input){.a = true});
    CHECK(press("Replace 3: Turn 117", (Input){.a = true}) == TITLE_NEW && t.slot == 2);
}

static void the_world_can_be_islands(void)
{
    title_start(&t, NONE, -1, 7);
    CHECK(t.world == WORLD_LAND);
    press("World", (Input){.a = true});
    CHECK(t.world == WORLD_ISLANDS && row_with("Islands") >= 0);
}

int main(void)
{
    RUN(the_world_can_be_islands);
    RUN(older_saves_still_open); RUN(a_saved_game_is_not_replaced_by_accident);
    RUN(saves_are_checked); RUN(a_saved_game_goes_on_the_same); RUN(units_slide_and_jumps_snap);
    RUN(only_visible_fights_show); RUN(title_sets_up_a_game);
    RUN(title_lists_the_saved_games); RUN(a_new_game_takes_an_empty_slot);
    return FINISH();
}
