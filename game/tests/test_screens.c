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

static void title_sets_up_a_game(void)
{
    Title t;
    title_start(&t, true, 7);
    CHECK(title_update(&t, (Input){.a = true}, 0, 0.1f) == TITLE_CONTINUE);
    title_start(&t, false, 7);
    CHECK(title_update(&t, (Input){.start = true}, 0, 0.1f) == TITLE_NEW && t.map == 7 && t.rivals == 3);
    menu_move(&t.menu, 1);
    CHECK(title_update(&t, (Input){.a = true}, 0, 0.1f) == TITLE_WAITING && t.rivals == 0);
    menu_move(&t.menu, 2);
    title_update(&t, (Input){.a = true}, 1234, 0.1f);
    CHECK(t.map == 1235);
}

static void a_saved_game_is_not_replaced_by_accident(void)
{
    Title t;
    title_start(&t, true, 7);
    menu_move(&t.menu, 1);
    CHECK(title_update(&t, (Input){.start = true}, 0, 0.1f) == TITLE_WAITING);
    CHECK(title_update(&t, (Input){.b = true}, 0, 0.1f) == TITLE_WAITING);
    CHECK(title_update(&t, (Input){.a = true}, 0, 0.1f) == TITLE_CONTINUE);     // back at the top
    title_start(&t, true, 7);
    menu_move(&t.menu, 1);
    title_update(&t, (Input){.a = true}, 0, 0.1f);
    menu_move(&t.menu, 1);
    CHECK(title_update(&t, (Input){.a = true}, 0, 0.1f) == TITLE_NEW);
}

int main(void)
{
    RUN(a_saved_game_is_not_replaced_by_accident);
    RUN(saves_are_checked); RUN(a_saved_game_goes_on_the_same); RUN(units_slide_and_jumps_snap);
    RUN(only_visible_fights_show); RUN(title_sets_up_a_game);
    return FINISH();
}
