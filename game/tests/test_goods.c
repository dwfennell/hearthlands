// Wheat, horses and iron, and what only later ideas show. Prizes for the first to have an idea.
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
            if (t->late) count[GOOD_LATE + t->late - 1]++;
            CHECK(!t->good || !t->late);
            if (t->good == GOOD_WHEAT || t->good == GOOD_HORSES) CHECK(t->terrain == T_GRASS || t->terrain == T_PLAINS);
            if (t->good == GOOD_IRON) CHECK(t->terrain == T_HILLS || t->terrain == T_FOREST);
        }
        for (int i = 1; i < GOODS; i++) CHECK_MSG(count[i] >= (i < GOOD_LATE ? 4 : 2) && count[i] <= 24, "map %d good %d: %d", map, i, count[i]);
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
    CHECK(tile_yield(&g, 0, &w).food == tile_yield(&g, 0, &t).food + 2 && tile_yield(&g, 0, &w).production == tile_yield(&g, 0, &t).production);
    t.terrain = T_HILLS;
    CHECK(tile_yield(&g, 0, &i).production == tile_yield(&g, 0, &t).production + 1);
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
    g.players[0].goods = 1 << GOOD_SALTPETER;
    CHECK(city_item_cost(&g, c, ITEM_UNIT(U_KNIGHT)) == rider && city_item_cost(&g, c, ITEM_UNIT(U_MUSKETEER)) == foot * (100 - GOODS_SAVE) / 100);
    CHECK(city_item_cost(&g, c, ITEM_BUILDING(B_TEMPLE)) == house && city_item_cost(&g, c, ITEM_UNIT(U_WARRIOR)) == UNITS[U_WARRIOR].cost);
    g.players[0].techs &= ~(1u << K_RIFLING);              // or nobody makes musketeers any more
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
    CHECK_MSG(!strcmp(m.info[0], "Have wheat, iron"), "%s", m.info[0]);
    player_start(&p, &g);
    p.selected = -1;
    p.focus.cursor = (Point){30, 24};
    g.players[0].techs = ~0u;
    for (int good = GOOD_WHEAT; good < GOODS; good++) {
        g.tiles[24][30].good = good < GOOD_LATE ? good : GOOD_NONE;
        g.tiles[24][30].late = good < GOOD_LATE ? 0 : good - GOOD_LATE + 1;
        player_info(&p, &g, line, sizeof line);
        CHECK_MSG(strlen(line) <= MENU_WIDTH && strstr(line, good == GOOD_WHEAT ? "food" : "cheaper"), "%s", line);
    }
}

// Coal is in the land from the start, but does nothing for those who do not know it.
static void later_ones_wait_for_the_idea(void)
{
    world();
    int c = settle_at(0, 20, 20);
    g.tiles[20][22] = (Tile){.terrain = T_HILLS, .late = 1 + GOOD_COAL - GOOD_LATE, .city = NO_CITY, .seen = 1};
    Tile bare = {.terrain = T_HILLS};
    crowd(c, 12);
    players_count_land(&g);
    TileCard card;
    CHECK(good_seen(&g, 0, &g.tiles[20][22]) == GOOD_NONE && !player_holds(&g, 0, GOOD_COAL));
    CHECK(tile_yield(&g, 0, &g.tiles[20][22]).production == tile_yield(&g, 0, &bare).production);
    CHECK(land_card(&g, (Point){22, 20}, &card) && !strstr(card.name, "coal"));
    int cost = city_item_cost(&g, c, ITEM_BUILDING(B_FACTORY));
    g.players[0].techs |= 1u << K_STEAM;
    city_assign_workers(&g);
    players_count_land(&g);
    CHECK(good_seen(&g, 0, &g.tiles[20][22]) == GOOD_COAL && good_seen(&g, 1, &g.tiles[20][22]) == GOOD_NONE && player_holds(&g, 0, GOOD_COAL));
    CHECK(tile_yield(&g, 0, &g.tiles[20][22]).production == tile_yield(&g, 0, &bare).production + 3);
    CHECK(land_card(&g, (Point){22, 20}, &card) && strstr(card.name, "coal"));
    CHECK(city_item_cost(&g, c, ITEM_BUILDING(B_FACTORY)) == cost * (100 - GOODS_SAVE) / 100);
}

static void ideas_improve_the_land(void)
{
    world();
    Tile farm = {.terrain = T_GRASS, .improved = 1}, mine = {.terrain = T_HILLS, .improved = 1}, post = {.terrain = T_GRASS, .improved = 1, .post = 1}, bare = {.terrain = T_GRASS};
    Yield f = tile_yield(&g, 0, &farm), m = tile_yield(&g, 0, &mine), t = tile_yield(&g, 0, &post), b = tile_yield(&g, 0, &bare);
    g.players[0].techs = 1u << K_ENGINEERING | 1u << K_AGRICULTURE | 1u << K_PRINTING;
    CHECK(tile_yield(&g, 0, &farm).food == f.food + AGRICULTURE_MORE && tile_yield(&g, 0, &farm).production == f.production);
    CHECK(tile_yield(&g, 0, &mine).production == m.production + ENGINEERING_MORE && tile_yield(&g, 0, &mine).food == m.food);
    CHECK(tile_yield(&g, 0, &post).trade == t.trade + PRINTING_MORE && tile_yield(&g, 0, &post).food == t.food);
    CHECK(tile_yield(&g, 0, &bare).food == b.food && tile_yield(&g, 1, &farm).food == f.food);
}

static void study(int player, int tech)
{
    g.players[player].researching = tech;
    g.players[player].science = tech_cost(&g, tech);
    player_take_turn(&g, player);
    CHECK(tech_known(&g, player, tech));
}

static int count_units(int player, int type)
{
    int n = 0;
    for (int i = 0; i < g.unit_count; i++) n += g.units[i].active && g.units[i].owner == player && g.units[i].type == type;
    return n;
}

static void the_first_to_learn_gets_a_prize(void)
{
    world();
    settle_at(0, 20, 20);
    settle_at(1, 40, 40);
    CHECK(tech_prize(&g, K_CHIVALRY).kind == PRIZE_UNIT && !tech_prize(&g, K_POTTERY).kind);
    study(0, K_CHIVALRY);
    CHECK(count_units(0, U_KNIGHT) == 1 && !tech_prize(&g, K_CHIVALRY).kind);
    study(1, K_CHIVALRY);
    CHECK(count_units(1, U_KNIGHT) == 0);
    int first = g.players[0].gold, second = g.players[1].gold;
    study(1, K_STEAM);
    study(0, K_STEAM);
    CHECK(g.players[1].gold - second >= tech_prize(&(Game){0}, K_STEAM).amount && g.players[0].gold - first < 100);
}

static void a_prize_caravan_comes_from_the_capital(void)
{
    world();
    int c = settle_at(0, 20, 20);
    study(0, K_ENGINEERING);
    CHECK(count_units(0, U_CARAVAN) == 1);
    for (int i = 0; i < g.unit_count; i++) if (g.units[i].active && g.units[i].type == U_CARAVAN) CHECK(g.units[i].home == 1 + c);
}

static void a_city_offers_everything_once(void)
{
    world();
    int c = settle_at(0, 20, 20), seen[ITEM_COUNT] = {0}, last = 0;
    g.players[0].techs = g.players[0].late_techs = ~0u;
    Menu m;
    menu_city(&m, &g, c);
    for (int i = 0; i < m.count; i++) seen[m.lines[i].value]++, last = m.lines[i].value;
    for (int item = 1; item < ITEM_COUNT; item++) CHECK_MSG(seen[item] == (city_can_make(&g, c, item) || city_lacks(&g, c, item)), "item %d: %d", item, seen[item]);
    CHECK(last == ITEM_WEALTH);
}

// Saves have these numbers, so they may never change.
static void old_orders_keep_their_numbers(void)
{
    CHECK(ITEM_BUILDING(B_EXHIBITION) == 43 && ITEM_WEALTH == 44 && ITEM_WONDER(0) == 45 && ITEM_WONDER(W_ARMORY) == 59);
    for (int b = 0; b < BUILDING_TYPES; b++) CHECK(ITEM_IS_BUILDING(ITEM_BUILDING(b)) && BUILDING_OF(ITEM_BUILDING(b)) == b && !ITEM_IS_WONDER(ITEM_BUILDING(b)));
    for (int w = 0; w < WONDERS; w++) CHECK(!ITEM_IS_BUILDING(ITEM_WONDER(w)));
    CHECK(!ITEM_IS_BUILDING(ITEM_WEALTH) && !ITEM_IS_UNIT(ITEM_BUILDING(B_FACTORY)));
}

int main(void)
{
    RUN(later_ones_wait_for_the_idea); RUN(ideas_improve_the_land); RUN(the_first_to_learn_gets_a_prize); RUN(old_orders_keep_their_numbers); RUN(a_city_offers_everything_once); RUN(a_prize_caravan_comes_from_the_capital);
    RUN(goods_lie_on_land_that_suits_them); RUN(maps_stay_the_same_shape); RUN(wheat_feeds_people);
    RUN(a_good_is_held_by_working_it); RUN(or_by_a_fort_with_a_soldier_in_it); RUN(they_make_soldiers_cheaper); RUN(the_screens_tell);
    return FINISH();
}
