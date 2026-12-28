// Real games saved to pretend flash, with the power cut at every step.
#include "check.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "../src/rules/game.h"
#include "../src/rules/map.h"
#include "../src/view/flash_saves.h"

static uint8_t chip[FLASH_SAVES_BYTES], start[FLASH_SAVES_BYTES];
static Game g, next, other, back, scratch;
static Slots s;
static long power = -1, steps;
static int outside, erases;

static bool step(void) { steps++; if (power < 0) return true; if (!power) return false; power--; return true; }
static void rd(uint32_t at, void *to, uint32_t n) { if (at + n > sizeof chip) { outside++; return; } memcpy(to, chip + at, n); }
static void er(uint32_t at)
{
    if (at % FLASH_SECTOR || at + FLASH_SECTOR > sizeof chip) { outside++; return; }
    // Cut before, a third of the way or two thirds: some bytes are left as noise.
    for (int part = 0; part < 3; part++) {
        if (!step()) { if (part) for (int i = 0; i < FLASH_SECTOR; i++) if (rand() % 3 < part) chip[at + i] |= rand(); return; }
    }
    memset(chip + at, 0xFF, FLASH_SECTOR);
    erases++;
}
static void pr(uint32_t at, const void *from, uint32_t n)
{
    if (at + n > sizeof chip || at / FLASH_PAGE != (at + n - 1) / FLASH_PAGE) { outside++; return; }
    // Flash can only clear bits. A cut byte may have cleared just some of them.
    for (uint32_t i = 0; i < n; i++) {
        uint8_t b = ((const uint8_t *)from)[i];
        if (!step()) { chip[at + i] &= b | rand(); return; }
        chip[at + i] &= b;
    }
}
static void on(void) { slots_open(&s, flash_saves((FlashDriver){rd, er, pr}), &scratch); }
static bool same(const Game *a, const Game *b) { return !memcmp(a, b, offsetof(Game, now)); }

static void a_power_cut_keeps_a_good_save(void)
{
    int bad = 0, kept = 0, renewed = 0; long cuts = 0;
    for (int size = 0; size <= MAP_LARGE; size += MAP_LARGE) {
        for (int i = 0; i < (int)sizeof chip; i++) chip[i] = rand();       // a chip straight from the factory line
        on();
        for (int i = 0; i < SLOTS; i++) bad += slots_info(&s, i).used;
        game_setup_with(&other, &(GameSetup){11, 4, 1, 0, {ANYONE, ANYONE, ANYONE, ANYONE}, 1, size});
        bad += !slots_write(&s, 1, &other);
        game_setup_with(&g, &(GameSetup){5, 4, 1, 0, {ANYONE, ANYONE, ANYONE, ANYONE}, 1, size});
        g.players[0].human = 0;
        while (g.turn < 90 && !g.win_kind) { game_end_turn(&g); bad += !slots_write(&s, 0, &g); }
        next = g;
        game_end_turn(&next);
        memcpy(start, chip, sizeof chip);
        steps = 0; bad += !slots_write(&s, 0, &next); long all = steps;
        for (long cut = 0; cut <= all; cut++, cuts++) {
            memcpy(chip, start, sizeof chip);
            on(); power = cut; slots_write(&s, 0, &next); power = -1;
            on();
            bool ok = slots_read(&s, 0, &back), old = ok && same(&back, &g), new = ok && same(&back, &next);
            kept += old; renewed += new;
            if (!old && !new) bad++;
            if (cut == all && !new) bad++;
            if (!slots_read(&s, 1, &back) || !same(&back, &other)) bad++;
            if (cut % 50 == 0) {        // and the next save after a cut still works
                if (!slots_write(&s, 0, &next)) bad++;
                on();
                if (!slots_read(&s, 0, &back) || !same(&back, &next)) bad++;
            }
        }
    }
    CHECK_MSG(!bad && !outside, "%ld cuts: %d wrong, %d outside the save area", cuts, bad, outside);
    CHECK_MSG(kept > 1000 && renewed >= 2 && erases, "%d kept the last save, %d had the new one", kept, renewed);
}

// A chip that stops taking anything: the save says so, and the last one is still there.
static void a_dead_chip_is_noticed(void)
{
    memset(chip, 0xFF, sizeof chip);
    on();
    game_setup(&g, 7, 4, 1);
    CHECK(slots_write(&s, 2, &g));
    next = g;
    for (int i = 0; i < 3; i++) {
        game_end_turn(&next);
        power = i * 100;             // even a new game takes more
        CHECK(!slots_write(&s, 2, &next));
    }
    power = -1;
    on();
    CHECK(slots_read(&s, 2, &back) && same(&back, &g));
}

int main(void)
{
    RUN(a_power_cut_keeps_a_good_save); RUN(a_dead_chip_is_noticed);
    return FINISH();
}
