// Great people: born where there is learning and culture, and used up once.
#include "world.h"
#include "../src/rules/great.h"
#include "../src/view/menu.h"
#include "../src/view/player.h"

static int great_at(int player, int x, int y) { return put(U_GREAT, player, x, y); }

static void culture_brings_renown(void)
{
    world();
    int c = settle_at(0, 20, 20);
    CHECK(great_renown(&g, 0) == 0);
    g.cities[c].buildings = 1 << B_TEMPLE | 1 << B_LIBRARY | 1 << B_BARRACKS | 1 << B_WALLS;
    CHECK(great_renown(&g, 0) == 2 && great_renown(&g, 1) == 0);
    g.wonders[W_WALL] = 1 + c;
    CHECK(great_renown(&g, 0) == 2 + WONDER_RENOWN);
}

static void enough_renown_brings_a_person(void)
{
    world();
    int small = settle_at(0, 20, 20), big = settle_at(0, 30, 30);
    g.cities[big].production = 50;
    g.cities[small].buildings = 1 << B_TEMPLE;
    g.players[0].renown = great_needed(&g, 0) - 1;
    int first = great_needed(&g, 0);
    g.event_count = 0;
    great_take_turn(&g, 0);
    int u = unit_civilian_at(&g, (Point){30, 30});
    CHECK(u >= 0 && g.units[u].type == U_GREAT && g.players[0].greats == 1 && g.players[0].renown == 0);
    CHECK(g.event_count == 1 && g.events[0].kind == EVENT_GREAT && g.events[0].what == big);
    CHECK(great_needed(&g, 0) == first + GREAT_STEP);
}

static void with_no_room_they_wait(void)
{
    world();
    settle_at(0, 20, 20);
    while (units_room(&g, 0)) CHECK(put(U_WARRIOR, 0, 1 + g.unit_count % 40, 40 + g.unit_count / 40) >= 0);
    g.players[0].renown = 5000;
    great_take_turn(&g, 0);
    CHECK(g.players[0].greats == 0 && g.players[0].renown == 5000);
}

static void only_at_home(void)
{
    world();
    int c = settle_at(0, 20, 20);
    settle_at(1, 30, 30);
    int u = great_at(0, 25, 25);
    for (int use = 0; use < GREAT_USES; use++) CHECK(!great_can(&g, u, use));
    g.units[u].at = (Point){20, 20};
    CHECK(great_can(&g, u, GREAT_TRADE) && !great_can(&g, u, GREAT_STUDY) && !great_can(&g, u, GREAT_BUILD));     // nothing to study or build
    g.players[0].researching = K_POTTERY;
    g.players[0].techs = 1 << K_PHILOSOPHY;
    city_set_item(&g, c, ITEM_BUILDING(B_TEMPLE));
    CHECK(great_can(&g, u, GREAT_STUDY) && great_can(&g, u, GREAT_BUILD));
    city_set_item(&g, c, ITEM_WEALTH);
    CHECK(!great_can(&g, u, GREAT_BUILD));
    CHECK(!great_can(&g, put(U_WORKER, 0, 21, 21), GREAT_TRADE));
}

static void each_use_helps_once(void)
{
    world();
    int c = settle_at(0, 20, 20), u = great_at(0, 20, 20), gold = g.players[0].gold;
    g.turn = 50;
    great_use(&g, u, GREAT_TRADE);
    CHECK(g.players[0].gold == gold + great_amount(&g, GREAT_TRADE) && !g.units[u].active);
    great_use(&g, u, GREAT_TRADE);
    CHECK(g.players[0].gold == gold + great_amount(&g, GREAT_TRADE));

    u = great_at(0, 20, 20);
    g.players[0].researching = K_INDUSTRY;
    g.players[0].science = 5;
    great_use(&g, u, GREAT_STUDY);
    CHECK(g.players[0].science == 5 + great_amount(&g, GREAT_STUDY) && !g.units[u].active);

    u = great_at(0, 20, 20);
    g.players[0].techs = ~0u;
    city_set_item(&g, c, ITEM_WONDER(W_WALL));
    great_use(&g, u, GREAT_BUILD);
    CHECK(g.cities[c].build_store == great_amount(&g, GREAT_BUILD) && !g.units[u].active);
    int early = great_amount(&g, GREAT_BUILD);
    g.turn = 150;
    CHECK(great_amount(&g, GREAT_BUILD) > early);
}

static void nobody_can_make_or_enlist_one(void)
{
    world();
    int c = settle_at(0, 20, 20), u = great_at(0, 21, 20);
    g.players[0].techs = ~0u;
    CHECK(!city_can_make(&g, c, ITEM_UNIT(U_GREAT)));
    CHECK(unit_is_civilian(U_GREAT) && !unit_is_soldier(U_GREAT) && !unit_is_boat(U_GREAT));
    player_take_turn(&g, 0);
    int rate = g.players[0].gold_rate;
    for (int i = 0; i < 8; i++) great_at(0, 30 + i, 30);
    player_take_turn(&g, 0);
    CHECK(g.players[0].gold_rate == rate);                  // they live on their own means
    int taker = put(U_WARRIOR, 1, 22, 20);
    CHECK(unit_move(&g, taker, -1, 0));
    CHECK(g.units[u].active && g.units[u].owner == 1 && g.units[u].type == U_GREAT);     // and go on in new service
}

static void rivals_use_theirs(void)
{
    int born = 0, idle = 0;
    for (int map = 1; map <= 3; map++) {
        game_setup(&g, map, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 150 && g.win_kind == WIN_NONE) game_end_turn(&g);
        for (int p = 0; p < 4; p++) born += g.players[p].greats;
        for (int i = 0; i < g.unit_count; i++) idle += g.units[i].active && g.units[i].type == U_GREAT;
    }
    CHECK_MSG(born >= 12 && idle <= 6, "born %d, idle %d", born, idle);
}

static void the_screens_tell(void)
{
    static Player p;
    Menu m = {0};
    world();
    int c = settle_at(0, 20, 20), u = great_at(0, 20, 20);
    g.players[0].researching = K_POTTERY;
    g.players[0].techs = 1 << K_PHILOSOPHY;
    city_set_item(&g, c, ITEM_BUILDING(B_TEMPLE));
    menu_orders(&m, &g, u);
    const char *WORDS[] = {"Study", "Build", "Trade"};
    for (int i = 0; i < 3; i++) CHECK_MSG(strstr(m.lines[i].text, WORDS[i]) && m.lines[i].on && strlen(m.lines[i].text) <= MENU_WIDTH, "%s", m.lines[i].text);
    g.units[u].at = (Point){24, 24};
    menu_orders(&m, &g, u);
    CHECK(!m.lines[0].on && strstr(m.info[0], "cities"));
    menu_wonders(&m, &g);
    CHECK_MSG(strstr(m.info[0], "great person") && strlen(m.info[0]) <= MENU_WIDTH, "%s", m.info[0]);
    g.players[0].renown = 1194, g.players[0].greats = 11;      // the panel cuts longer lines
    menu_wonders(&m, &g);
    CHECK_MSG(strlen(m.info[0]) <= 43, "%s", m.info[0]);
    g.players[0].renown = g.players[0].greats = 0;
    g.units[u].at = (Point){20, 20};
    player_start(&p, &g);
    p.selected = u;
    int gold = g.players[0].gold;
    player_update(&p, &g, (Input){.a = true}, 0.02f);
    CHECK(p.screen == SCREEN_ORDERS);
    p.menu.at = 2;
    player_update(&p, &g, (Input){.a = true}, 0.02f);
    CHECK(g.players[0].gold > gold && !g.units[u].active);
    g.event_count = 0;
    g.players[0].renown = 5000;
    great_take_turn(&g, 0);
    player_news(&p, &g);
    bool told = false;
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "great person") != NULL;
    CHECK(told);
}

int main(void)
{
    RUN(culture_brings_renown); RUN(enough_renown_brings_a_person); RUN(with_no_room_they_wait); RUN(only_at_home); RUN(each_use_helps_once);
    RUN(nobody_can_make_or_enlist_one); RUN(rivals_use_theirs); RUN(the_screens_tell);
    return FINISH();
}
