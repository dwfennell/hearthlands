// Buildings there can be only one of.
#include "world.h"
#include "../src/view/menu.h"
#include "../src/view/player.h"
#include "../src/view/tree.h"

static void finish(int city, int wonder)
{
    g.cities[city].item = ITEM_WONDER(wonder);
    g.cities[city].build_store = WONDERS_OF_THE_WORLD[wonder].cost;
    city_produce(&g, city);
}

static void two_cities(int *a, int *b)
{
    world();
    *a = settle_at(0, 12, 12);
    *b = settle_at(1, 32, 32);
    g.players[0].techs = g.players[1].techs = ~0u;
}

static void only_one_city_can_have_it(void)
{
    int a, b;
    two_cities(&a, &b);
    CHECK(city_can_make(&g, a, ITEM_WONDER(W_GARDENS)) && city_can_make(&g, b, ITEM_WONDER(W_GARDENS)));
    CHECK(wonder_holder(&g, W_GARDENS) == NOBODY);
    finish(a, W_GARDENS);
    CHECK(wonder_holder(&g, W_GARDENS) == 0 && g.cities[a].item == ITEM_NONE);
    CHECK(!city_can_make(&g, a, ITEM_WONDER(W_GARDENS)) && !city_can_make(&g, b, ITEM_WONDER(W_GARDENS)) && city_can_make(&g, b, ITEM_WONDER(W_LIBRARY)));
}

static void the_loser_gets_gold_for_the_work(void)
{
    int a, b;
    two_cities(&a, &b);
    g.cities[b].item = ITEM_WONDER(W_WALL);
    g.cities[b].build_store = 100;
    finish(a, W_WALL);
    int gold = g.players[1].gold;
    g.event_count = 0;
    city_produce(&g, b);
    CHECK(g.players[1].gold == gold + 100 && g.cities[b].build_store == 0 && g.cities[b].item == ITEM_NONE);
    CHECK(g.event_count == 1 && g.events[0].kind == EVENT_BEATEN && g.events[0].who == 1 && g.events[0].what == ITEM_WONDER(W_WALL));
}

static void it_needs_its_idea_and_cannot_be_bought(void)
{
    int a, b;
    two_cities(&a, &b);
    g.players[0].techs = 0;
    for (int w = 0; w < WONDERS; w++) CHECK(!city_can_make(&g, a, ITEM_WONDER(w)));
    g.players[0].techs = ~0u;
    g.players[0].gold = 9999;
    city_set_item(&g, a, ITEM_WONDER(W_WALL));
    CHECK(g.cities[a].item == ITEM_WONDER(W_WALL) && city_buy_cost(&g, a) == 0 && !city_buy(&g, a));
}

static void it_goes_with_the_city(void)
{
    int a, b;
    two_cities(&a, &b);
    finish(b, W_BAZAAR);
    g.cities[b].owner = 0;
    CHECK(wonder_holder(&g, W_BAZAAR) == 0);
}

static void each_does_what_it_says(void)
{
    int a, b;
    two_cities(&a, &b);
    crowd(a, 6);
    int food = g.cities[a].food, trade = g.cities[a].trade;
    finish(a, W_GARDENS);
    city_assign_workers(&g);
    CHECK(g.cities[a].food == food + GARDEN_FOOD);

    finish(a, W_LIGHTHOUSE);
    city_assign_workers(&g);
    CHECK(g.cities[a].trade == trade);                       // no sea here
    g.tiles[12][15].sea = 1;
    for (int y = 0; y < MAP_SIZE; y++) g.tiles[y][13].sea = 1, g.tiles[y][13].terrain = g.tiles[y][13].density ? T_GRASS : T_OCEAN;
    city_assign_workers(&g);
    int without = g.wonders[W_LIGHTHOUSE];
    trade = g.cities[a].trade;
    g.wonders[W_LIGHTHOUSE] = 0;
    city_assign_workers(&g);
    CHECK(without && g.cities[a].trade == trade - HARBOR_TRADE);

    two_cities(&a, &b);
    int attacker = put(U_SWORDSMAN, 1, 13, 12), bare = combat_defense_strength(&g, g.units[attacker].type, (Point){12, 12});
    finish(a, W_WALL);
    CHECK(combat_defense_strength(&g, g.units[attacker].type, (Point){12, 12}) == bare * (100 + GREAT_WALL_PERCENT) / 100);

    g.cities[a].item = ITEM_UNIT(U_MUSKETEER);
    g.cities[a].build_store = 500;
    finish(b, W_ACADEMY);
    city_produce(&g, a);
    CHECK(!g.units[unit_soldier_at(&g, (Point){12, 12})].veteran);
    g.cities[b].owner = 0;
    g.cities[a].item = ITEM_UNIT(U_MUSKETEER);
    g.cities[a].build_store = 500;
    city_produce(&g, a);
    CHECK(g.units[g.unit_count - 1].type == U_MUSKETEER && g.units[g.unit_count - 1].veteran);

    two_cities(&a, &b);
    g.cities[a].trade = 80;
    player_take_turn(&g, 0);
    int gold = g.players[0].gold_rate, science = g.players[0].science_rate;
    finish(a, W_LIBRARY);
    finish(a, W_BAZAAR);
    player_take_turn(&g, 0);
    CHECK_MSG(g.players[0].gold_rate == gold + 40 * BAZAAR_PERCENT / 100 && g.players[0].science_rate == science + 40 * GREAT_LIBRARY_PERCENT / 100, "%d %d, %d %d", gold, g.players[0].gold_rate, science, g.players[0].science_rate);
}

static void it_stands_in_its_city(void)
{
    int a, b;
    Point at;
    two_cities(&a, &b);
    CHECK(!wonder_spot(&g, W_WALL, &at));
    crowd(a, 12);
    finish(a, W_WALL);
    finish(a, W_LIBRARY);
    CHECK(wonder_spot(&g, W_WALL, &at) && g.tiles[at.y][at.x].density && g.tiles[at.y][at.x].city == a && (at.x != 12 || at.y != 12));
    Point other;
    CHECK(wonder_spot(&g, W_LIBRARY, &other) && (other.x != at.x || other.y != at.y));
    finish(b, W_GARDENS);                                    // one house: right there
    CHECK(wonder_spot(&g, W_GARDENS, &at) && at.x == 32 && at.y == 32);
}

static void rivals_build_them(void)
{
    int built = 0;
    for (int map = 1; map <= 3; map++) {
        game_setup(&g, map, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 150 && g.win_kind == WIN_NONE) game_end_turn(&g);
        for (int w = 0; w < WONDERS; w++) built += wonder_holder(&g, w) != NOBODY;
    }
    CHECK_MSG(built >= 9, "%d", built);
}

static bool said(const Player *p, const char *words)
{
    for (int i = 0; i < p->news_count; i++) if (strstr(p->news[i], words)) return true;
    return false;
}

static void the_screens_tell(void)
{
    static Player p;
    Menu m;
    TreeText t;
    int a, b;
    two_cities(&a, &b);
    menu_city(&m, &g, a);
    int at = -1;
    for (int i = 0; i < m.count; i++) if (strstr(m.lines[i].text, "Great Wall")) at = i;
    CHECK(at >= 0 && strstr(m.lines[m.count - 1].text, "Wealth"));
    menu_wonders(&m, &g);
    CHECK(m.count == WONDERS && strstr(m.lines[W_WALL].text, "not built"));
    player_start(&p, &g);
    g.event_count = 0;
    finish(a, W_WALL);
    player_news(&p, &g);
    CHECK(said(&p, "Great Wall"));
    g.event_count = 0;
    finish(b, W_LIBRARY);
    player_news(&p, &g);
    CHECK(said(&p, "Great Library"));                        // even though it is someone else's
    menu_wonders(&m, &g);
    CHECK(strstr(m.lines[W_WALL].text, "You") && !strstr(m.lines[W_LIBRARY].text, "not built"));
    for (int i = 0; i < m.count; i++) CHECK_MSG(strlen(m.lines[i].text) <= MENU_WIDTH, "%s", m.lines[i].text);
    for (int w = 0; w < WONDERS; w++) {
        bool found = false;
        tree_describe(&t, &g, WONDERS_OF_THE_WORLD[w].tech);
        for (int i = 0; i < TREE_LINES; i++) {
            found |= strstr(t.lines[i], WONDERS_OF_THE_WORLD[w].name) != NULL;
            CHECK_MSG(strlen(t.lines[i]) <= MENU_WIDTH, "%s", t.lines[i]);
        }
        CHECK_MSG(found, "%s", WONDERS_OF_THE_WORLD[w].name);
    }
}

int main(void)
{
    RUN(only_one_city_can_have_it); RUN(the_loser_gets_gold_for_the_work); RUN(it_needs_its_idea_and_cannot_be_bought);
    RUN(it_goes_with_the_city); RUN(each_does_what_it_says); RUN(it_stands_in_its_city); RUN(rivals_build_them); RUN(the_screens_tell);
    return FINISH();
}
