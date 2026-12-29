// The title, saves, and moving pictures.
#include "check.h"

#include <string.h>
#include "../src/rules/game.h"
#include "../src/rules/rules.h"
#include "../src/view/motion.h"
#include "old_save.h"
#include "../src/view/title.h"

static Game g;
static Motion m;

// A loaded game must go on exactly as the original would have.
static void a_saved_game_goes_on_the_same(void)
{
    static Game copy;
    game_setup(&g, 9, 4, 1);
    for (int i = 0; i < 60; i++) game_end_turn(&g);
    memset(&copy, 0, sizeof copy);
    memcpy(&copy, &g, offsetof(Game, changes));
    for (int i = 0; i < 20; i++) { game_end_turn(&g); game_end_turn(&copy); }
    CHECK(memcmp(&g, &copy, offsetof(Game, changes)) == 0);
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
    title_update(&t, (Input){0}, 0, 1);                             // lets go of the stick
    return title_update(&t, in, 1234, 0.2f);
}

static int people_on(const char *line)
{
    int row = row_with(line);
    for (int i = 0; row >= 0 && i < PEOPLES; i++) if (strstr(t.menu.lines[row].text, PEOPLE[i].name)) return i;
    return ANYONE;
}

static void title_sets_up_a_game(void)
{
    title_start(&t, TWO, 2, 7);
    CHECK(row_with("Rivals") < 0);
    CHECK(press("New game", (Input){.a = true}) == TITLE_WAITING && row_with("Start") == t.menu.at && row_with("1:") < 0);
    press("Rivals", (Input){.dir = {-1, 0}});
    CHECK(t.rivals == 2);
    press("Map", (Input){.a = true});
    CHECK(t.map == 1235);
    press("Difficulty", (Input){.a = true});
    CHECK(press("Start", (Input){.a = true}) == TITLE_NEW && t.slot == 1);
    GameSetup s = title_game(&t);
    CHECK(s.players == 3 && s.seed == 1235 && s.difficulty == 2 && s.world == WORLD_LAND && s.people[0] < PEOPLES && s.people[1] == ANYONE);
}

static void the_setup_can_be_left(void)
{
    title_start(&t, TWO, 2, 7);
    press("New game", (Input){.a = true});
    CHECK(title_update(&t, (Input){.b = true}, 0, 0.1f) == TITLE_WAITING && row_with("3: Turn 117") == t.menu.at);
    title_start(&t, NONE, -1, 7);                                   // nothing saved: the title, with one thing to do
    CHECK(t.page == PAGE_GAMES && t.menu.count == 1 && row_with("New game") == t.menu.at);
    CHECK(title_update(&t, (Input){.start = true}, 0, 0.1f) == TITLE_WAITING && row_with("Start") == t.menu.at);
    CHECK(title_update(&t, (Input){.b = true}, 0, 0.1f) == TITLE_WAITING && t.page == PAGE_GAMES);
    title_open(&t, PAGE_SETUP);
    press("Map", (Input){0});
    CHECK(title_update(&t, (Input){.start = true}, 0, 0.1f) == TITLE_NEW && t.slot == 0 && t.map == 7);
}

static void peoples_can_be_chosen(void)
{
    title_start(&t, NONE, -1, 7);
    title_open(&t, PAGE_SETUP);
    int first = people_on("You lead");
    CHECK(first < PEOPLES && t.menu.at == row_with("Start") && title_shown(&t) == first);
    press("You lead", (Input){.a = true});
    int mine = people_on("You lead");
    CHECK(mine == (first + 1) % PEOPLES && title_shown(&t) == mine);
    // Rivals are anyone until chosen, and nobody is chosen twice.
    int seen = 0;
    CHECK(people_on("Rival 1") == ANYONE);
    for (int i = 0; i < PEOPLES; i++) {
        seen |= people_on("Rival 1") == ANYONE ? 0 : 1 << people_on("Rival 1");
        press("Rival 1", (Input){.a = true});
        CHECK(people_on("Rival 1") != mine);
    }
    CHECK(seen == ((1 << PEOPLES) - 1 - (1 << mine)) && people_on("Rival 1") == ANYONE);
    press("Rival 1", (Input){.a = true});
    int rival = people_on("Rival 1");
    CHECK(title_shown(&t) == rival);                                // shows what the chosen line is good at
    for (int i = 0; i < PEOPLES; i++) { press("You lead", (Input){.a = true}); CHECK(people_on("You lead") != rival && people_on("You lead") < PEOPLES); }
    CHECK(title_game(&t).people[1] == rival && title_game(&t).people[2] == ANYONE);
    CHECK(row_with("Rival 3") >= 0 && row_with("Rival 4") < 0);
    press("Rivals", (Input){.a = true});
    CHECK(t.rivals == 0 && row_with("Rival 1") < 0);
    press("Rivals", (Input){.a = true});
    CHECK(t.rivals == 1 && row_with("Rival 1") >= 0 && row_with("Rival 2") < 0);
}

// Up to four seats, people first; everyone has their own people.
static void friends_can_join(void)
{
    title_start(&t, NONE, -1, 7);
    title_open(&t, PAGE_SETUP);
    CHECK(title_game(&t).humans == 1 && title_game(&t).players == 4);
    press("Rival 1", (Input){.a = true});
    press("Players", (Input){.a = true});
    CHECK(t.humans == 2 && t.rivals == 2 && row_with("You lead") < 0 && row_with("Player 1") >= 0 && row_with("Player 2") >= 0 && row_with("Player 3") < 0);
    CHECK(row_with("Rival 1") > row_with("Player 2") && row_with("Rival 3") < 0);
    CHECK(people_on("Player 1") < PEOPLES && people_on("Player 2") < PEOPLES && people_on("Player 1") != people_on("Player 2"));
    for (int i = 0; i < PEOPLES; i++) { press("Player 2", (Input){.a = true}); CHECK(people_on("Player 2") < PEOPLES && people_on("Player 2") != people_on("Player 1")); }
    press("Players", (Input){.a = true});
    press("Players", (Input){.a = true});
    CHECK(t.humans == 4 && t.rivals == 0 && row_with("Player 4") >= 0 && row_with("Rivals") >= 0);
    int seen = 0;
    GameSetup s = title_game(&t);
    for (int p = 0; p < 4; p++) seen |= 1 << s.people[p];
    CHECK(s.humans == 4 && s.players == 4 && __builtin_popcount(seen) == 4 && seen < 1 << PEOPLES);
    press("Rivals", (Input){.a = true});
    CHECK(t.rivals == 0);                                           // no seat left
    press("Players", (Input){.a = true});
    CHECK(t.humans == 1 && row_with("You lead") >= 0);
    press("Players", (Input){.dir = {1, 0}});
    CHECK(press("Rivals", (Input){.a = true}) == TITLE_WAITING && t.rivals == 1 && people_on("Rival 1") == ANYONE);
    press("Rivals", (Input){.dir = {-1, 0}});
    press("Rivals", (Input){.dir = {-1, 0}});
    CHECK(t.rivals == 2);                                           // around, as far as there are seats
}

// Every line fits the panel, and the panel fits the screen.
static void the_title_fits(void)
{
    title_start(&t, NONE, -1, MAP_NUMBERS);
    title_open(&t, PAGE_SETUP);
    for (int i = 0; i < 600; i++) {
        CHECK(t.menu.count <= MENU_ROWS);
        for (int k = 0; k < t.menu.count; k++) {
            const char *text = t.menu.lines[k].text, *value = strchr(text, '\t');
            CHECK_MSG(value ? value - text < SETUP_VALUE && strlen(value + 1) <= SETUP_ROOM : strlen(text) <= SETUP_VALUE + SETUP_ROOM, "%s", text);
        }
        CHECK_MSG(t.menu.about[0][0] && strlen(t.menu.about[0]) <= MENU_WIDTH && strlen(t.menu.about[1]) <= MENU_WIDTH, "%s / %s", t.menu.about[0], t.menu.about[1]);
        CHECK(strstr(t.menu.foot, "B:back"));
        CHECK(t.humans >= 1 && t.humans + t.rivals <= MAX_PLAYERS);
        title_update(&t, i % 7 ? (Input){.dir = {1, 0}} : (Input){.dir = {0, 1}}, i, 1);
        title_update(&t, (Input){0}, i, 1);
    }
}

static void a_saved_game_can_be_deleted(void)
{
    title_start(&t, TWO, 2, 7);
    CHECK(strstr(t.menu.foot, "Z:delete") && title_update(&t, (Input){.z = true}, 0, 0.1f) == TITLE_WAITING);
    CHECK(t.page == PAGE_DELETE && t.menu.count == 2 && row_with("Keep") == 0 && t.menu.at == 0 && row_with("Delete 3: Turn 117") == 1);
    for (int i = 0; i < t.menu.count; i++) CHECK(strlen(t.menu.lines[i].text) <= TITLE_WIDTH);
    CHECK(title_update(&t, (Input){.z = true}, 0, 0.1f) == TITLE_WAITING && t.page == PAGE_DELETE);          // a second press does nothing
    CHECK(title_update(&t, (Input){.a = true}, 0, 0.1f) == TITLE_WAITING && t.page == PAGE_GAMES && row_with("3: Turn 117") == t.menu.at);
    title_update(&t, (Input){.z = true}, 0, 0.1f);
    CHECK(title_update(&t, (Input){.b = true}, 0, 0.1f) == TITLE_WAITING && t.page == PAGE_GAMES);
    CHECK(press("1:", (Input){.z = true}) == TITLE_WAITING && t.page == PAGE_DELETE);
    CHECK(press("Delete 1:", (Input){.start = true}) == TITLE_WAITING && t.page == PAGE_DELETE);             // only A deletes
    CHECK(press("Delete 1:", (Input){.a = true}) == TITLE_DELETE && t.slot == 0);
    SlotInfo left[SLOTS] = {[2] = TWO[2]};
    t.humans = 2;
    title_saves(&t, left, 2);
    CHECK(t.page == PAGE_GAMES && row_with("1:") < 0 && row_with("3:") == t.menu.at && t.humans == 2);       // the setup is kept
    CHECK(press("New game", (Input){.z = true}) == TITLE_WAITING && t.page == PAGE_GAMES && !t.menu.foot[0]);
    title_saves(&t, NONE, -1);
    CHECK(t.menu.count == 1 && row_with("New game") == 0);
    title_update(&t, (Input){.z = true}, 0, 0.1f);
    CHECK(t.page == PAGE_GAMES);
}

static void title_lists_the_saved_games(void)
{
    title_start(&t, TWO, 2, 7);
    CHECK(row_with("1: Turn 7, one land, Gentle") == 0 && row_with("3: Turn 117, islands, Hard") == 1 && row_with("2:") < 0);
    CHECK(title_update(&t, (Input){.a = true}, 0, 0.1f) == TITLE_CONTINUE && t.slot == 2);      // starts on the newest
    title_start(&t, TWO, 2, 7);
    CHECK(press("1:", (Input){.start = true}) == TITLE_CONTINUE && t.slot == 0);
    SlotInfo named[SLOTS] = {{.used = 1, .turn = 200, .ended = 1, .people = 1 + TIDEWARDENS}, {.used = 1, .turn = 117, .people = 1 + TIDEWARDENS}, {.used = 1, .turn = 200, .ended = 1}};
    title_start(&t, named, 0, 7);
    CHECK(row_with("1: Tidewardens, turn 200, ended") == 0 && row_with("2: Tidewardens, turn 117, one land") == 1 && row_with("3: Turn 200, one land, ended") == 2);
    for (int i = 0; i < t.menu.count; i++) CHECK(strlen(t.menu.lines[i].text) <= TITLE_WIDTH);
}

// Two layouts from before there were slots.
static void older_saves_still_open(void)
{
    static Game old, back;
    game_setup(&old, 9, 4, 1);
    for (int i = 0; i < 20; i++) game_end_turn(&old);
    CHECK(old.unit_count > 8);
    memset(old.changes, 0, sizeof old - offsetof(Game, changes));
    before_all_that(&old);
    for (int version = 2; version <= 3; version++) {
        memset(&back, 0, sizeof back);
        SaveHeader h = old_save(&old, version, (uint8_t *)&back), bad = h;
        bad.sum++;
        CHECK(!save_open(&bad, &back));                              // damaged
        CHECK(save_open(&h, &back) && !memcmp(&back, &old, offsetof(Game, units)) && !memcmp(back.units, old.units, sizeof old.units));
    }
}

static void a_saved_game_is_not_replaced_by_accident(void)
{
    title_start(&t, FULL, 1, 7);
    press("New game", (Input){.start = true});
    CHECK(title_update(&t, (Input){.start = true}, 0, 0.1f) == TITLE_WAITING);
    CHECK(row_with("Keep") == 0 && t.menu.at == 0 && row_with("Start") < 0);
    for (int i = 0; i < t.menu.count; i++) CHECK(strlen(t.menu.lines[i].text) <= TITLE_WIDTH);
    CHECK(title_update(&t, (Input){.start = true}, 0, 0.1f) == TITLE_WAITING);
    CHECK(title_update(&t, (Input){.a = true}, 0, 0.1f) == TITLE_WAITING && row_with("New game") >= 0 && t.menu.at == 1);
    press("New game", (Input){.a = true});
    press("Start", (Input){.a = true});
    CHECK(title_update(&t, (Input){.b = true}, 0, 0.1f) == TITLE_WAITING && row_with("Start") >= 0);     // back to the setup
    press("Start", (Input){.a = true});
    CHECK(press("Replace 3: Turn 117", (Input){.a = true}) == TITLE_NEW && t.slot == 2);
}

static void the_world_can_be_islands(void)
{
    title_start(&t, NONE, -1, 7);
    title_open(&t, PAGE_SETUP);
    CHECK(t.world == WORLD_LAND);
    press("World", (Input){.a = true});
    press("World", (Input){.a = true});                      // past the large land
    CHECK(t.world == WORLD_CONTINENTS && row_with("Continents") >= 0);
    press("World", (Input){.a = true});
    press("World", (Input){.a = true});
    CHECK(t.world == WORLD_ISLANDS && row_with("Islands") >= 0);
}

int main(void)
{
    RUN(the_world_can_be_islands);
    RUN(older_saves_still_open); RUN(a_saved_game_is_not_replaced_by_accident);
    RUN(a_saved_game_goes_on_the_same); RUN(units_slide_and_jumps_snap);
    RUN(only_visible_fights_show); RUN(title_sets_up_a_game);
    RUN(a_saved_game_can_be_deleted); RUN(title_lists_the_saved_games); RUN(the_setup_can_be_left); RUN(peoples_can_be_chosen); RUN(friends_can_join); RUN(the_title_fits);
    return FINISH();
}
