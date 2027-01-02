// Packing saved games, and the three slots they go in.
#include "check.h"

#include <stdlib.h>
#include <string.h>
#include "../src/rules/game.h"
#include "../src/rules/players.h"
#include "../src/view/pack.h"
#include "old_save.h"
#include "first_parts.h"
#include "../src/view/slots.h"
#include "../src/view/settings.h"

static uint8_t memory[SAVE_SPACE];
static long power = -1;             // bytes that can still be written, or -1 for no limit
static Slots slots;
static Game g, copy, scratch;

static void mem_read(void *to, uint32_t at, uint32_t bytes)
{
    CHECK(at + bytes <= sizeof memory);
    memcpy(to, memory + at, bytes);
}

static void mem_write(const void *from, uint32_t at, uint32_t bytes)
{
    CHECK(at + bytes <= sizeof memory);
    if (power >= 0 && bytes > power) bytes = power;
    if (power >= 0) power -= bytes;
    memcpy(memory + at, from, bytes);
}

static const SaveMemory MEMORY = {mem_read, mem_write};

static void switch_on(void) { power = -1; slots_open(&slots, MEMORY, &scratch); }
static void empty(void) { memset(memory, 0xA5, sizeof memory); switch_on(); }

static void a_game(Game *to, int map, int turns, int world)
{
    game_setup_world(to, map, 4, 1, world);
    to->players[0].human = 0;
    for (int i = 0; i < turns && to->win_kind == WIN_NONE; i++) game_end_turn(to);
}

// They lie past the saved games, and neither touches the other.
static void settings_are_kept_beside_the_games(void)
{
    empty();
    settings_load(MEMORY);
    CHECK(!settings.no_music && !settings.no_sounds && settings.hints);
    a_game(&g, 9, 30, WORLD_LAND);
    for (int s = 0; s < SLOTS; s++) CHECK(slots_write(&slots, s, &g) && slots_write(&slots, s, &g));
    settings = (Settings){.no_music = 1, .told = {5, 0, 0x8001, 7}};
    settings_keep(MEMORY);
    settings = (Settings){0};
    switch_on();
    for (int s = 0; s < SLOTS; s++) CHECK(slots_read(&slots, s, &copy) && slots_write(&slots, s, &copy) && slots_write(&slots, s, &copy));
    settings_load(MEMORY);
    CHECK(settings.no_music == 1 && !settings.no_sounds && !settings.hints && settings.told[0] == 5 && settings.told[2] == 0x8001 && settings.told[3] == 7);
    settings = (Settings){0};
}

// From before there were hints: eight bytes of nothing at the end.
static void older_settings_still_count(void)
{
    empty();
    struct { uint32_t magic; uint8_t no_music, no_sounds; uint16_t check; uint32_t unused[2]; } old = {0x504F5354, 1, 1, (uint16_t)~0x0101, {0}};
    mem_write(&old, SLOT_AREAS * SLOT_BLOCK, sizeof old);
    settings_load(MEMORY);
    CHECK(settings.no_music == 1 && settings.no_sounds == 1 && settings.hints && !settings.told[0]);
    settings = (Settings){0};
}

static void a_loaded_game_goes_on_the_same(void)
{
    for (int world = 0; world < WORLDS; world++) {
        empty();
        a_game(&g, 9, 60, world);
        CHECK(slots_write(&slots, 1, &g));
        switch_on();
        memset(&copy, 0x5A, sizeof copy);
        CHECK(slots_read(&slots, 1, &copy) && copy.turn == g.turn);
        for (int i = 0; i < 20; i++) { game_end_turn(&g); game_end_turn(&copy); }
        CHECK(g.turn > 60 && memcmp(&g, &copy, offsetof(Game, units)) == 0);
        CHECK(memcmp(g.units, copy.units, g.unit_count * sizeof(Unit)) == 0);
    }
}

// Playing one turn again, as after loading, must not depend on what was thought the first time.
static void a_turn_played_twice_is_the_same(void)
{
    static Game before, once;
    for (int world = 0; world < WORLDS; world++) {
        a_game(&g, 9, 60, world);
        for (int i = 0; i < 20; i++) {
            before = g;
            game_end_turn(&g);
            once = g;
            g = before;
            game_end_turn(&g);
            CHECK(memcmp(&g, &once, offsetof(Game, units)) == 0 && memcmp(g.units, once.units, g.unit_count * sizeof(Unit)) == 0);
        }
    }
}

static void slots_are_apart(void)
{
    empty();
    CHECK(slots_newest(&slots) == -1 && !slots_info(&slots, 0).used && !slots_read(&slots, 0, &copy) && copy.turn == 0);
    for (int s = 0; s < SLOTS; s++) { a_game(&g, 20 + s, 5 + s, s & 1); CHECK(slots_write(&slots, s, &g)); }
    a_game(&g, 30, 12, 0);
    CHECK(slots_write(&slots, 1, &g) && slots_write(&slots, 1, &g) && slots_write(&slots, 1, &g));
    switch_on();
    CHECK(slots_newest(&slots) == 1);
    for (int s = 0; s < SLOTS; s++) {
        SlotInfo info = slots_info(&slots, s);
        CHECK(slots_read(&slots, s, &copy) && copy.seed == (s == 1 ? 30u : 20u + s));
        CHECK(info.used && !info.ended && info.turn == copy.turn && info.world == copy.world && info.difficulty == 1 && info.rivals == 3 && info.people == copy.players[0].people && info.people);
    }
}

// Whenever the power goes, the slot holds the new game or the one before it.
static void a_save_cut_short_does_no_harm(void)
{
    static uint8_t start[SAVE_SPACE];
    empty();
    a_game(&g, 41, 9, 0);
    CHECK(slots_write(&slots, 2, &g));
    a_game(&g, 40, 30, 0);
    CHECK(slots_write(&slots, 0, &g));
    game_end_turn(&g);
    CHECK(slots_write(&slots, 0, &g));
    int turn = g.turn, olds = 0, news = 0;
    memcpy(start, memory, sizeof start);
    game_end_turn(&g);
    for (int cut = 0; cut < 4000; cut += 7) {
        memcpy(memory, start, sizeof start);
        switch_on();
        power = cut;
        slots_write(&slots, 0, &g);
        switch_on();
        CHECK(slots_read(&slots, 0, &copy) && (copy.turn == turn || copy.turn == turn + 1));
        copy.turn == turn ? olds++ : news++;
        CHECK(slots_read(&slots, 2, &copy) && copy.seed == 41);
    }
    CHECK(olds > 100 && news > 10);
}

static void put_old_save(const Game *old)
{
    memset(memory, 0, sizeof memory);
    SaveHeader h = old_save(old, 3, memory + sizeof h);
    memcpy(memory, &h, sizeof h);
}

static void a_game_from_before_slots_becomes_the_first(void)
{
    a_game(&g, 50, 40, 0);
    before_all_that(&g);
    put_old_save(&g);
    switch_on();
    CHECK(slots_newest(&slots) == 0 && slots_info(&slots, 0).turn == g.turn && !slots_info(&slots, 1).used && !slots_info(&slots, 2).used);
    CHECK(slots_read(&slots, 0, &copy));
    int found = 0;                                              // wheat and the rest came later, so they are added now
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) { found += copy.tiles[y][x].good != 0; copy.tiles[y][x].good = copy.tiles[y][x].late = 0; }
    CHECK(found > 10 && memcmp(&copy, &g, offsetof(Game, units)) == 0);
    a_game(&copy, 51, 3, 0);
    CHECK(slots_write(&slots, 0, &copy));
    switch_on();
    CHECK(slots_read(&slots, 0, &copy) && copy.seed == 51);     // the old one does not come back
    int lost = 0;
    for (int cut = 0; cut < 4000; cut += 7) {                   // nor is it lost if the power goes on the way
        put_old_save(&g);
        power = cut;
        slots_open(&slots, MEMORY, &scratch);
        switch_on();
        lost += !slots_read(&slots, 0, &copy) || copy.turn != g.turn;
    }
    CHECK(lost == 0);
}

static void damaged_saves_are_refused(void)
{
    static uint8_t good[SAVE_SPACE];
    empty();
    a_game(&g, 60, 30, 0);
    CHECK(slots_write(&slots, 0, &g));
    memcpy(good, memory, sizeof good);
    srand(1);
    int wrong = 0, refused = 0;
    for (int i = 0; i < 2000; i++) {
        memcpy(memory, good, sizeof good);
        memory[rand() % sizeof memory] ^= 1 << rand() % 8;
        switch_on();
        if (!slots_read(&slots, 0, &copy)) refused++;
        else wrong += copy.turn != g.turn || memcmp(&copy, &g, offsetof(Game, units)) != 0;
    }
    CHECK(wrong == 0 && refused > 20);
}

static void a_game_that_does_not_fit_keeps_the_last_save(void)
{
    empty();
    a_game(&g, 70, 10, 0);
    CHECK(slots_write(&slots, 0, &g));
    copy = g;
    copy.unit_count = MAX_UNITS;
    for (size_t i = 0; i < sizeof copy.tiles; i++) ((uint8_t *)copy.tiles)[i] = rand();
    CHECK(!slots_write(&slots, 0, &copy));
    switch_on();
    CHECK(slots_read(&slots, 0, &copy) && copy.turn == g.turn);
}

// Whole games must fit on every world, large ones too, with some to spare.
static void long_games_fit(void)
{
    for (int kind = 0; kind < WORLDS * 2; kind++) {
        empty();
        unsigned most = 0;
        GameSetup setup = {.seed = 37 + kind, .players = 4, .difficulty = 1, .world = kind % WORLDS, .people = {ANYONE, ANYONE, ANYONE, ANYONE}, .humans = 1, .size = kind < WORLDS ? 0 : MAP_LARGE};
        game_setup_with(&g, &setup);
        g.players[0].human = 0;
        while (g.win_kind == WIN_NONE && g.turn < 200) {
            game_end_turn(&g);
            if (g.turn % 5 || g.turn < 60) continue;
            CHECK_MSG(slots_write(&slots, 0, &g), "world %d size %d turn %d", g.world, g.size, g.turn);
            for (int i = 0; i < (int)(sizeof slots.copies / sizeof *slots.copies); i++) if (slots.copies[i].bytes > most) most = slots.copies[i].bytes;
        }
        CHECK_MSG(most < 7200, "%u bytes", most);
    }
}

// Puts what a slot holds where it lay when each slot had two blocks of its own.
static void put_in_block(const Game *game, int block, int order)
{
    static uint8_t keep[SAVE_SPACE], payload[SLOT_BLOCK];
    memcpy(keep, memory, sizeof keep);
    empty();
    CHECK(slots_write(&slots, 0, game));
    SlotHeader h = {0};
    for (int i = 0; i < SLOT_AREAS; i++) if (slots.copies[i].order) h = slots.copies[i];
    h.later = 0, h.bytes = pack_first_parts((Game *)game, payload, sizeof payload);
    CHECK_MSG(h.bytes > 0 && h.bytes <= 5456 - sizeof h, "%u bytes", (unsigned)h.bytes);
    h.version = 1, h.order = order, h.slot = 0, h.sum = 0;
    uint32_t sum = 2166136261u;
    for (size_t i = 0; i < sizeof h; i++) sum = (sum ^ ((uint8_t *)&h)[i]) * 16777619u;
    for (size_t i = 0; i < h.bytes; i++) sum = (sum ^ payload[i]) * 16777619u;
    h.sum = sum;
    memcpy(memory, keep, sizeof memory);
    memcpy(memory + block * 5456, &h, sizeof h);
    memcpy(memory + block * 5456 + sizeof h, payload, h.bytes);
}

// Wherever each slot's last save lay, and whenever the power goes, its last turn is there afterwards.
static void old_blocks_are_moved_without_loss(void)
{
    static const uint8_t BLOCKS[SLOTS][2] = {{5, 0}, {1, 3}, {2, 4}};
    static Game last[SLOTS], older[SLOTS];
    static uint8_t start[SAVE_SPACE];
    for (int s = 0; s < SLOTS; s++) {                   // big games, that fill most of a block
        GameSetup setup = {.seed = 3 + s, .players = 4, .difficulty = 1, .world = WORLD_LAND, .people = {ANYONE, ANYONE, ANYONE, ANYONE}, .humans = 1, .size = MAP_LARGE};
        game_setup_with(&g, &setup);
        g.players[0].human = 0;
        while (g.turn < 80 && !g.win_kind) game_end_turn(&g);
        older[s] = g;
        game_end_turn(&g);
        last[s] = g;
    }
    int lost = 0, moved = 0;
    for (int way = 0; way < 16; way++) {                // the last three bits: which block; the first: is there an older save
        memset(memory, 0, sizeof memory);
        for (int s = 0; s < SLOTS; s++) {
            int which = way >> s & 1;
            put_in_block(&last[s], BLOCKS[s][which], 10 + s);
            if (way & 8) put_in_block(&older[s], BLOCKS[s][!which], 3 + s);
        }
        memcpy(start, memory, sizeof start);
        for (int cut = 0; cut < 16500; cut += 211) {
            memcpy(memory, start, sizeof start);
            power = cut;
            slots_open(&slots, MEMORY, &scratch);
            switch_on();
            for (int s = 0; s < SLOTS; s++) {
                bool there = slots_read(&slots, s, &copy) && copy.turn == last[s].turn && copy.seed == last[s].seed;
                there ? moved++ : lost++;
            }
        }
        for (int s = 0; s < SLOTS; s++) CHECK(slots_delete(&slots, s));
        switch_on();
        CHECK(slots_newest(&slots) == -1);              // and none comes back
    }
    CHECK_MSG(!lost && moved > 1000, "%d lost, %d there", lost, moved);
}

// A struct that has grown at its end still opens what was saved before.
static void records_can_grow(void)
{
    uint8_t before[20][3], after[30][5], out[400];
    for (int i = 0; i < 60; i++) before[i / 3][i % 3] = i * 7;
    memset(after, 0, sizeof after);
    size_t bytes = pack(&(PackPart){before, 3, 20, 4}, 1, out, sizeof out);
    CHECK(bytes > 0 && unpack(&(PackPart){after, 5, 30, 4}, 1, out, bytes));
    for (int i = 0; i < 30; i++) for (int k = 0; k < 5; k++) CHECK(after[i][k] == (i < 20 && k < 3 ? before[i][k] : 0));
    CHECK(!unpack(&(PackPart){after, 5, 19, 4}, 1, out, bytes) && !unpack(&(PackPart){after, 2, 30, 4}, 1, out, bytes));
    CHECK(pack(&(PackPart){before, 3, 20, 4}, 1, out, 20) == 0);
}

// Three real games, saved before there were governments and the last three wonders.
static void saves_from_before_governments_open(void)
{
    static const struct { int turn, cities, wonders, size; } WAS[SLOTS] = {{60, 21, 3, 0}, {110, 18, 8, 0}, {87, 36, 8, MAP_LARGE}};
    FILE *f = fopen("tests/before_governments.sav", "rb");
    CHECK(f && fread(memory, 1, sizeof memory, f) == sizeof memory);
    if (f) fclose(f);
    switch_on();
    for (int s = 0; s < SLOTS; s++) {
        int built = 0;
        CHECK(slots_read(&slots, s, &g) && g.turn == WAS[s].turn && g.city_count == WAS[s].cities && g.size == WAS[s].size);
        for (int w = 0; w < WONDERS; w++) { bool stands = wonder_holder(&g, w) != NOBODY; built += stands; CHECK(!stands || w < W_HALL); }
        CHECK_MSG(built == WAS[s].wonders, "%d", built);
        for (int p = 0; p < SEATS; p++) CHECK(!g.players[p].government && !g.players[p].changing);
        for (int i = 0; i < 15; i++) game_end_turn(&g);
        CHECK(slots_write(&slots, s, &g) && slots_read(&slots, s, &copy) && copy.turn == g.turn);
    }
}

static void governments_and_late_wonders_are_kept(void)
{
    empty();
    a_game(&g, 12, 40, 0);
    g.players[1].government = GOV_REPUBLIC, g.players[1].becoming = GOV_COUNCIL, g.players[1].changing = 2;
    wonder_place(&g, W_CHARTER, 1);
    wonder_place(&g, W_WALL, 0);
    CHECK(slots_write(&slots, 0, &g));
    switch_on();
    CHECK(slots_read(&slots, 0, &copy) && copy.players[1].becoming == GOV_COUNCIL && copy.players[1].changing == 2 && copy.players[1].government == GOV_REPUBLIC);
    CHECK(wonder_here(&copy, 1, W_CHARTER) && wonder_here(&copy, 0, W_WALL) && copy.size == g.size);
}

// Memory that takes nothing for a while must not cost the last good save, and the player is told.
static void saves_that_fail_are_noticed(void)
{
    empty();
    a_game(&g, 14, 20, 0);
    CHECK(slots_write(&slots, 0, &g));
    int good = g.turn;
    for (int i = 0; i < 3; i++) {
        game_end_turn(&g);
        power = i * 700;                                    // nothing at all, or a part
        CHECK(!slots_write(&slots, 0, &g));
        CHECK(slots_info(&slots, 0).turn == good);
    }
    switch_on();
    CHECK(slots_read(&slots, 0, &copy) && copy.turn == good);
    CHECK(slots_write(&slots, 0, &g));
    switch_on();
    CHECK(slots_read(&slots, 0, &copy) && copy.turn == g.turn);
}

static void a_deleted_game_stays_gone(void)
{
    empty();
    for (int s = 0; s < SLOTS; s++) { a_game(&g, 80 + s, 5 + s, 0); CHECK(slots_write(&slots, s, &g) && slots_write(&slots, s, &g)); }
    CHECK(slots_delete(&slots, 2) && !slots_info(&slots, 2).used && slots_newest(&slots) == 1);
    switch_on();                                                // neither copy comes back
    CHECK(!slots_info(&slots, 2).used && !slots_read(&slots, 2, &copy) && slots_newest(&slots) == 1);
    for (int s = 0; s < 2; s++) CHECK(slots_read(&slots, s, &copy) && copy.seed == 80u + s);
    CHECK(slots_write(&slots, 2, &g) && slots_newest(&slots) == 2);         // and the slot can be used again
    CHECK(slots_delete(&slots, 0) && slots_delete(&slots, 1) && slots_delete(&slots, 2) && slots_newest(&slots) == -1);
    put_old_save((before_all_that(&g), &g));                    // nor does one from before there were slots
    switch_on();
    CHECK(slots_info(&slots, 0).used && slots_delete(&slots, 0));
    switch_on();
    CHECK(slots_newest(&slots) == -1);
}

// If the power goes, the game is still there as it was last saved, or it is gone. An older turn must not come back.
static void deleting_cut_short_does_no_harm(void)
{
    static uint8_t start[SAVE_SPACE];
    empty();
    a_game(&g, 85, 9, 0);
    CHECK(slots_write(&slots, 1, &g));
    a_game(&g, 84, 20, 0);
    for (int again = 0; again < 2; again++) {                   // with the newer copy in either place
        game_end_turn(&g);
        CHECK(slots_write(&slots, 0, &g));
        game_end_turn(&g);
        CHECK(slots_write(&slots, 0, &g));
        if (again) { game_end_turn(&g); CHECK(slots_write(&slots, 0, &g)); }
        int kept = 0, gone = 0;
        memcpy(start, memory, sizeof start);
        for (int cut = 0; cut <= SLOT_AREAS * (int)sizeof(SlotHeader); cut++) {
            memcpy(memory, start, sizeof start);
            switch_on();
            power = cut;
            bool deleted = slots_delete(&slots, 0);
            switch_on();
            bool there = slots_read(&slots, 0, &copy);
            CHECK(!there || copy.turn == g.turn);
            CHECK(!deleted || !there);
            there ? kept++ : gone++;
            CHECK(slots_read(&slots, 1, &copy) && copy.seed == 85);
        }
        CHECK(kept > 10 && gone > 0);
        memcpy(memory, start, sizeof start);
        switch_on();
    }
}

int main(void)
{
    RUN(a_deleted_game_stays_gone); RUN(deleting_cut_short_does_no_harm);
    RUN(saves_that_fail_are_noticed);
    RUN(saves_from_before_governments_open); RUN(governments_and_late_wonders_are_kept);
    RUN(records_can_grow); RUN(a_loaded_game_goes_on_the_same); RUN(a_turn_played_twice_is_the_same); RUN(settings_are_kept_beside_the_games); RUN(older_settings_still_count); RUN(slots_are_apart); RUN(a_save_cut_short_does_no_harm);
    RUN(a_game_from_before_slots_becomes_the_first); RUN(damaged_saves_are_refused);
    RUN(a_game_that_does_not_fit_keeps_the_last_save); RUN(long_games_fit); RUN(old_blocks_are_moved_without_loss);
    return FINISH();
}
