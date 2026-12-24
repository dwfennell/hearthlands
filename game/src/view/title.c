#include "title.h"

#include <stdio.h>

enum { LINE_CONTINUE, LINE_NEW, LINE_RIVALS, LINE_DIFFICULTY, LINE_WORLD, LINE_MAP, LINE_NO, LINE_YES };

static void write_menu(Title *t)
{
    static const char *LEVELS[] = {"Gentle", "Fair", "Hard"};
    Menu *m = &t->menu;
    menu_clear(m, "");
    if (t->sure) {
        menu_add(m, LINE_NO, true, "Keep my saved game");
        menu_add(m, LINE_YES, true, "Replace it");
        menu_move(m, 0);
        return;
    }
    if (t->saved) menu_add(m, LINE_CONTINUE, true, "Continue");
    menu_add(m, LINE_NEW, true, "New game");
    if (t->rivals) menu_add(m, LINE_RIVALS, true, "Rivals      < %d >", t->rivals);
    else menu_add(m, LINE_RIVALS, true, "Rivals      < none >");
    menu_add(m, LINE_DIFFICULTY, t->rivals > 0, "Difficulty  < %s >", LEVELS[t->difficulty]);
    menu_add(m, LINE_WORLD, true, "World       < %s >", t->world == WORLD_ISLANDS ? "Islands" : "One land");
    menu_add(m, LINE_MAP, true, "Map         < %lu >", (unsigned long)t->map);
    menu_move(m, 0);
}

void title_start(Title *t, bool saved, uint32_t map)
{
    *t = (Title){.rivals = 3, .difficulty = 1, .map = map, .saved = saved};
    write_menu(t);
}

TitleChoice title_update(Title *t, Input in, uint32_t random, float dt)
{
    Point step = stepper_update(&t->stepper, in.dir, dt);
    if (step.y) menu_move(&t->menu, step.y);
    int line = menu_value(&t->menu), by = in.a ? 1 : step.x;
    if (line == LINE_RIVALS) t->rivals = (t->rivals + by + MAX_PLAYERS) % MAX_PLAYERS;
    if (line == LINE_DIFFICULTY) t->difficulty = (t->difficulty + by + 3) % 3;
    if (line == LINE_WORLD) t->world = (t->world + by + WORLDS) % WORLDS;
    if (line == LINE_MAP && in.a) t->map = random % MAP_NUMBERS + 1;
    else if (line == LINE_MAP) t->map = (t->map + by + MAP_NUMBERS - 1) % MAP_NUMBERS + 1;
    if (in.a && line == LINE_CONTINUE) return TITLE_CONTINUE;
    if (in.a && line == LINE_YES) return TITLE_NEW;
    if (t->sure && (in.a || in.b)) { t->sure = false; t->menu.at = 0; }
    else if (!t->sure && ((in.a && line == LINE_NEW) || in.start)) {
        if (!t->saved) return TITLE_NEW;
        if (in.start && line == LINE_CONTINUE) return TITLE_CONTINUE;
        t->sure = true;
        t->menu.at = 0;
    }
    write_menu(t);
    return TITLE_WAITING;
}
