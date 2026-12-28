#include "title.h"

#include <stdio.h>
#include <string.h>
#include "../rules/rules.h"

// The lines with a number after them come once for each slot or player.
enum {
    LINE_NEW, LINE_START, LINE_HUMANS, LINE_RIVALS, LINE_DIFFICULTY, LINE_WORLD, LINE_MAP, LINE_KEEP, LINE_ABOUT,
    LINE_GAME = 12, LINE_REPLACE = 20, LINE_DELETE = 24, LINE_PEOPLE = 30
};

static const char *LEVELS[] = {"Gentle", "Fair", "Hard"};
static const char *WORLD_NAMES[WORLDS][2] = {[WORLD_LAND] = {"One land", "Large land"}, [WORLD_ISLANDS] = {"Islands", "Large islands"}};

// Games from before peoples could be chosen say how hard they are instead.
static void add_game(Menu *m, int slot, const SlotInfo *s)
{
    const char *world = s->world == WORLD_ISLANDS ? "islands" : "one land", *people = s->people && s->people <= PEOPLES ? PEOPLE[s->people - 1].name : NULL;
    if (people) menu_add(m, LINE_GAME + slot, true, "%d: %s, turn %d, %s", slot + 1, people, s->turn, s->ended ? "ended" : world);
    else menu_add(m, LINE_GAME + slot, true, "%d: Turn %d, %s, %s", slot + 1, s->turn, world, s->ended ? "ended" : LEVELS[s->difficulty % 3]);
}

// The same game, on a line that would lose it. line: LINE_REPLACE or LINE_DELETE
static void add_loss(Menu *m, int line, const char *verb, int slot, const SlotInfo *s)
{
    if (s->people && s->people <= PEOPLES) menu_add(m, line + slot, true, "%s %d: %s, turn %d", verb, slot + 1, PEOPLE[s->people - 1].name, s->turn);
    else menu_add(m, line + slot, true, "%s %d: Turn %d, %s", verb, slot + 1, s->turn, s->world == WORLD_ISLANDS ? "islands" : "one land");
}

static void write_setup(Title *t)
{
    Menu *m = &t->menu;
    menu_add(m, LINE_START, true, "Start the game");
    menu_add(m, LINE_HUMANS, true, "Players      < %d >", t->humans);
    if (t->rivals) menu_add(m, LINE_RIVALS, true, "Rivals       < %d >", t->rivals);
    else menu_add(m, LINE_RIVALS, t->humans < MAX_PLAYERS, "Rivals       < none >");
    for (int p = 0; p < t->humans + t->rivals; p++) {
        const char *people = t->people[p] == ANYONE ? "Anyone" : PEOPLE[t->people[p]].name;
        if (p >= t->humans) menu_add(m, LINE_PEOPLE + p, true, "  Rival %d    < %s >", p - t->humans + 1, people);
        else if (t->humans == 1) menu_add(m, LINE_PEOPLE, true, "Your people  < %s >", people);
        else menu_add(m, LINE_PEOPLE + p, true, "  Player %d   < %s >", p + 1, people);
    }
    menu_add(m, LINE_DIFFICULTY, t->rivals > 0, "Difficulty   < %s >", LEVELS[t->difficulty]);
    menu_add(m, LINE_WORLD, true, "World        < %s >", WORLD_NAMES[t->world][t->size != 0]);
    menu_add(m, LINE_MAP, true, "Map          < %lu >", (unsigned long)t->map);
    int line = m->lines[m->at].value, player = line > LINE_PEOPLE && line < LINE_PEOPLE + MAX_PLAYERS ? line - LINE_PEOPLE : 0;
    if (t->people[player] == ANYONE) menu_add(m, LINE_ABOUT, false, "Whoever comes along");
    else menu_add(m, LINE_ABOUT, false, "%s", PEOPLE[t->people[player]].good_at);
}

static void write_menu(Title *t)
{
    Menu *m = &t->menu;
    menu_clear(m, "");
    if (t->page == PAGE_SETUP) write_setup(t);
    if (t->page == PAGE_REPLACE) menu_add(m, LINE_KEEP, true, "Keep all my saved games");
    if (t->page == PAGE_DELETE) menu_add(m, LINE_KEEP, true, "Keep this game");
    if (t->page == PAGE_DELETE) add_loss(m, LINE_DELETE, "Delete", t->slot, &t->saved[t->slot]);
    for (int i = 0; i < SLOTS; i++) {
        if (t->page == PAGE_REPLACE) add_loss(m, LINE_REPLACE, "Replace", i, &t->saved[i]);
        if (t->page == PAGE_GAMES && t->saved[i].used) add_game(m, i, &t->saved[i]);
    }
    if (t->page == PAGE_GAMES) menu_add(m, LINE_NEW, true, "New game");
    menu_move(m, 0);
}

static void write_foot(Title *t)
{
    bool game = t->page == PAGE_GAMES && menu_value(&t->menu) >= LINE_GAME;
    snprintf(t->menu.foot, sizeof t->menu.foot, "%s", game ? "A:play  Z:delete" : "");
}

static void point_at(Title *t, int slot)
{
    for (int i = 0; i < t->menu.count; i++) if (t->menu.lines[i].value == LINE_GAME + slot) t->menu.at = i;
    write_foot(t);
}

// The list starts on the game played last.
void title_open(Title *t, TitlePage page)
{
    t->page = page;
    t->menu.at = t->menu.top = 0;
    write_menu(t);
    if (page == PAGE_GAMES && t->newest >= 0) point_at(t, t->newest);
    else write_foot(t);
}

void title_saves(Title *t, const SlotInfo saved[SLOTS], int newest)
{
    memcpy(t->saved, saved, sizeof t->saved);
    t->newest = newest;
    title_open(t, PAGE_GAMES);
}

void title_start(Title *t, const SlotInfo saved[SLOTS], int newest, uint32_t map)
{
    *t = (Title){.humans = 1, .rivals = 3, .difficulty = 1, .map = map, .people = {map % PEOPLES, ANYONE, ANYONE, ANYONE}};
    title_saves(t, saved, newest);
}

// Nobody plays the same people as someone else. Only rivals can be left open.
static void change_people(Title *t, int player, int by)
{
    int choices = PEOPLES + (player >= t->humans), at = t->people[player] == ANYONE ? PEOPLES : t->people[player];
    for (bool taken = by != 0; taken;) {
        at = (at + by + choices) % choices;
        taken = false;
        for (int p = 0; p < t->humans + t->rivals; p++) taken |= p != player && t->people[p] == at;
    }
    t->people[player] = at == PEOPLES ? ANYONE : at;
}

static void change_rivals(Title *t, int by)
{
    int choices = MAX_PLAYERS - t->humans + 1;
    t->rivals = (t->rivals + by + choices) % choices;
    for (int p = t->humans + t->rivals; p < MAX_PLAYERS; p++) t->people[p] = ANYONE;
}

// Rivals make room when there are not enough seats.
static void change_humans(Title *t, int by)
{
    if (!by) return;
    int before = t->humans;
    t->humans = (t->humans - 1 + by + MAX_PLAYERS) % MAX_PLAYERS + 1;
    if (t->rivals > MAX_PLAYERS - t->humans) t->rivals = MAX_PLAYERS - t->humans;
    for (int p = t->humans; p < before; p++) t->people[p] = ANYONE;
    change_rivals(t, 0);
    for (int p = before; p < t->humans; p++) if (t->people[p] == ANYONE) change_people(t, p, 1);
}

static TitleChoice begin(Title *t)
{
    for (t->slot = 0; t->slot < SLOTS; t->slot++) if (!t->saved[t->slot].used) return TITLE_NEW;
    title_open(t, PAGE_REPLACE);
    return TITLE_WAITING;
}

TitleChoice title_update(Title *t, Input in, uint32_t random, float dt)
{
    Point step = stepper_update(&t->stepper, in.dir, dt);
    if (step.y) menu_move(&t->menu, step.y);
    write_foot(t);
    int line = menu_value(&t->menu), by = in.a ? 1 : step.x;
    bool pressed = in.a || in.start;
    if (t->page == PAGE_REPLACE) {
        if (in.a && line >= LINE_REPLACE) { t->slot = line - LINE_REPLACE; return TITLE_NEW; }
        if (in.a) title_open(t, PAGE_GAMES);
        else if (in.b) title_open(t, PAGE_SETUP);
        return TITLE_WAITING;
    }
    if (t->page == PAGE_DELETE) {                   // only A deletes, and the list starts on keeping it
        if (in.a && line >= LINE_DELETE) return TITLE_DELETE;
        if (in.a || in.b) { title_open(t, PAGE_GAMES); point_at(t, t->slot); }
        return TITLE_WAITING;
    }
    if (t->page == PAGE_GAMES) {
        if (in.z && line >= LINE_GAME) { t->slot = line - LINE_GAME; title_open(t, PAGE_DELETE); return TITLE_WAITING; }
        if (pressed && line >= LINE_GAME) { t->slot = line - LINE_GAME; return TITLE_CONTINUE; }
        if (pressed) title_open(t, PAGE_SETUP);
        return TITLE_WAITING;
    }
    if (in.b) { title_open(t, PAGE_GAMES); return TITLE_WAITING; }
    if (in.start || (in.a && line == LINE_START)) return begin(t);
    if (line >= LINE_PEOPLE) change_people(t, line - LINE_PEOPLE, by);
    if (line == LINE_HUMANS) change_humans(t, by);
    if (line == LINE_RIVALS) change_rivals(t, by);
    if (line == LINE_DIFFICULTY) t->difficulty = (t->difficulty + by + 3) % 3;
    if (line == LINE_WORLD) {                       // each world, usual and then large
        int choice = (t->world * 2 + (t->size != 0) + by + WORLDS * 2) % (WORLDS * 2);
        t->world = choice / 2;
        t->size = choice % 2 ? MAP_LARGE : 0;
    }
    if (line == LINE_MAP && in.a) t->map = random % MAP_NUMBERS + 1;
    else if (line == LINE_MAP) t->map = (t->map + by + MAP_NUMBERS - 1) % MAP_NUMBERS + 1;
    write_menu(t);
    return TITLE_WAITING;
}

GameSetup title_game(const Title *t)
{
    GameSetup s = {.seed = t->map, .players = t->humans + t->rivals, .difficulty = t->difficulty, .world = t->world, .humans = t->humans, .size = t->size};
    memcpy(s.people, t->people, sizeof s.people);
    return s;
}
