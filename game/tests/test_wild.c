// Raiders and their camps, and villages with gifts.
#include "world.h"
#include "../src/rules/wild.h"
#include "../src/view/land.h"
#include "../src/view/names.h"
#include "../src/view/player.h"

static Tile *tile(int x, int y) { return &g.tiles[y][x]; }
static int camp_at(int x, int y) { tile(x, y)->camp = 1; return put(U_ARCHER, WILD, x, y); }
static void wild_moves(void) { TurnWork w = {0}; while (wild_step(&g, &w.ready, &w.index)) {} }
static int raiders(void) { int n = 0; for (int i = 0; i < g.unit_count; i++) n += g.units[i].active && g.units[i].owner == WILD; return n; }
static int last_event(void) { return g.event_count ? g.events[g.event_count - 1].kind : -1; }

static void camps_and_villages_are_out_of_the_way(void)
{
    for (int map = 1; map <= 30; map++) {
        Point homes[4];
        int camps = 0, huts = 0;
        game_setup_world(&g, map, 4, 1, map % WORLDS);
        for (int i = 0; i < g.unit_count; i++) if (g.units[i].type == U_SCOUT) homes[g.units[i].owner] = g.units[i].at;
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
            const Tile *t = tile(x, y);
            if (t->camp || t->hut) CHECK(map_buildable(&g, x, y) && !t->good && !(t->camp && t->hut));
            if (t->camp) CHECK(unit_soldier_at(&g, (Point){x, y}) >= 0 && g.units[unit_soldier_at(&g, (Point){x, y})].owner == WILD);
            for (int p = 0; p < 4 && t->camp; p++) CHECK(abs(x - homes[p].x) > 6 || abs(y - homes[p].y) > 6);
            camps += t->camp;
            huts += t->hut;
        }
        CHECK_MSG(camps >= 2 && camps <= 8 && huts >= 5 && huts <= 20, "map %d: %d camps, %d villages", map, camps, huts);
    }
}

static void everyone_is_their_enemy(void)
{
    world();
    CHECK(at_war(&g, WILD, 0) && at_war(&g, 1, WILD) && !at_war(&g, WILD, WILD) && !at_war(&g, NOBODY, 0));
    camp_at(20, 20);
    int u = put(U_SWORDSMAN, 0, 21, 20);
    units_see(&g);
    CHECK(combat_can_attack(&g, u, (Point){20, 20}) && !strcmp(player_name(&g, WILD), "Raiders"));
}

static void camps_send_raiders_once_the_peace_is_over(void)
{
    world();
    g.difficulty = 1;
    camp_at(20, 20);
    for (g.turn = 1; g.turn < 30; g.turn++) wild_moves();
    CHECK(raiders() == 1);
    for (; g.turn < 30 + 3 * RAID_TURNS; g.turn++) wild_moves();
    CHECK_MSG(raiders() >= 3 && raiders() <= 5, "%d", raiders());
    for (; g.turn < 200; g.turn++) wild_moves();
    CHECK(raiders() <= WILD_LIMIT);
    CHECK(unit_soldier_at(&g, (Point){20, 20}) == 0);        // the guard stays
}

static void clearing_a_camp_pays(void)
{
    world();
    int guard = camp_at(20, 20), u = put(U_MUSKETEER, 0, 21, 20), gold = g.players[0].gold;
    CHECK(!unit_move(&g, u, -1, 0));
    unit_remove(&g, guard);
    CHECK(unit_move(&g, u, -1, 0) && !tile(20, 20)->camp && g.players[0].gold == gold + CAMP_GOLD && last_event() == EVENT_CAMP);
    for (; g.turn < 150; g.turn++) wild_moves();
    CHECK(raiders() == 0);
}

static void raiders_among_the_houses_burn_them(void)
{
    world();
    int c = settle_at(0, 24, 20);
    crowd(c, 8);
    Point house = {0, 0};
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (tile(x, y)->density && (x != 24 || y != 20)) house = (Point){x, y};
    CHECK(house.x > 0);
    put(U_WARRIOR, WILD, house.x, house.y);
    int people = g.cities[c].population, gold = g.players[0].gold;
    combat_burn(&g);
    CHECK(g.cities[c].population == people - 1 && g.players[0].gold == gold - PLUNDER_GOLD);
}

static void raiders_come_and_burn_but_never_keep_a_city(void)
{
    world();
    int c = settle_at(0, 24, 20);
    crowd(c, 8);
    put(U_WARRIOR, WILD, 14, 20);
    for (int i = 0; i < 12; i++) { units_refresh(&g); wild_moves(); }
    const Unit *u = &g.units[g.unit_count - 1];
    CHECK(!u->active || abs(u->at.x - 24) <= 4);
    int people = g.cities[c].population, gold = g.players[0].gold;
    CHECK_MSG(people < 8, "%d", people);                      // they came and did harm
    int brute = put(U_CAVALRY, WILD, 25, 21);
    g.cities[c].damage = 8;
    g.units[brute].at = (Point){25, 20};
    combat_attack(&g, brute, (Point){24, 20});
    CHECK(g.cities[c].owner == 0 && !g.units[brute].active && g.players[0].gold < gold && g.players[0].gold >= 0 && last_event() == EVENT_SACKED);
    CHECK(g.cities[c].population < people && g.cities[c].population >= 1);
}

static void a_village_gives_something_once(void)
{
    int kinds = 0;
    for (int i = 0; i < 40; i++) {
        world();
        g.rng = i * 77;
        g.players[0].science = 0;
        tile(21, 20)->hut = 1;
        int u = put(U_SCOUT, 0, 20, 20), gold = g.players[0].gold, units = g.unit_count, seen = 0, after = 0;
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) seen += tile(x, y)->seen & 1;
        CHECK(unit_move(&g, u, 1, 0) && !tile(21, 20)->hut && last_event() == EVENT_VILLAGE);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) after += tile(x, y)->seen & 1;
        int kind = g.events[g.event_count - 1].what;
        kinds |= 1 << kind;
        if (kind == GIFT_GOLD) CHECK(g.players[0].gold > gold);
        if (kind == GIFT_MAP) CHECK(after > seen + 40);
        if (kind == GIFT_IDEAS) CHECK(g.players[0].science > 0);
        if (kind == GIFT_SOLDIERS) CHECK(g.unit_count == units + 1 && g.units[units].owner == 0);
    }
    CHECK(kinds == (1 << GIFTS) - 1);
}

static void raiders_get_no_gifts_and_no_workers(void)
{
    world();
    tile(21, 20)->hut = 1;
    int u = put(U_WARRIOR, WILD, 20, 20), w = put(U_WORKER, 0, 22, 20);
    CHECK(unit_move(&g, u, 1, 0) && tile(21, 20)->hut);
    g.units[u].moves = 2;
    CHECK(unit_move(&g, u, 1, 0) && !g.units[w].active);
}

static void houses_go_around_them(void)
{
    world();
    int c = settle_at(0, 20, 20);
    tile(21, 20)->camp = 1;
    tile(19, 20)->hut = 1;
    CHECK(!city_can_build_at(&g, c, (Point){21, 20}) && !city_can_build_at(&g, c, (Point){19, 20}) && city_can_build_at(&g, c, (Point){20, 21}));
}

static void rivals_find_villages_and_clear_camps(void)
{
    int left = 0, standing = 0, before = 0, camps = 0;
    for (int map = 1; map <= 4; map++) {
        game_setup(&g, map, 4, 1);
        g.players[0].human = 0;
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) before += tile(x, y)->hut, camps += tile(x, y)->camp;
        while (g.turn < 120 && g.win_kind == WIN_NONE) game_end_turn(&g);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) left += tile(x, y)->hut, standing += tile(x, y)->camp;
    }
    CHECK_MSG(left * 5 < before && standing * 2 < camps, "villages %d of %d, camps %d of %d", left, before, standing, camps);
}

static void nobody_meets_or_beats_the_game_as_a_raider(void)
{
    world();
    put(U_WARRIOR, 0, 20, 20);
    int u = put(U_WARRIOR, WILD, 21, 20);
    g.event_count = 0;
    unit_look(&g, u);
    CHECK(g.event_count == 0);
    players_count_land(&g);
    players_check_alive(&g);
    CHECK(g.units[u].active);
}

static bool said(const Player *p, const char *words)
{
    for (int i = 0; i < p->news_count; i++) if (strstr(p->news[i], words)) return true;
    return false;
}

static void raiders_in_town_are_named(void)
{
    static Player p;
    char line[MENU_WIDTH + 2];
    world();
    int c = settle_at(0, 20, 20);
    crowd(c, 6);
    Point house = {-1, -1};
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (tile(x, y)->density && (x != 20 || y != 20)) house = (Point){x, y};
    CHECK(house.x >= 0);
    put(U_WARRIOR, WILD, house.x, house.y);
    units_see(&g);
    player_start(&p, &g);
    p.selected = -1;
    p.focus.cursor = house;
    player_info(&p, &g, line, sizeof line);
    CHECK_MSG(strstr(line, "Raiders: Warriors"), "%s", line);
    p.focus.cursor = (Point){20, 20};
    player_info(&p, &g, line, sizeof line);
    CHECK_MSG(strstr(line, city_name(&g, c)), "%s", line);
}

static void the_screens_tell(void)
{
    static Player p;
    TileCard c;
    char line[MENU_WIDTH + 2];
    world();
    tile(20, 20)->hut = tile(24, 24)->camp = 1;
    unit_reveal(&g, 0, (Point){22, 22}, 4);
    CHECK(land_card(&g, (Point){20, 20}, &c) && !strcmp(c.built, "Village"));
    CHECK(land_card(&g, (Point){24, 24}, &c) && !strcmp(c.built, "Raider camp"));
    player_start(&p, &g);
    p.selected = -1;
    p.focus.cursor = (Point){20, 20};
    player_info(&p, &g, line, sizeof line);
    CHECK_MSG(strstr(line, "gift"), "%s", line);
    p.focus.cursor = (Point){24, 24};
    player_info(&p, &g, line, sizeof line);
    CHECK_MSG(strstr(line, "gold"), "%s", line);
    for (int gift = 0; gift < GIFTS; gift++) {
        g.event_count = 0;
        event_add(&g, (Event){.kind = EVENT_VILLAGE, .who = 0, .other = NOBODY, .what = gift, .extra = 40});
        player_news(&p, &g);
        CHECK(said(&p, "illage"));
    }
    settle_at(0, 30, 30);
    g.event_count = 0;
    event_add(&g, (Event){.kind = EVENT_SACKED, .who = WILD, .other = 0, .what = 0, .extra = 30});
    event_add(&g, (Event){.kind = EVENT_CAMP, .who = 0, .other = NOBODY, .extra = 50});
    player_news(&p, &g);
    CHECK(said(&p, "30 gold") && said(&p, "camp"));
}

int main(void)
{
    RUN(camps_and_villages_are_out_of_the_way); RUN(everyone_is_their_enemy); RUN(camps_send_raiders_once_the_peace_is_over);
    RUN(clearing_a_camp_pays); RUN(raiders_among_the_houses_burn_them); RUN(raiders_come_and_burn_but_never_keep_a_city); RUN(a_village_gives_something_once);
    RUN(raiders_get_no_gifts_and_no_workers); RUN(houses_go_around_them); RUN(rivals_find_villages_and_clear_camps);
    RUN(nobody_meets_or_beats_the_game_as_a_raider); RUN(raiders_in_town_are_named); RUN(the_screens_tell);
    return FINISH();
}
