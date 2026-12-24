#include "title.h"

#include <string.h>

enum { LINE_NEW, LINE_RIVALS, LINE_DIFFICULTY, LINE_WORLD, LINE_MAP, LINE_KEEP, LINE_GAME = 10, LINE_REPLACE = 20 };    // the last two: plus the slot

static const char *LEVELS[] = {"Gentle", "Fair", "Hard"};

static const char *world_word(const SlotInfo *s) { return s->world == WORLD_ISLANDS ? "islands" : "one land"; }

static void write_menu(Title *t)
{
    Menu *m = &t->menu;
    menu_clear(m, "");
    if (t->full) {
        menu_add(m, LINE_KEEP, true, "Keep all my saved games");
        for (int i = 0; i < SLOTS; i++)
            menu_add(m, LINE_REPLACE + i, true, "Replace %d: Turn %d, %s", i + 1, t->saved[i].turn, world_word(&t->saved[i]));
        menu_move(m, 0);
        return;
    }
    for (int i = 0; i < SLOTS; i++) {
        const SlotInfo *s = &t->saved[i];
        if (s->used) menu_add(m, LINE_GAME + i, true, "%d: Turn %d, %s, %s", i + 1, s->turn, world_word(s), s->ended ? "ended" : LEVELS[s->difficulty % 3]);
    }
    menu_add(m, LINE_NEW, true, "New game");
    if (t->rivals) menu_add(m, LINE_RIVALS, true, "Rivals      < %d >", t->rivals);
    else menu_add(m, LINE_RIVALS, true, "Rivals      < none >");
    menu_add(m, LINE_DIFFICULTY, t->rivals > 0, "Difficulty  < %s >", LEVELS[t->difficulty]);
    menu_add(m, LINE_WORLD, true, "World       < %s >", t->world == WORLD_ISLANDS ? "Islands" : "One land");
    menu_add(m, LINE_MAP, true, "Map         < %lu >", (unsigned long)t->map);
    menu_move(m, 0);
}

// The list of saved games and settings, starting on the game played last.
static void open_list(Title *t)
{
    t->full = false;
    t->menu.at = 0;
    write_menu(t);
    for (int i = 0; i < t->menu.count; i++) if (t->newest >= 0 && t->menu.lines[i].value == LINE_GAME + t->newest) t->menu.at = i;
}

void title_start(Title *t, const SlotInfo saved[SLOTS], int newest, uint32_t map)
{
    *t = (Title){.rivals = 3, .difficulty = 1, .map = map, .newest = newest};
    memcpy(t->saved, saved, sizeof t->saved);
    open_list(t);
}

TitleChoice title_update(Title *t, Input in, uint32_t random, float dt)
{
    Point step = stepper_update(&t->stepper, in.dir, dt);
    if (step.y) menu_move(&t->menu, step.y);
    int line = menu_value(&t->menu), by = in.a ? 1 : step.x;
    if (t->full) {
        if (in.a && line >= LINE_REPLACE) { t->slot = line - LINE_REPLACE; return TITLE_NEW; }
        if (in.a || in.b) open_list(t);
        return TITLE_WAITING;
    }
    if ((in.a || in.start) && line >= LINE_GAME) { t->slot = line - LINE_GAME; return TITLE_CONTINUE; }
    if (line == LINE_RIVALS) t->rivals = (t->rivals + by + MAX_PLAYERS) % MAX_PLAYERS;
    if (line == LINE_DIFFICULTY) t->difficulty = (t->difficulty + by + 3) % 3;
    if (line == LINE_WORLD) t->world = (t->world + by + WORLDS) % WORLDS;
    if (line == LINE_MAP && in.a) t->map = random % MAP_NUMBERS + 1;
    else if (line == LINE_MAP) t->map = (t->map + by + MAP_NUMBERS - 1) % MAP_NUMBERS + 1;
    if ((in.a && line == LINE_NEW) || in.start) {
        for (t->slot = 0; t->slot < SLOTS; t->slot++) if (!t->saved[t->slot].used) return TITLE_NEW;
        t->full = true;
        t->menu.at = 0;
    }
    write_menu(t);
    return TITLE_WAITING;
}
