// The Trade League: offices in foreign cities, opened by caravans, and the win they can bring.
#include "world.h"
#include "../src/rules/ai.h"
#include "../src/rules/caravan.h"
#include "../src/rules/league.h"
#include "../src/rules/ties.h"
#include "../src/view/menu.h"
#include "../src/view/player.h"
#include "../src/view/rival_card.h"
#include "../src/view/save_format.h"
#include "../src/view/slots.h"

static int home, foreign[LEAGUE_LEAST * 2];

// One city of ours and a row of theirs, at peace.
static void ready(void)
{
    world();
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    home = settle_at(0, 6, 6);
    for (int i = 0; i < LEAGUE_LEAST * 2; i++) foreign[i] = settle_at(1, 6 + i % 5 * 8, 16 + i / 5 * 8);
    g.players[0].techs = g.players[0].late_techs = ~0u;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 3;
}

static void offices(int count) { for (int i = 0; i < count; i++) league_welcome(&g, 0, foreign[i]); }

static int trade(int city)
{
    int u = put(U_CARAVAN, 0, g.cities[city].center.x + 1, g.cities[city].center.y), gold = g.players[0].gold;
    g.units[u].home = 1 + home;
    caravan_send(&g, u, city, false);
    CHECK(!g.units[u].active);
    return g.players[0].gold - gold;
}

static void the_first_caravan_opens_an_office(void)
{
    ready();
    int first = trade(foreign[0]);
    CHECK(league_office(&g, 0, foreign[0]) && !league_office(&g, 1, foreign[0]) && league_offices(&g, 0) == 1);
    CHECK_MSG(trade(foreign[0]) == first * OFFICE_AGAIN / 100, "from then on it pays less");
    int own = settle_at(0, 30, 6);
    trade(own);
    CHECK(!league_office(&g, 0, own) && league_offices(&g, 0) == 1);
}

static void offices_pay_both_sides_in_peace(void)
{
    ready();
    CHECK(league_income(&g, 0) == 0);
    offices(3);
    CHECK(league_income(&g, 0) == 3 * OFFICE_GOLD && league_income(&g, 1) == 3 * OFFICE_HOST_GOLD);
    int with = 0, without = 0;
    player_count_income(&g, 0), with = g.players[0].gold_rate;
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    CHECK(league_income(&g, 0) == 0 && league_income(&g, 1) == 0 && league_offices(&g, 0) == 0 && league_office(&g, 0, foreign[0]));
    player_count_income(&g, 0), without = g.players[0].gold_rate;
    CHECK(with - without == 3 * OFFICE_GOLD);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    CHECK(league_offices(&g, 0) == 3);                              // they open again
}

// Only the first of several caravans opens the office, so the next looks elsewhere.
static void two_caravans_are_not_promised_one_office(void)
{
    Trip trips[4];
    ready();
    int first = put(U_CARAVAN, 0, 6, 9), second = put(U_CARAVAN, 0, 7, 9);
    g.units[first].home = g.units[second].home = 1 + home;
    CHECK(caravan_trips(&g, second, trips, 4) && trips[0].office);
    int best = trips[0].city;
    g.units[first].order = ORDER_TRADE;
    g.units[first].goal = g.cities[best].center;
    int count = caravan_trips(&g, second, trips, 4);
    CHECK(count > 1 && trips[0].office && trips[0].city != best);
    for (int i = 0; i < count; i++) if (trips[i].city == best) CHECK(!trips[i].office);
}

static void a_share_of_all_foreign_cities(void)
{
    ready();
    CHECK(league_needed(&g, 0) == LEAGUE_LEAST);
    settle_at(1, 38, 40); settle_at(1, 44, 44); settle_at(1, 44, 38);   // thirteen: its share of them, rounded up
    CHECK(g.city_count == LEAGUE_LEAST * 2 + 4);
    CHECK(league_needed(&g, 0) == ((LEAGUE_LEAST * 2 + 3) * LEAGUE_PERCENT + 99) / 100 && league_needed(&g, 0) > LEAGUE_LEAST);
    g.city_count = 4;
    CHECK(league_needed(&g, 0) == LEAGUE_LEAST);                    // not for the last few cities of a beaten rival
}

static void keeping_them_long_enough_wins(void)
{
    ready();
    offices(LEAGUE_LEAST - 1);
    league_take_turn(&g, 0);
    CHECK(!league_leads(&g, 0) && league_turns(&g, 0) == LEAGUE_TURNS);
    offices(LEAGUE_LEAST);
    g.event_count = 0;
    league_take_turn(&g, 0);
    CHECK(league_leads(&g, 0) && league_turns(&g, 0) == LEAGUE_TURNS - 1 && g.event_count == 1 && g.events[0].kind == EVENT_LEAGUE && g.events[0].who == 0);
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;      // that stops the clock, and does not turn it back
    for (int i = 0; i < 5; i++) league_take_turn(&g, 0);
    CHECK(league_turns(&g, 0) == LEAGUE_TURNS - 1);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    while (league_turns(&g, 0) > 1) league_take_turn(&g, 0);
    players_check_win(&g);
    CHECK(g.win_kind == WIN_NONE);
    league_take_turn(&g, 0);
    players_check_win(&g);
    CHECK(g.win_kind == WIN_LEAGUE && g.winner == 0);
}

// After a few turns in the lead the others see it coming: no ally stays, and no enemy makes a peace
// that would open the offices again.
static void others_act_before_it_is_too_late(void)
{
    ready();
    offices(LEAGUE_LEAST);
    for (int turn = 0; turn < LEAGUE_NEAR; turn++) {
        CHECK(!league_near(&g, 0));
        league_take_turn(&g, 0);
    }
    CHECK(league_near(&g, 0) && !league_near(&g, 1));

    ties_warm(&g, 1, 0, 8);                                             // the best of friends
    ties_ally_make(&g, 0, 1);
    g.players[0].human = 1;
    for (ai_start(&g, 1); ai_step(&g);) {}
    CHECK_MSG(ties_ally(&g, 1) != 0, "still an ally");

    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    CHECK(!league_leads(&g, 0) && league_near(&g, 0));                  // shut, but not forgotten
    g.players[0].since[1] = g.players[1].since[0] = 100;
    CHECK(!ai_accepts_peace(&g, 1, 0));
    g.players[0].league = 0;
    CHECK_MSG(ai_accepts_peace(&g, 1, 0), "tired of the war, once nothing hangs on it");
}

// A war that keeps someone from leading wears their lead off, and then there can be peace again.
static void a_lead_fades_while_a_war_shuts_offices(void)
{
    ready();
    offices(LEAGUE_LEAST);
    g.event_count = 0;
    g.players[0].league = LEAGUE_NEAR + 1;
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    g.players[0].since[1] = g.players[1].since[0] = 100;
    for (int i = 0; i < LEAGUE_FADES - 1; i++) { g.turn = LEAGUE_FADES * 10 + 1 + i; league_take_turn(&g, 0); }
    CHECK_MSG(g.players[0].league == LEAGUE_NEAR + 1, "too soon: %d", g.players[0].league);
    g.turn++, league_take_turn(&g, 0);
    CHECK_MSG(g.players[0].league == LEAGUE_NEAR && !ai_accepts_peace(&g, 1, 0), "%d", g.players[0].league);
    for (int i = 0; i < LEAGUE_FADES; i++) g.turn++, league_take_turn(&g, 0);
    CHECK_MSG(g.players[0].league == LEAGUE_NEAR - 1 && ai_accepts_peace(&g, 1, 0), "%d", g.players[0].league);
    for (int i = 0; i < LEAGUE_FADES * 9; i++) g.turn++, league_take_turn(&g, 0);
    CHECK(g.players[0].league == 0 && g.event_count == 0);
}

// Only a war does that, not an office too few.
static void a_lead_stays_in_peace(void)
{
    ready();
    offices(LEAGUE_LEAST - 1);
    g.players[0].league = LEAGUE_NEAR;
    for (int i = 0; i < LEAGUE_FADES * 2; i++) g.turn++, league_take_turn(&g, 0);
    CHECK(g.players[0].league == LEAGUE_NEAR);
}

static void it_takes_economics(void)
{
    ready();
    offices(LEAGUE_LEAST);
    g.players[0].techs = g.players[0].late_techs = 0;
    league_take_turn(&g, 0);
    CHECK(!league_leads(&g, 0) && league_turns(&g, 0) == LEAGUE_TURNS);
}

static void whoever_takes_a_city_shuts_its_offices(void)
{
    ready();
    g.player_count = 3;
    g.players[2] = g.players[1];
    g.players[1].relation[2] = g.players[2].relation[1] = WAR;
    g.players[0].relation[2] = g.players[2].relation[0] = PEACE;
    offices(2);
    Point c = g.cities[foreign[0]].center;
    g.cities[foreign[0]].damage = HEALTH - 1;
    for (int i = 0; i < 30 && g.cities[foreign[0]].owner == 1; i++) combat_attack(&g, put(U_TANK, 2, c.x + 1, c.y), c);
    CHECK(g.cities[foreign[0]].owner == 2 && !league_office(&g, 0, foreign[0]) && league_office(&g, 0, foreign[1]));
}

// From one port to any other that is known, once there are ships for it.
static void caravans_sail_between_ports(void)
{
    ready();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 10; x < 14; x++) g.tiles[y][x].terrain = T_OCEAN, g.tiles[y][x].sea = 1;
    int across = settle_at(1, 14, 6), inland = settle_at(1, 30, 6), port = settle_at(0, 9, 40);
    Trip trips[16];
    int u = put(U_CARAVAN, 0, 9, 40);
    g.units[u].home = 1 + port;
    g.tiles[6][14].seen = 2;
    bool there = false, dry = false;
    int n = caravan_trips(&g, u, trips, 16);
    for (int i = 0; i < n; i++) there |= trips[i].city == across, dry |= trips[i].city == inland;
    CHECK(there && !dry);
    CHECK_MSG(caravan_gold(&g, u, across) > 0, "%d", caravan_gold(&g, u, across));
    caravan_send(&g, u, across, false);
    for (int i = 0; i < 4 && g.units[u].active; i++) { units_refresh(&g); caravan_go(&g, u); }
    CHECK(!g.units[u].active && league_office(&g, 0, across));
    CHECK(g.tiles[6][14].seen & 1);                                 // sailors told of it, and now it is on the map
    g.players[0].techs &= ~(1u << K_NAVIGATION);
    u = put(U_CARAVAN, 0, 9, 40);
    g.units[u].home = 1 + port;
    n = caravan_trips(&g, u, trips, 16), there = false;
    for (int i = 0; i < n; i++) there |= trips[i].city == across;
    CHECK(!there);
}

static void everyone_can_see_it_coming(void)
{
    static Player p;
    ready();
    int before = ties_feeling(&g, 1, 0);

    offices(LEAGUE_LEAST);
    g.now = 1;
    player_start(&p, &g);
    g.event_count = 0;
    league_take_turn(&g, 0);
    CHECK(ties_feeling(&g, 1, 0) < before);
    RivalCard card;
    rival_card(&g, 0, &card);
    CHECK_MSG(strstr(card.league, "turns") != NULL, "%s", card.league);
    player_news(&p, &g);
    CHECK_MSG(p.news_count == 1 && strstr(p.news[0], "Trade League"), "%s", p.news[0]);
}

static uint8_t memory[SAVE_SPACE];
static void from_memory(void *to, uint32_t at, uint32_t n) { memcpy(to, memory + at, n); }
static void to_memory(const void *from, uint32_t at, uint32_t n) { memcpy(memory + at, from, n); }

static void saves_keep_offices(void)
{
    static Slots s;
    static Game back;
    ready();
    offices(LEAGUE_LEAST);
    league_take_turn(&g, 0);
    g.players[1].holds = 3;
    slots_open(&s, (SaveMemory){from_memory, to_memory}, &back);
    CHECK(slots_write(&s, 0, &g) && slots_read(&s, 0, &back));
    CHECK(league_offices(&back, 0) == LEAGUE_LEAST && g.players[0].league > 0 && back.players[0].league == g.players[0].league && back.players[1].holds == 3);
    CHECK(sizeof(City) <= 64 && offsetof(City, offices) >= offsetof(City, late_buildings) + 2 && offsetof(Player_State, league) >= 58);        // at the end, where old saves have nothing
}

int main(void)
{
    RUN(the_first_caravan_opens_an_office); RUN(offices_pay_both_sides_in_peace); RUN(two_caravans_are_not_promised_one_office); RUN(a_share_of_all_foreign_cities); RUN(keeping_them_long_enough_wins);
    RUN(others_act_before_it_is_too_late); RUN(a_lead_fades_while_a_war_shuts_offices); RUN(a_lead_stays_in_peace); RUN(it_takes_economics); RUN(whoever_takes_a_city_shuts_its_offices); RUN(caravans_sail_between_ports); RUN(everyone_can_see_it_coming); RUN(saves_keep_offices);
    return FINISH();
}
