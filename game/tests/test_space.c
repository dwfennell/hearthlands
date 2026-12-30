// The space race: a launch site, three parts, and a ship that is on its way for some turns.
#include "world.h"
#include "../src/rules/caravan.h"
#include "../src/rules/great.h"
#include "../src/rules/space.h"
#include "../src/view/menu.h"
#include "../src/view/player.h"
#include "../src/view/rival_card.h"
#include "../src/view/save_format.h"
#include "../src/view/slots.h"

static int home, other, foreign;

static void ready(void)
{
    world();
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    home = settle_at(0, 20, 20);
    other = settle_at(0, 30, 20);
    foreign = settle_at(1, 20, 34);
    g.players[0].techs = g.players[0].late_techs = ~0u;
}

static void finish(int city, int item)
{
    g.cities[city].item = item;
    g.cities[city].build_store = city_item_cost(&g, city, item);
    city_produce(&g, city);
}

static void all_parts(void) { for (int i = 0; i < SHIP_PARTS; i++) finish(other, ITEM_PART(i)); }

static void item_numbers_never_meet(void)
{
    for (int i = 0; i < 256; i++) CHECK_MSG(ITEM_IS_UNIT(i) + ITEM_IS_BUILDING(i) + ITEM_IS_WONDER(i) + ITEM_IS_PART(i) + (i == ITEM_WEALTH) <= 1, "%d", i);
    for (int w = 0; w < WONDERS; w++) CHECK(ITEM_IS_WONDER(ITEM_WONDER(w)) && WONDER_OF(ITEM_WONDER(w)) == w && ITEM_WONDER(w) < 256);
    CHECK(ITEM_WONDER(W_BROADCAST) == 62 && ITEM_BUILDING(B_LAB) == 69 && ITEM_BUILDING(B_LAUNCH) == 43);         // as saves have them
}

static void one_site_for_each_people(void)
{
    ready();
    CHECK(space_city(&g, 0) < 0 && city_can_make(&g, home, ITEM_BUILDING(B_LAUNCH)));
    CHECK(!city_can_make(&g, home, ITEM_PART(PART_ENGINE)) && strstr(city_lacks(&g, home, ITEM_PART(PART_ENGINE)), "Launch Site"));
    g.cities[other].item = ITEM_BUILDING(B_LAUNCH);
    CHECK(!city_can_make(&g, home, ITEM_BUILDING(B_LAUNCH)));       // already being built
    g.cities[other].item = ITEM_NONE;
    finish(home, ITEM_BUILDING(B_LAUNCH));
    CHECK(space_city(&g, 0) == home && !city_can_make(&g, other, ITEM_BUILDING(B_LAUNCH)));
}

static void any_city_can_make_a_part_but_only_once(void)
{
    static const uint8_t NEEDS[SHIP_PARTS] = {[PART_ENGINE] = K_ROCKETRY, [PART_GUIDANCE] = K_COMPUTERS, [PART_LIFE] = K_MEDICINE};
    ready();
    finish(home, ITEM_BUILDING(B_LAUNCH));
    for (int i = 0; i < SHIP_PARTS; i++) {
        int item = ITEM_PART(i);
        CHECK(city_can_make(&g, home, item) && city_can_make(&g, other, item) && !city_can_make(&g, foreign, item));
        g.players[0].techs = g.players[0].late_techs = 0;
        CHECK(!city_can_make(&g, other, item));
        tech_learn(&g, 0, NEEDS[i]);
        CHECK(city_can_make(&g, other, item));
        g.players[0].techs = g.players[0].late_techs = ~0u;
        g.cities[home].item = item;
        CHECK(!city_can_make(&g, other, item));                      // not two at the same one
        g.cities[home].item = ITEM_NONE;
        CHECK(!space_flying(&g, 0));
        finish(other, item);
        CHECK(space_has(&g, 0, i) && space_count(&g, 0) == i + 1 && !city_can_make(&g, home, item));
    }
    CHECK(space_flying(&g, 0) && space_turns(&g, 0) == SHIP_TURNS);
}

// Nobody wins in one stroke.
static void parts_take_work_not_gold(void)
{
    ready();
    finish(home, ITEM_BUILDING(B_LAUNCH));
    g.players[0].gold = 9999;
    city_set_item(&g, home, ITEM_PART(PART_ENGINE));
    CHECK(g.cities[home].item == ITEM_PART(PART_ENGINE) && !city_buy_cost(&g, home) && !city_buy(&g, home));
    int great = put(U_GREAT, 0, 20, 20), caravan = put(U_CARAVAN, 0, 31, 20);
    CHECK(!great_can(&g, great, GREAT_BUILD) && great_can(&g, great, GREAT_TRADE) && !caravan_help(&g, caravan, home));
    int cost = city_item_cost(&g, home, ITEM_PART(PART_ENGINE));
    wonder_place(&g, W_TELESCOPE, other);
    CHECK(city_item_cost(&g, home, ITEM_PART(PART_ENGINE)) == cost * (100 - TELESCOPE_PERCENT) / 100);
}

static void the_ship_arrives(void)
{
    ready();
    finish(home, ITEM_BUILDING(B_LAUNCH));
    all_parts();
    for (int i = SHIP_TURNS; i > 0; i--) {
        CHECK(space_turns(&g, 0) == i);
        players_check_win(&g);
        CHECK(g.win_kind == WIN_NONE);
        player_take_turn(&g, 0);
    }
    players_check_win(&g);
    CHECK(g.win_kind == WIN_SPACE && g.winner == 0);
}

static void taking_the_city_ends_it(void)
{
    for (int flying = 0; flying < 2; flying++) {
        ready();
        finish(home, ITEM_BUILDING(B_LAUNCH));
        finish(other, ITEM_PART(PART_LIFE));
        if (flying) all_parts();
        CHECK(space_flying(&g, 0) == flying);
        g.players[0].relation[1] = g.players[1].relation[0] = WAR;
        int tank = put(U_TANK, 1, 21, 20);
        g.units[tank].wins = 9;
        for (int i = 0; i < 9 && g.cities[home].owner == 0; i++) { g.units[tank].moves = 5; g.units[tank].damage = 0; combat_attack(&g, tank, (Point){20, 20}); }
        CHECK(g.cities[home].owner == 1 && !city_has(&g.cities[home], B_LAUNCH));
        CHECK(!space_count(&g, 0) && !space_flying(&g, 0) && space_city(&g, 0) < 0 && space_city(&g, 1) < 0);
        bool told = false;
        for (int i = 0; i < g.event_count; i++) told |= g.events[i].kind == EVENT_SHIP_LOST && g.events[i].who == 0;
        CHECK(told && city_can_make(&g, other, ITEM_BUILDING(B_LAUNCH)));       // they can begin again
    }
}

static bool said(const Player *p, const char *words)
{
    for (int i = 0; i < p->news_count; i++) if (strstr(p->news[i], words)) return true;
    return false;
}

static void everyone_hears_of_it(void)
{
    static Player p;
    static Menu m;
    RivalCard c;
    ready();
    g.players[1].techs = g.players[1].late_techs = ~0u;
    g.tiles[34][20].seen = 2;
    player_start(&p, &g);
    g.event_count = 0;
    finish(foreign, ITEM_BUILDING(B_LAUNCH));
    CHECK(g.tiles[34][20].seen & 1);                        // and sees where it is
    player_news(&p, &g);
    CHECK(said(&p, "Launch Site"));
    g.event_count = 0;
    finish(foreign, ITEM_PART(PART_ENGINE));
    player_news(&p, &g);
    CHECK_MSG(said(&p, "Engine"), "%s", p.news[0]);
    rival_card(&g, 1, &c);
    CHECK_MSG(strstr(c.ship, "1 of 3"), "%s", c.ship);
    g.event_count = 0;
    finish(foreign, ITEM_PART(PART_GUIDANCE));
    finish(foreign, ITEM_PART(PART_LIFE));
    player_news(&p, &g);
    CHECK(said(&p, "ship"));
    rival_card(&g, 1, &c);
    CHECK_MSG(strstr(c.ship, "10 turns"), "%s", c.ship);
    menu_clear(&m, "");
    menu_rivals(&m, &g);
    CHECK_MSG(strstr(m.about[1], "10 turns") && strlen(m.about[1]) <= MENU_WIDTH, "%s", m.about[1]);
    g.event_count = 0;
    space_lost(&g, 1);
    player_news(&p, &g);
    CHECK(said(&p, "lost"));
}

static void a_ship_is_a_reason_to_attack(void)
{
    ready();
    CHECK(ai_peace_price(&g, 1, 0) == PEACE_NEVER);          // at peace already
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    g.players[0].since[1] = g.players[1].since[0] = 1;
    CHECK(ai_peace_price(&g, 1, 0) != PEACE_NEVER);
    int feels = ties_feeling(&g, 1, 0);
    finish(home, ITEM_BUILDING(B_LAUNCH));
    CHECK(ai_peace_price(&g, 1, 0) == PEACE_NEVER && ties_feeling(&g, 1, 0) < feels);
}

static uint8_t memory[SAVE_SPACE];
static void from_memory(void *to, uint32_t at, uint32_t bytes) { memcpy(to, memory + at, bytes); }
static void to_memory(const void *from, uint32_t at, uint32_t bytes) { memcpy(memory + at, from, bytes); }

static void saves_keep_the_ship(void)
{
    static Slots s;
    static Game back;
    game_setup(&g, 3, 4, 1);
    home = settle_at(0, g.units[0].at.x, g.units[0].at.y);
    tech_learn(&g, 0, K_ROCKETRY);
    city_add(&g.cities[home], B_LAUNCH);
    space_add(&g, 0, PART_GUIDANCE);
    wonder_place(&g, W_TELESCOPE, home);
    slots_open(&s, (SaveMemory){from_memory, to_memory}, &back);
    CHECK(slots_write(&s, 0, &g) && slots_read(&s, 0, &back));
    CHECK(space_has(&back, 0, PART_GUIDANCE) && !space_has(&back, 0, PART_ENGINE) && space_city(&back, 0) == home && wonder_city(&back, W_TELESCOPE) == home);
}

// The Great Exhibition used to win the game, and had the number of the launch site.
static void an_older_game_goes_on_with_the_exhibition(void)
{
    static Slots s;
    static Game back;
    memset(memory, 0, sizeof memory);
    game_setup(&g, 3, 4, 1);
    home = settle_at(0, g.units[0].at.x, g.units[0].at.y);
    g.cities[home].item = 43;
    g.cities[home].build_store = 700;
    slots_open(&s, (SaveMemory){from_memory, to_memory}, &back);
    CHECK(slots_write(&s, 0, &g) && slots_read(&s, 0, &back));
    CHECK(back.cities[home].item == ITEM_WONDER(W_EXHIBITION) && back.cities[home].build_store == 700);
    city_add(&g.cities[home], B_LAUNCH);                    // they won with it, and kept playing
    CHECK(slots_write(&s, 0, &g) && slots_read(&s, 0, &back));
    CHECK(space_city(&back, 0) < 0);
}

static void the_exhibition_helps_trade(void)
{
    ready();
    int caravan = put(U_CARAVAN, 0, 21, 21), before = caravan_gold(&g, caravan, foreign);
    wonder_place(&g, W_EXHIBITION, home);
    CHECK(before > 0 && caravan_gold(&g, caravan, foreign) == before * FAIR_TIMES);
}

int main(void)
{
    RUN(item_numbers_never_meet); RUN(one_site_for_each_people); RUN(any_city_can_make_a_part_but_only_once); RUN(parts_take_work_not_gold);
    RUN(the_ship_arrives); RUN(taking_the_city_ends_it); RUN(everyone_hears_of_it); RUN(a_ship_is_a_reason_to_attack);
    RUN(saves_keep_the_ship); RUN(an_older_game_goes_on_with_the_exhibition); RUN(the_exhibition_helps_trade);
    return FINISH();
}
