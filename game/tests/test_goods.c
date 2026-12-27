// Wheat, horses and iron.
#include "world.h"
#include "../src/view/land.h"
#include "../src/view/menu.h"
#include "../src/view/player.h"

static void goods_lie_on_land_that_suits_them(void)
{
    for (int map = 1; map <= 40; map++) {
        int count[GOODS] = {0};
        game_setup_world(&g, map, 4, 1, map & 1);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
            const Tile *t = &g.tiles[y][x];
            count[t->good]++;
            if (t->good == GOOD_WHEAT || t->good == GOOD_HORSES) CHECK(t->terrain == T_GRASS || t->terrain == T_PLAINS);
            if (t->good == GOOD_IRON) CHECK(t->terrain == T_HILLS || t->terrain == T_FOREST);
        }
        for (int i = 1; i < GOODS; i++) CHECK_MSG(count[i] >= 4 && count[i] <= 24, "map %d good %d: %d", map, i, count[i]);
    }
}

static void maps_stay_the_same_shape(void)
{
    static Tile first[MAP_MAX][MAP_MAX];
    map_generate(&g, 74);
    memcpy(first, g.tiles, sizeof first);
    uint32_t rng = g.rng;
    map_generate(&g, 74);
    CHECK(!memcmp(first, g.tiles, sizeof first) && g.rng == rng);
}

static void wheat_feeds_people(void)
{
    Tile t = {.terrain = T_GRASS}, w = {.terrain = T_GRASS, .good = GOOD_WHEAT}, i = {.terrain = T_HILLS, .good = GOOD_IRON};
    CHECK(tile_yield(&w).food == tile_yield(&t).food + 2 && tile_yield(&w).production == tile_yield(&t).production);
    t.terrain = T_HILLS;
    CHECK(tile_yield(&i).production == tile_yield(&t).production + 1);
}

static void a_good_is_held_by_working_it(void)
{
    world();
    int c = settle_at(0, 20, 20);
    g.tiles[20][22].good = GOOD_IRON;
    g.tiles[20][19].good = GOOD_HORSES;
    g.tiles[40][40].good = GOOD_WHEAT;
    crowd(c, 12);
    players_count_land(&g);
    CHECK(player_holds(&g, 0, GOOD_IRON) && player_holds(&g, 0, GOOD_HORSES) && !player_holds(&g, 0, GOOD_WHEAT) && !player_holds(&g, 1, GOOD_IRON));
}

static void or_by_a_fort_with_a_soldier_in_it(void)
{
    world();
    settle_at(0, 20, 20);
    g.tiles[30][30].good = GOOD_IRON;
    int u = put(U_WARRIOR, 0, 30, 30);
    players_count_land(&g);
    CHECK(!player_holds(&g, 0, GOOD_IRON));
    g.tiles[30][30].fort = 1;
    players_count_land(&g);
    CHECK(player_holds(&g, 0, GOOD_IRON));
    unit_remove(&g, u);
    players_count_land(&g);
    CHECK(!player_holds(&g, 0, GOOD_IRON));
}

static void they_make_soldiers_cheaper(void)
{
    world();
    int c = settle_at(0, 20, 20);
    g.players[0].techs = ~0u;
    int rider = city_item_cost(&g, c, ITEM_UNIT(U_KNIGHT)), foot = city_item_cost(&g, c, ITEM_UNIT(U_MUSKETEER)), house = city_item_cost(&g, c, ITEM_BUILDING(B_TEMPLE));
    CHECK(rider == UNITS[U_KNIGHT].cost && foot == UNITS[U_MUSKETEER].cost);
    g.players[0].goods = 1 << GOOD_HORSES;
    CHECK(city_item_cost(&g, c, ITEM_UNIT(U_KNIGHT)) == rider * (100 - GOODS_SAVE) / 100 && city_item_cost(&g, c, ITEM_UNIT(U_MUSKETEER)) == foot);
    g.players[0].goods = 1 << GOOD_IRON;
    CHECK(city_item_cost(&g, c, ITEM_UNIT(U_KNIGHT)) == rider && city_item_cost(&g, c, ITEM_UNIT(U_MUSKETEER)) == foot * (100 - GOODS_SAVE) / 100);
    CHECK(city_item_cost(&g, c, ITEM_BUILDING(B_TEMPLE)) == house && city_item_cost(&g, c, ITEM_UNIT(U_WARRIOR)) == UNITS[U_WARRIOR].cost);
    city_set_item(&g, c, ITEM_UNIT(U_MUSKETEER));
    int with = city_buy_cost(&g, c);
    g.players[0].goods = 0;
    CHECK(with < city_buy_cost(&g, c));
}

static void the_screens_tell(void)
{
    TileCard c;
    static Player p;
    char line[MENU_WIDTH + 2];
    world();
    settle_at(0, 20, 20);
    g.tiles[24][30] = (Tile){.terrain = T_HILLS, .good = GOOD_IRON, .river = 1, .city = NO_CITY, .seen = 1};
    CHECK(land_card(&g, (Point){30, 24}, &c) && !strcmp(c.name, "Hills, river, iron"));
    Menu m = {0};
    g.players[0].goods = 1 << GOOD_WHEAT | 1 << GOOD_IRON;
    menu_cities(&m, &g);
    CHECK_MSG(!strcmp(m.info[0], "You have wheat, iron."), "%s", m.info[0]);
    player_start(&p, &g);
    p.selected = -1;
    p.focus.cursor = (Point){30, 24};
    for (int good = GOOD_WHEAT; good < GOODS; good++) {
        g.tiles[24][30].good = good;
        player_info(&p, &g, line, sizeof line);
        CHECK_MSG(strlen(line) <= MENU_WIDTH && strstr(line, good == GOOD_WHEAT ? "food" : "cheaper"), "%s", line);
    }
}

int main(void)
{
    RUN(goods_lie_on_land_that_suits_them); RUN(maps_stay_the_same_shape); RUN(wheat_feeds_people);
    RUN(a_good_is_held_by_working_it); RUN(or_by_a_fort_with_a_soldier_in_it); RUN(they_make_soldiers_cheaper); RUN(the_screens_tell);
    return FINISH();
}
