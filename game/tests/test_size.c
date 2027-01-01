// Maps of two sizes.
#include "../src/view/help.h"
#include "world.h"
#include "../src/view/slots.h"
#include "../src/view/title.h"

static Game copy;
static uint8_t memory[32768];
static void mem_read(void *to, uint32_t at, uint32_t bytes) { memcpy(to, memory + at, bytes); }
static void mem_write(const void *from, uint32_t at, uint32_t bytes) { memcpy(memory + at, from, bytes); }

static void begin(Game *to, int seed, int world, int size)
{
    game_setup_with(to, &(GameSetup){seed, 4, 1, world, {ANYONE, ANYONE, ANYONE, ANYONE}, 1, size});
}

static void large_maps_are_as_good(void)
{
    for (int seed = 1; seed <= 60; seed++) {
        begin(&g, seed, seed % WORLDS, MAP_LARGE);
        CHECK(map_size == MAP_LARGE);
        int land = 0, outer = 0, rivers = 0;
        Point homes[4];
        for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) {
            const Tile *t = &g.tiles[y][x];
            bool dry = t->terrain != T_OCEAN;
            land += dry;
            rivers += t->river;
            outer += dry && (x < 8 || y < 8 || x >= map_size - 8 || y >= map_size - 8);
            if (x < 2 || y < 2 || x >= map_size - 2 || y >= map_size - 2) CHECK(!dry);
        }
        CHECK_MSG(land * 100 / (map_size * map_size) >= 30 && outer > 20 && rivers > 10, "map %d: %d land, %d of it far out, %d river", seed, land, outer, rivers);
        for (int i = 0; i < g.unit_count; i++) if (g.units[i].type == U_SCOUT) homes[g.units[i].owner] = g.units[i].at;
        for (int a = 0; a < 4; a++) for (int b = 0; b < a; b++) {
            int dx = abs(homes[a].x - homes[b].x), dy = abs(homes[a].y - homes[b].y);
            CHECK_MSG((dx > dy ? dx : dy) >= 12, "map %d: %d and %d start %d apart", seed, a, b, dx > dy ? dx : dy);
        }
    }
}

static void a_usual_map_stays_inside_its_size(void)
{
    begin(&g, 5, WORLD_LAND, MAP_LARGE);
    begin(&g, 5, WORLD_LAND, 0);
    CHECK(map_size == MAP_SIZE && !map_inside(MAP_SIZE, 3));
    g.players[0].human = 0;
    while (g.turn < 60) game_end_turn(&g);
    static const Tile NOTHING;
    for (int y = 0; y < MAP_MAX; y++) for (int x = 0; x < MAP_MAX; x++) if (!map_inside(x, y)) CHECK(!memcmp(&g.tiles[y][x], &NOTHING, sizeof NOTHING));
}

static void saves_bring_their_size_back(void)
{
    static Slots s;
    memset(memory, 0, sizeof memory);
    slots_open(&s, (SaveMemory){mem_read, mem_write}, &copy);
    for (int size = 0; size <= MAP_LARGE; size += MAP_LARGE) {
        begin(&g, 9, WORLD_LAND, size);
        g.players[0].human = 0;
        while (g.turn < 90 && !g.win_kind) game_end_turn(&g);
        CHECK(slots_write(&s, size ? 1 : 0, &g));
        CHECK(slots_read(&s, size ? 1 : 0, &copy) && !memcmp(copy.tiles, g.tiles, sizeof g.tiles) && copy.size == size);
    }
    slots_open(&s, (SaveMemory){mem_read, mem_write}, &copy);
    CHECK(slots_read(&s, 0, &copy) && map_size == MAP_SIZE);
    CHECK(slots_read(&s, 1, &copy) && map_size == MAP_LARGE);
    CHECK(slots_info(&s, 1).size == MAP_LARGE && slots_info(&s, 0).size == 0);
    game_end_turn(&copy);
}

static void ways_lead_all_across(void)
{
    static PathField field;
    begin(&g, 1, WORLD_LAND, MAP_LARGE);
    for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) g.tiles[y][x] = (Tile){.terrain = T_GRASS, .city = NO_CITY};
    path_field(&g, 0, &(Point){62, 62}, 1, 120, field);
    CHECK_MSG(field[1][1] == 61 * PATH_MOVE, "%d", field[1][1]);
}

static void rivals_fill_a_large_land(void)
{
    int cities = 0;
    for (int seed = 1; seed <= 3; seed++) {
        begin(&g, seed, WORLD_LAND, MAP_LARGE);
        g.difficulty = 2;
        g.players[0].human = 0;
        while (g.turn < 100 && !g.win_kind) game_end_turn(&g);
        cities += g.city_count;
    }
    CHECK_MSG(cities >= 3 * 24, "%d", cities);
}

static int row_with(const Title *t, const char *words)
{
    for (int i = 0; i < t->menu.count; i++) if (strstr(t->menu.lines[i].text, words)) return i;
    return -1;
}

static void it_is_chosen_before_the_game(void)
{
    static Title t;
    static const SlotInfo NONE[SLOTS];
    title_start(&t, NONE, -1, 7);
    title_open(&t, PAGE_SETUP);
    static const struct { const char *words; int world; } TYPES[] = {{"Map type\tOne land", WORLD_LAND}, {"Map type\tContinents", WORLD_CONTINENTS}, {"Map type\tIslands", WORLD_ISLANDS}};
    for (int i = 0; i < 4; i++) {
        t.menu.at = row_with(&t, "Map type");
        CHECK(title_game(&t).world == TYPES[i % 3].world && row_with(&t, TYPES[i % 3].words) >= 0);
        // The size is a choice of its own, and neither changes the other.
        CHECK(title_game(&t).size == (i % 2 ? MAP_LARGE : 0) && row_with(&t, i % 2 ? "Map size\tLarge" : "Map size\tStandard") >= 0);
        title_update(&t, (Input){.a = true}, 0, 0.1f);
        t.menu.at = row_with(&t, "Map size");
        title_update(&t, (Input){.a = true}, 0, 0.1f);
        CHECK(title_game(&t).world == TYPES[(i + 1) % 3].world);
    }
}

static void help_tells_what_wins_here(void)
{
    static Menu m;
    char words[24];
    for (int kind = 0; kind < 2 * WORLDS; kind++) {
        begin(&g, 3, kind % WORLDS, kind >= WORLDS ? MAP_LARGE : 0);
        menu_help(&m);
        CHECK(m.count == HELP_TOPICS && m.count <= MENU_ROWS);
        snprintf(words, sizeof words, "Dominion: %d%%", players_dominion(&g));
        bool said = false, raiders = false;
        for (int topic = 0; topic < HELP_TOPICS; topic++) {
            HelpPage page;
            help_page(&page, &g, topic);
            CHECK_MSG(page.count && !page.cut && page.title[0] && strlen(m.lines[topic].text) <= 11, "%s", page.title);
            for (int i = 0; i < page.count; i++) said |= topic == HELP_WINNING && strstr(page.lines[i], words), raiders |= strstr(page.lines[i], "Raiders") != NULL;
        }
        CHECK_MSG(said && raiders, "%s", words);
    }
}

static void the_game_menu_says_so(void)
{
    static Menu m;
    begin(&g, 3, WORLD_ISLANDS, MAP_LARGE);
    menu_game(&m, &g);
    CHECK_MSG(strstr(m.info[0], "Large islands"), "%s", m.info[0]);
    begin(&g, 99999, WORLD_LAND, MAP_LARGE);
    g.turn = 199;
    menu_game(&m, &g);
    CHECK_MSG(strstr(m.info[0], "Large land") && strlen(m.info[0]) <= MENU_WIDTH, "%s", m.info[0]);
}

int main(void)
{
    RUN(large_maps_are_as_good); RUN(a_usual_map_stays_inside_its_size); RUN(saves_bring_their_size_back);
    RUN(ways_lead_all_across); RUN(rivals_fill_a_large_land); RUN(it_is_chosen_before_the_game); RUN(the_game_menu_says_so); RUN(help_tells_what_wins_here);
    return FINISH();
}
