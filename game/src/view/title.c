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
static const char *WORLD_NAMES[WORLDS][2] = {[WORLD_LAND] = {"One land", "Large land"}, [WORLD_ISLANDS] = {"Islands", "Large islands"}, [WORLD_CONTINENTS] = {"Continents", "Big continents"}};
static const char *PLAYED_ON[WORLDS] = {[WORLD_LAND] = "one land", [WORLD_ISLANDS] = "islands", [WORLD_CONTINENTS] = "continents"};
static const uint8_t WORLD_ORDER[WORLDS] = {WORLD_LAND, WORLD_CONTINENTS, WORLD_ISLANDS};       // from the most land to the most sea

// Games from before peoples could be chosen say how hard they are instead.
static void add_game(Menu *m, int slot, const SlotInfo *s)
{
    const char *world = PLAYED_ON[s->world % WORLDS], *people = s->people && s->people <= PEOPLES ? PEOPLE[s->people - 1].name : NULL;
    if (people) menu_add(m, LINE_GAME + slot, true, "%d: %s, turn %d, %s", slot + 1, people, s->turn, s->ended ? "ended" : world);
    else menu_add(m, LINE_GAME + slot, true, "%d: Turn %d, %s, %s", slot + 1, s->turn, world, s->ended ? "ended" : LEVELS[s->difficulty % 3]);
}

// The same game, on a line that would lose it. line: LINE_REPLACE or LINE_DELETE
static void add_loss(Menu *m, int line, const char *verb, int slot, const SlotInfo *s)
{
    if (s->people && s->people <= PEOPLES) menu_add(m, line + slot, true, "%s %d: %s, turn %d", verb, slot + 1, PEOPLE[s->people - 1].name, s->turn);
    else menu_add(m, line + slot, true, "%s %d: Turn %d, %s", verb, slot + 1, s->turn, PLAYED_ON[s->world % WORLDS]);
}

const Leader LEADERS[PEOPLES] = {
    [ASHFOLK] = {"Warchief", "Brenna"}, [TIDEWARDENS] = {"Captain", "Oru"}, [OAKHOLDERS] = {"Elder", "Elmsworth"},
    [STONEKIN] = {"Master", "Durn"}, [SUNFIELDERS] = {"Queen", "Maris"}, [FROSTMERE] = {"Lady", "Ysolde"},
    [REEDFOLK] = {"Mother", "Selu"}, [DUSKMARCH] = {"Marshal", "Corvin"},
    [LAMPWRIGHTS] = {"Keeper", "Ilan"}, [FARSTEPPE] = {"Rider", "Saiva"}, [BRASSHAVEN] = {"Maker", "Odile"}, [HIGHTERRACE] = {"Steward", "Liro"}};

int title_seat(const Title *t, int row)
{
    int line = row >= 0 && row < t->menu.count ? t->menu.lines[row].value : 0;
    return t->page == PAGE_SETUP && line >= LINE_PEOPLE && line < LINE_PEOPLE + MAX_PLAYERS ? line - LINE_PEOPLE : -1;
}

int title_shown(const Title *t)
{
    int seat = title_seat(t, t->menu.at);
    return t->people[seat < 0 ? 0 : seat];
}

#include "say.h"

// Two lines on what the chosen row does.
static void write_about(Title *t)
{
    static const char *WHERE[WORLDS][2] = {[WORLD_LAND] = {"Everyone shares one land.", "Everyone shares one land, with room to spread."},
                                           [WORLD_ISLANDS] = {"Each people has an island. Learn to sail.", "Big islands, far apart. Learn to sail."},
                                           [WORLD_CONTINENTS] = {"Two lands. Some rivals live over the sea.", "Two wide lands, with a sea between them."}};
    static const uint8_t GRACE[] = GRACE_TURNS;
    static const char *RIVALS[] = {"Rivals make many mistakes.", "Rivals make some mistakes.", "Rivals play their best."};
    Menu *m = &t->menu;
    int line = m->lines[m->at].value, seat = title_seat(t, m->at);
    memset(m->about, 0, sizeof m->about);
    if (seat >= 0) {
        bool rival = seat >= t->humans;
        SAY(m->about[0], rival ? "Who this rival is." : t->humans == 1 ? "Who you lead." : "Who player %d leads.", seat + 1);
        SAY(m->about[1], rival && t->people[seat] == ANYONE ? "You will find out when you meet." : "No two players lead the same people.");
        if (t->people[seat] < PEOPLES) for (int i = 0; i < 2; i++) {
            const TraitInfo *trait = &TRAIT[PEOPLE[t->people[seat]].traits[i]];
            SAY(m->about[i], "%s: %s.", trait->name, trait->good_at);
        }
        if (t->people[seat] < PEOPLES) {
            const OwnUnit *own = &OWN_UNIT[t->people[seat]];
            const OwnBuilding *hall = &OWN_BUILDING[t->people[seat]];
            SAY(m->about[2], "%s: %s.", own->info.name, own->better);
            SAY(m->about[3], "%s: %s.", hall->info.name, hall->better);
        }
    }
    switch (line) {
    case LINE_START:
        if (t->humans > 1) SAY(m->about[0], "%d people%s", t->humans, t->rivals ? ", with computer rivals." : ", and nobody else.");
        else if (t->rivals) SAY(m->about[0], "Lead the %s against %d rival%s.", PEOPLE[t->people[0]].name, t->rivals, t->rivals == 1 ? "" : "s");
        else SAY(m->about[0], "Lead the %s, with no rivals.", PEOPLE[t->people[0]].name);
        SAY(m->about[1], "%s", WHERE[t->world][t->size != 0]);
        break;
    case LINE_HUMANS:
        SAY(m->about[0], "How many people play, one after the other.");
        SAY(m->about[1], "Use a controller each, or pass one around.");
        break;
    case LINE_RIVALS:
        SAY(m->about[0], "Peoples that the computer plays.");
        SAY(m->about[1], "Up to four players in all.");
        break;
    case LINE_DIFFICULTY:
        SAY(m->about[0], "%s", RIVALS[t->difficulty]);
        SAY(m->about[1], "None attacks you before turn %d.", GRACE[t->difficulty]);
        break;
    case LINE_WORLD: SAY(m->about[0], "%s", WHERE[t->world][t->size != 0]); break;
    case LINE_MAP:
        SAY(m->about[0], "The same number always makes the same world.");
        SAY(m->about[1], "A picks another at random.");
        break;
    }
}

static void write_setup(Title *t)
{
    Menu *m = &t->menu;
    m->column = SETUP_VALUE;
    menu_add(m, LINE_START, true, "Start the game");
    menu_add(m, LINE_HUMANS, true, "Players\t%d", t->humans);
    if (t->rivals) menu_add(m, LINE_RIVALS, true, "Rivals\t%d", t->rivals);
    else menu_add(m, LINE_RIVALS, t->humans < MAX_PLAYERS, "Rivals\tNone");
    for (int p = 0; p < t->humans + t->rivals; p++) {
        const char *people = t->people[p] == ANYONE ? "Anyone" : PEOPLE[t->people[p]].name;
        if (p >= t->humans) menu_add(m, LINE_PEOPLE + p, true, "Rival %d\t%s", p - t->humans + 1, people);
        else if (t->humans == 1) menu_add(m, LINE_PEOPLE, true, "You lead\t%s", people);
        else menu_add(m, LINE_PEOPLE + p, true, "Player %d\t%s", p + 1, people);
    }
    menu_add(m, LINE_DIFFICULTY, t->rivals > 0, "Difficulty\t%s", LEVELS[t->difficulty]);
    menu_add(m, LINE_WORLD, true, "World\t%s", WORLD_NAMES[t->world][t->size != 0]);
    menu_add(m, LINE_MAP, true, "Map\t%lu", (unsigned long)t->map);
    menu_move(m, 0);
    write_about(t);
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
    if (t->page == PAGE_SETUP) {
        int line = menu_value(&t->menu);
        write_about(t);
        SAY(t->menu.foot, "%s  B:back", line == LINE_START ? "A:begin" : line == LINE_MAP ? "A:another  START:begin" : line < 0 ? "START:begin" : "A:change  START:begin");
    } else SAY(t->menu.foot, "%s", game ? "A:play  Z:delete" : "");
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
        int place = 0;
        while (WORLD_ORDER[place] != t->world) place++;
        int choice = (place * 2 + (t->size != 0) + by + WORLDS * 2) % (WORLDS * 2);
        t->world = WORLD_ORDER[choice / 2];
        t->size = choice % 2 ? MAP_LARGE : 0;
    }
    if (line == LINE_MAP && in.a) t->map = random % MAP_NUMBERS + 1;
    else if (line == LINE_MAP) t->map = (t->map + by + MAP_NUMBERS - 1) % MAP_NUMBERS + 1;
    write_menu(t);
    write_foot(t);
    return TITLE_WAITING;
}

GameSetup title_game(const Title *t)
{
    GameSetup s = {.seed = t->map, .players = t->humans + t->rivals, .difficulty = t->difficulty, .world = t->world, .humans = t->humans, .size = t->size};
    memcpy(s.people, t->people, sizeof s.people);
    return s;
}
