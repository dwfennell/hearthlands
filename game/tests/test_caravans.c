// Caravans: gold from cities far away, or help with a wonder.
#include "world.h"
#include "../src/rules/caravan.h"
#include "../src/view/menu.h"
#include "../src/view/names.h"
#include "../src/view/player.h"

static int home, far_one, foreign;

// Two cities of the first player and one of the second, at peace, along one line.
static void trade_world(void)
{
    world();
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    home = settle_at(0, 10, 20);
    far_one = settle_at(0, 22, 20);
    foreign = settle_at(1, 34, 20);
    g.players[0].techs = 1u << K_BRONZE | 1u << K_POTTERY | 1u << K_CURRENCY | 1u << K_MASONRY;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 3;
}

static int caravan(int x, int y)
{
    int u = put(U_CARAVAN, 0, x, y);
    g.units[u].home = 1 + home;
    return u;
}

static void cities_make_them(void)
{
    trade_world();
    CHECK(unit_is_civilian(U_CARAVAN) && !unit_is_soldier(U_CARAVAN) && !unit_is_boat(U_CARAVAN));
    city_set_item(&g, far_one, ITEM_UNIT(U_CARAVAN));
    CHECK(g.cities[far_one].item == ITEM_UNIT(U_CARAVAN));
    g.cities[far_one].build_store = CARAVAN_COST;
    city_produce(&g, far_one);
    int u = unit_civilian_at(&g, g.cities[far_one].center);
    CHECK(u >= 0 && g.units[u].type == U_CARAVAN && g.units[u].home == 1 + far_one);
    g.players[0].techs = 0;
    CHECK(!city_can_make(&g, home, ITEM_UNIT(U_CARAVAN)));
}

static void further_pays_more(void)
{
    trade_world();
    int u = caravan(10, 20), near = settle_at(0, 10, 26);
    CHECK(caravan_gold(&g, u, home) == 0);
    CHECK(caravan_gold(&g, u, near) == TRADE_BASE + 6 * TRADE_STEP);
    CHECK(caravan_gold(&g, u, far_one) == TRADE_BASE + 12 * TRADE_STEP);
    CHECK(caravan_gold(&g, u, foreign) == (TRADE_BASE + 24 * TRADE_STEP) * (100 + TRADE_ABROAD) / 100);
    int edge = settle_at(0, 10, 46);
    CHECK(caravan_gold(&g, u, edge) == TRADE_BASE + TRADE_FAR * TRADE_STEP);
    CHECK((TRADE_BASE + TRADE_FAR * TRADE_STEP) * (100 + TRADE_ABROAD) / 100 <= 255);      // an event has one byte for it
    CHECK(caravan_gold(&g, put(U_WORKER, 0, 12, 12), far_one) == 0);
}

static void nobody_trades_in_a_war(void)
{
    trade_world();
    int u = caravan(10, 20);
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    CHECK(caravan_gold(&g, u, foreign) == 0 && caravan_gold(&g, u, far_one) > 0);
    g.players[0].relation[1] = g.players[1].relation[0] = UNMET;
    CHECK(caravan_gold(&g, u, foreign) == 0);
}

static void it_walks_there_and_trades(void)
{
    trade_world();
    int u = caravan(10, 20), pays = caravan_gold(&g, u, foreign), gold = g.players[0].gold, turns = 1;
    caravan_send(&g, u, foreign, false);
    CHECK(g.units[u].active && g.units[u].order == ORDER_TRADE && g.units[u].at.x > 10);
    CHECK(unit_next_waiting(&g, -1) != u);
    for (g.event_count = 0; g.units[u].active && turns < 30; turns++) { units_refresh(&g); caravan_go(&g, u); }
    CHECK_MSG(!g.units[u].active && g.players[0].gold == gold + pays && turns <= 13, "%d turns", turns);
    CHECK(g.event_count == 2 && g.events[1].kind == EVENT_OFFICE && g.events[0].kind == EVENT_CARAVAN && g.events[0].what == foreign && g.events[0].extra == pays && g.events[0].foe == NOBODY);
}

static void roads_make_it_quicker(void)
{
    trade_world();
    Trip slow[4], fast[4];
    int u = caravan(10, 20);
    CHECK(caravan_trips(&g, u, slow, 4) == 2);
    for (int x = 0; x < 40; x++) g.tiles[20][x].road = 1;
    CHECK(caravan_trips(&g, u, fast, 4) == 2);
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) if (slow[i].city == fast[j].city) CHECK_MSG(fast[j].turns <= slow[i].turns / 2 + 1, "%d %d", fast[j].turns, slow[i].turns);
}

// Someone new may have the number of one that has arrived.
static bool still_a_caravan(int u) { return g.units[u].active && g.units[u].type == U_CARAVAN && g.units[u].owner == 0; }

static void people_send_theirs_over_the_turns(void)
{
    trade_world();
    int u = caravan(10, 20), turns = 0;
    caravan_send(&g, u, far_one, false);
    while (still_a_caravan(u) && turns++ < 20) game_end_turn(&g);
    CHECK_MSG(!still_a_caravan(u) && turns < 10, "%d turns", turns);
}

static void war_on_the_way_stops_it(void)
{
    trade_world();
    int u = caravan(10, 20), gold = g.players[0].gold;
    caravan_send(&g, u, foreign, false);
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    units_refresh(&g);
    caravan_go(&g, u);
    CHECK(g.units[u].active && g.units[u].order == ORDER_NONE && g.players[0].gold == gold);
}

static void all_of_it_goes_into_a_wonder(void)
{
    trade_world();
    int u = caravan(21, 20);
    CHECK(caravan_help(&g, u, far_one) == 0);
    city_set_item(&g, far_one, ITEM_BUILDING(B_GRANARY));
    CHECK(caravan_help(&g, u, far_one) == 0);
    g.players[0].techs = ~0u;
    g.players[0].late_techs = ~0u;
    city_set_item(&g, far_one, ITEM_BUILDING(B_LAUNCH));
    CHECK(g.cities[far_one].item == ITEM_BUILDING(B_LAUNCH) && caravan_help(&g, u, far_one) == 0);      // the game is not won that way
    city_set_item(&g, far_one, ITEM_WONDER(W_WALL));
    CHECK(caravan_help(&g, u, far_one) == CARAVAN_COST && caravan_help(&g, u, foreign) == 0);
    int store = g.cities[far_one].build_store;
    g.event_count = 0;
    caravan_send(&g, u, far_one, true);
    CHECK(!g.units[u].active && g.cities[far_one].build_store == store + CARAVAN_COST);
    CHECK(g.event_count == 1 && g.events[0].kind == EVENT_CARAVAN && g.events[0].foe == ITEM_WONDER(W_WALL));
}

static void even_its_own_city_can_use_it(void)
{
    trade_world();
    city_set_item(&g, home, ITEM_WONDER(W_WALL));
    int u = caravan(10, 20);
    CHECK(caravan_help(&g, u, home) == CARAVAN_COST);
}

static void a_finished_wonder_leaves_it_waiting(void)
{
    trade_world();
    city_set_item(&g, far_one, ITEM_WONDER(W_WALL));
    int u = caravan(10, 20);
    caravan_send(&g, u, far_one, true);
    CHECK(g.units[u].order == ORDER_SUPPLY);
    g.cities[far_one].item = ITEM_NONE;
    units_refresh(&g);
    caravan_go(&g, u);
    CHECK(g.units[u].active && g.units[u].order == ORDER_NONE);
}

static void only_reachable_places_are_offered(void)
{
    trade_world();
    Trip trips[4];
    int u = caravan(10, 20);
    for (int y = 0; y < MAP_SIZE; y++) g.tiles[y][28].terrain = T_MOUNTAIN;
    CHECK(caravan_trips(&g, u, trips, 4) == 1 && trips[0].city == far_one && !trips[0].help && trips[0].turns > 2);
    for (int y = 0; y < MAP_SIZE; y++) g.tiles[y][28].terrain = T_GRASS;
    g.tiles[20][34].seen = 0;                       // nobody knows of it
    CHECK(caravan_trips(&g, u, trips, 4) == 1);
}

static void a_captured_one_still_has_its_goods(void)
{
    trade_world();
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    int u = caravan(28, 20), taker = put(U_WARRIOR, 1, 29, 20);
    CHECK(unit_move(&g, taker, -1, 0));
    CHECK(g.units[u].active && g.units[u].owner == 1 && g.units[u].type == U_CARAVAN && g.units[u].home == 1 + home);
    CHECK(caravan_gold(&g, u, foreign) == TRADE_BASE + 24 * TRADE_STEP);
}

static void they_cost_no_upkeep(void)
{
    trade_world();
    player_take_turn(&g, 0);
    int rate = g.players[0].gold_rate;
    for (int i = 0; i < 8; i++) put(U_CARAVAN, 0, 20 + i, 30);
    player_take_turn(&g, 0);
    CHECK(g.players[0].gold_rate == rate);
}

static void rivals_trade_and_help(void)
{
    int gold = 0, helped = 0, idle = 0, all = 0;
    for (int map = 1; map <= 4; map++) {
        game_setup(&g, map, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 160 && g.win_kind == WIN_NONE) {
            game_end_turn(&g);
            for (int i = 0; i < g.event_count; i++)
                if (g.events[i].kind == EVENT_CARAVAN) { if (g.events[i].foe == NOBODY) gold++; else helped++; }
            for (int i = 0; i < g.unit_count; i++) {
                if (!g.units[i].active || g.units[i].type != U_CARAVAN) continue;
                all++;
                idle += g.units[i].order == ORDER_NONE;         // just made, or home from danger
            }
        }
    }
    CHECK_MSG(gold >= 20 && helped >= 10 && idle * 3 <= all, "%d trades, %d helped, %d of %d idle", gold, helped, idle, all);
}

static void the_screens_tell(void)
{
    static Player p;
    trade_world();
    city_set_item(&g, far_one, ITEM_WONDER(W_WALL));
    int u = caravan(10, 20);
    player_start(&p, &g);
    p.selected = u;
    player_update(&p, &g, (Input){.a = true}, 0.02f);
    CHECK(p.screen == SCREEN_ORDERS && strstr(p.menu.info[0], city_name(&g, home)));
    int trade = -1, help = -1;
    for (int i = 0; i < p.menu.count; i++) {
        const char *text = p.menu.lines[i].text;
        p.menu.at = i;
        player_update(&p, &g, (Input){0}, 0.02f);
        const char *note = p.menu.note;
        if (strstr(text, "Trade") && strstr(text, city_name(&g, foreign)) && strstr(note, "gold") && strstr(note, "turn")) trade = i;
        if (strstr(text, "Help") && strstr(note, "Great Wall") && strstr(note, "+40")) help = i;
    }
    CHECK(trade >= 0 && help >= 0);
    p.menu.at = trade;
    player_update(&p, &g, (Input){.a = true}, 0.02f);
    CHECK(p.screen == SCREEN_MAP && g.units[u].order == ORDER_TRADE && p.selected < 0);
    char words[MENU_WIDTH + 2];
    p.focus.cursor = g.units[u].at;
    player_info(&p, &g, words, sizeof words);
    CHECK_MSG(strstr(words, "trade"), "%s", words);
    g.units[u].at = (Point){33, 20};
    g.units[u].moves = 2;
    g.event_count = 0;
    caravan_go(&g, u);
    player_news(&p, &g);
    bool told = false;
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "aravan") && strstr(p.news[i], city_name(&g, foreign)) && strstr(p.news[i], "gold");
    CHECK(told);

    // Alone in the world, it says why there is nothing to do.
    world();
    home = settle_at(0, 10, 20);
    u = caravan(10, 20);
    player_start(&p, &g);
    p.selected = u;
    player_update(&p, &g, (Input){.a = true}, 0.02f);
    CHECK_MSG(strstr(p.menu.info[0], "No city"), "%s", p.menu.info[0]);
}

// However many pay in gold, the wonder at home stays on the list.
static void a_wonder_is_never_crowded_out(void)
{
    trade_world();
    for (int i = 0; i < MENU_TRIPS + 1; i++) settle_at(1, 20 + 5 * i, 28);
    int u = caravan(30, 24);
    city_set_item(&g, home, ITEM_WONDER(W_WALL));
    CHECK(caravan_help(&g, u, home) > 0);
    Trip trips[MENU_TRIPS];
    int count = caravan_trips(&g, u, trips, MENU_TRIPS), helps = 0;
    for (int i = 0; i < count; i++) helps += trips[i].help && trips[i].city == home;
    CHECK_MSG(count == MENU_TRIPS && helps == 1, "%d trips, %d help", count, helps);
}

int main(void)
{
    RUN(a_wonder_is_never_crowded_out);
    RUN(cities_make_them); RUN(further_pays_more); RUN(nobody_trades_in_a_war); RUN(it_walks_there_and_trades); RUN(roads_make_it_quicker);
    RUN(people_send_theirs_over_the_turns); RUN(war_on_the_way_stops_it); RUN(all_of_it_goes_into_a_wonder); RUN(even_its_own_city_can_use_it);
    RUN(a_finished_wonder_leaves_it_waiting); RUN(only_reachable_places_are_offered); RUN(a_captured_one_still_has_its_goods); RUN(they_cost_no_upkeep);
    RUN(rivals_trade_and_help); RUN(the_screens_tell);
    return FINISH();
}
