// The history of a game: what is kept, that it stays in the save, and the page that draws it.
#include "world.h"
#include "../src/rules/history.h"
#include "../src/view/history_page.h"
#include "../src/view/player.h"
#include "../src/view/slots.h"
#include "first_parts.h"

static uint8_t memory[32768];
static Game copy, scratch;
static void mem_read(void *to, uint32_t at, uint32_t bytes) { memcpy(to, memory + at, bytes); }
static void mem_write(const void *from, uint32_t at, uint32_t bytes) { memcpy(memory + at, from, bytes); }
static void tell_of(EventKind kind, int who, int other, int what, int extra, int foe)
{
    event_add(&g, (Event){.kind = kind, .who = who, .other = other, .what = what, .extra = extra, .foe = foe});
}

static void a_moment_is_kept_every_ten_turns(void)
{
    world();
    settle_at(0, 10, 10), settle_at(1, 30, 30);
    put(U_WARRIOR, 0, 11, 11);
    while (g.turn < 25) game_end_turn(&g);
    CHECK(history_has(&g, 0) && history_has(&g, 1) && !history_has(&g, 2));
    CHECK(g.moments[0][0].cities == 1 && g.moments[0][0].people > 0 && g.moments[0][0].soldiers == 1 && g.moments[0][0].strength > 0);
    CHECK(g.moments[1][0].people >= g.moments[0][0].people && g.moments[1][2].people == 0);
}

static void losses_add_up_for_each_war(void)
{
    world();
    tell_of(EVENT_WAR, 1, 0, CAUSE_BORDER, 0, 0);
    for (int i = 0; i < 3; i++) tell_of(EVENT_SEIZED, 0, 1, U_WORKER, 0, 0);
    tell_of(EVENT_FIGHT, 0, 1, U_WARRIOR, 1, U_ARCHER);         // won
    tell_of(EVENT_FIGHT, 0, 1, U_WARRIOR, 0, U_ARCHER);         // lost
    tell_of(EVENT_FIGHT, 0, 1, U_WARRIOR, 1, NOBODY);           // against townspeople
    tell_of(EVENT_SHOT, 0, 1, U_ARCHER, 0, U_ARCHER);           // only hurt
    tell_of(EVENT_PEACE, 0, 1, 0, 0, 0);
    CHECK(g.notes[0].kind == NOTE_WAR && g.notes[1].what == 3 && g.notes[4].kind == NOTE_PEACE && g.notes[5].kind == NOTE_NONE);
    CHECK(history_count(&g, NOTE_BEATEN, 0, 1) == 1 && history_count(&g, NOTE_BEATEN, 1, 0) == 1 && history_count(&g, NOTE_SEIZED, 0, NOBODY) == 3);
    tell_of(EVENT_WAR, 0, 1, 0, 0, 0);
    tell_of(EVENT_SEIZED, 0, 1, U_WORKER, 0, 0);
    CHECK(g.notes[6].kind == NOTE_SEIZED && g.notes[6].what == 1 && history_count(&g, NOTE_SEIZED, 0, 1) == 4);
}

static void the_oldest_notes_make_room(void)
{
    world();
    for (int i = 0; i < HISTORY_NOTES + 5; i++) tell_of(EVENT_CAPTURE, 0, 1, i % 48, 0, 0);
    CHECK(g.notes[0].what == 5 && history_count(&g, NOTE_CITY, 0, 1) == HISTORY_NOTES && g.events[0].kind == EVENT_CAPTURE);
    g.turn = HISTORY_EVERY * HISTORY_MOMENTS + 1;               // someone plays on after the end
    tell_of(EVENT_WAR, 0, 1, 0, 0, 0);
    history_take(&g);
    CHECK(history_count(&g, NOTE_WAR, 0, 1) == 0);
}

static void it_stays_in_the_save(void)
{
    Slots slots;
    memset(memory, 0, sizeof memory);
    slots_open(&slots, (SaveMemory){mem_read, mem_write}, &scratch);
    game_setup_world(&g, 5, 4, 1, WORLD_LAND);
    g.players[0].human = 0;
    while (g.turn < 60 && !g.win_kind) game_end_turn(&g);
    CHECK(slots_write(&slots, 1, &g) && slots_read(&slots, 1, &copy));
    CHECK(!memcmp(g.moments, copy.moments, sizeof g.moments) && !memcmp(g.notes, copy.notes, sizeof g.notes) && g.notes[3].kind);
    // One from before there was a history has two parts less, and opens with none.
    SlotHeader h;
    uint8_t *area = NULL;
    for (int a = 0; a < SLOT_AREAS; a++) if (slots.copies[a].order) area = memory + a * SLOT_BLOCK;
    memcpy(&h, area, sizeof h);
    CHECK(h.later == 2);
    h.later = 0, h.sum = 0;
    h.bytes = pack_first_parts(&g, area + sizeof h, SLOT_BLOCK - sizeof h);
    uint32_t sum = 2166136261u;
    for (size_t i = 0; i < sizeof h; i++) sum = (sum ^ ((uint8_t *)&h)[i]) * 16777619u;
    for (size_t i = 0; i < h.bytes; i++) sum = (sum ^ area[sizeof h + i]) * 16777619u;
    h.sum = sum;
    memcpy(area, &h, sizeof h);
    slots_open(&slots, (SaveMemory){mem_read, mem_write}, &scratch);
    CHECK(slots_read(&slots, 1, &copy) && copy.turn == g.turn && copy.city_count == g.city_count && !history_has(&copy, 2) && !copy.notes[0].kind);
}

static int dot_at(uint8_t dots[WORLD_MAP_H][WORLD_MAP_W / 2], int x, int y) { return x % 2 ? dots[y][x / 2] & 15 : dots[y][x / 2] >> 4; }
static int dots_of(uint8_t dots[WORLD_MAP_H][WORLD_MAP_W / 2], int color, int from, int to)
{
    int count = 0;
    for (int y = from; y < to; y++) for (int x = 0; x < WORLD_MAP_W; x++) count += dot_at(dots, x, y) == color;
    return count;
}

static void the_chart_hides_what_nobody_told(void)
{
    static uint8_t dots[WORLD_MAP_H][WORLD_MAP_W / 2];
    Menu m = {0};
    world();
    settle_at(0, 10, 10), settle_at(1, 30, 30);
    while (g.turn < 35) game_end_turn(&g);
    g.win_kind = WIN_NONE;                                      // in a world this empty someone has won by now
    for (int show = 0; show < SHOWS; show++) {
        history_paint(&g, show, dots);
        menu_history(&m, &g, show);
        bool all = show == SHOW_LAND;
        CHECK_MSG((dots_of(dots, DOT_TEAM + 1, 0, CHART_BOTTOM + 1) > 0) == all && dots_of(dots, DOT_TEAM, 0, CHART_BOTTOM + 1) > 0 && m.count == 2 && !strstr(m.lines[1].text, "\t?") == all, "show %d", show);
        CHECK(strlen(m.note) <= MENU_WIDTH && strlen(m.foot) <= MENU_WIDTH);
    }
    g.players[0].relation[1] = g.players[1].relation[0] = UNMET;
    CHECK(!history_shown(&g, 1, SHOW_LAND));
    g.win_kind = WIN_SCORE;
    for (int show = 0; show < SHOWS; show++) CHECK(history_shown(&g, 1, show));
}

static void wars_are_bars_below_the_chart(void)
{
    static uint8_t dots[WORLD_MAP_H][WORLD_MAP_W / 2];
    world();
    settle_at(0, 10, 10);
    g.turn = 20;
    tell_of(EVENT_WAR, 1, 0, 0, 0, 0);
    g.turn = 30;
    tell_of(EVENT_PEACE, 1, 0, 0, 0, 0);
    g.turn = 40;
    history_paint(&g, SHOW_LAND, dots);
    CHECK(dot_at(dots, history_x(&g, 25), CHART_WARS) == DOT_TEAM + 1 && dot_at(dots, history_x(&g, 15), CHART_WARS) == DOT_NONE && dot_at(dots, history_x(&g, 35), CHART_WARS) == DOT_NONE);
}

static void z_turns_the_world_over(void)
{
    static Player p;
    world();
    settle_at(0, 10, 10);
    player_start(&p, &g);
    p.screen = SCREEN_WORLD;
    player_update(&p, &g, (Input){.z = true}, 0.02f);
    CHECK(p.screen == SCREEN_HISTORY && p.menu.tab == WORLD_TAB && p.menu.chart == 1 + SHOW_LAND);
    player_update(&p, &g, (Input){.dir = {0, 1}}, 0.02f);
    player_update(&p, &g, (Input){0}, 0.02f);
    CHECK(p.menu.chart == 1 + SHOW_PEOPLE);
    player_update(&p, &g, (Input){.z = true}, 0.02f);
    CHECK(p.screen == SCREEN_WORLD && !p.menu.chart);
    p.screen = SCREEN_ENDING, p.ended = true;
    player_update(&p, &g, (Input){.z = true}, 0.02f);
    CHECK(p.screen == SCREEN_HISTORY);
    player_update(&p, &g, (Input){.b = true}, 0.02f);
    CHECK(p.screen == SCREEN_ENDING);
}

int main(void)
{
    RUN(a_moment_is_kept_every_ten_turns); RUN(losses_add_up_for_each_war); RUN(the_oldest_notes_make_room); RUN(it_stays_in_the_save);
    RUN(the_chart_hides_what_nobody_told); RUN(wars_are_bars_below_the_chart); RUN(z_turns_the_world_over);
    return FINISH();
}
