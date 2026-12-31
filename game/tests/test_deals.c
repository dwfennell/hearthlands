// Gold for peace, and friends who join a war.
#include "world.h"
#include "../src/rules/aim.h"
#include "../src/rules/league.h"
#include "../src/view/city_card.h"
#include "../src/view/names.h"
#include "../src/view/player.h"
#include "../src/view/rival_card.h"

static Player p;

// Three players in a row on one meadow. You (0) are at war with 2; 1 is at peace with both.
static void three(int mine, int friends, int foes)
{
    world();
    g.player_count = 3;
    g.turn = 60;
    g.players[2] = g.players[1];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) if (i != j) { g.players[i].relation[j] = PEACE; g.players[i].since[j] = 30; }
    g.players[0].relation[2] = g.players[2].relation[0] = WAR;
    g.players[0].since[2] = g.players[2].since[0] = 10;
    for (int i = 0; i < 3; i++) g.players[i].nature = STONEKIN;
    for (int i = 0; i < 3; i++) settle_at(i, 10 + i * 8, 20);
    for (int i = 0; i < mine; i++) put(U_SWORDSMAN, 0, 4 + i, 30);
    for (int i = 0; i < friends; i++) put(U_SWORDSMAN, 1, 14 + i, 30);
    for (int i = 0; i < foes; i++) put(U_SWORDSMAN, 2, 24 + i, 30);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 7;
    g.players[0].researching = K_POTTERY;                      // else that is asked first
    player_start(&p, &g);
    p.screen = SCREEN_MAP;
}

static void press(Input in) { player_update(&p, &g, in, 1 / 60.0f); for (int i = 0; i < 10; i++) player_update(&p, &g, (Input){0}, 1 / 60.0f); }

static void talk_to(int who)
{
    p.screen = SCREEN_RIVALS;
    press((Input){0});
    for (int i = 0; i < 4 && menu_value(&p.menu) != who; i++) press((Input){.dir = {0, 1}});
    press((Input){.a = true});
}

static int line_with(const char *text)
{
    for (int i = 0; i < p.menu.count; i++) if (strstr(p.menu.lines[i].text, text)) return i;
    return -1;
}

static void choose_line(const char *text)
{
    int at = line_with(text);
    CHECK_MSG(at >= 0, "no line with %s", text);
    for (int i = 0; i < MENU_LINES && p.menu.at != at; i++) press((Input){.dir = {0, 1}});
    press((Input){.a = true});
}

// Who is winning wants more for peace, and who is losing wants nothing.
static void peace_has_a_price(void)
{
    three(8, 0, 1);
    CHECK(ai_accepts_peace(&g, 2, 0) && ai_peace_price(&g, 2, 0) == 0);
    three(4, 0, 6);
    int near = ai_peace_price(&g, 2, 0);
    three(2, 0, 8);
    int far = ai_peace_price(&g, 2, 0);
    CHECK_MSG(near > 0 && far > near && near % 10 == 0 && far % 10 == 0, "%d and %d", near, far);
}

static void a_new_war_costs_more_to_end(void)
{
    three(4, 0, 6);
    int old = ai_peace_price(&g, 2, 0);
    g.players[0].since[2] = g.players[2].since[0] = 0;
    CHECK(ai_peace_price(&g, 2, 0) > old);
    three(8, 0, 1);
    g.players[0].since[2] = g.players[2].since[0] = 0;
    CHECK(ai_peace_price(&g, 2, 0) > 0);                    // even who is losing
}

// Nobody sells peace to someone about to win.
static void the_leader_cannot_buy_peace(void)
{
    three(2, 0, 8);
    city_add(&g.cities[0], B_LAUNCH);
    CHECK(ai_peace_price(&g, 2, 0) == PEACE_NEVER);
    g.players[0].gold = 9999;
    talk_to(2);
    CHECK(line_with("peace") >= 0 && !p.menu.lines[line_with("peace")].on);
}

static void peace_can_be_bought(void)
{
    three(4, 0, 6);
    int price = ai_peace_price(&g, 2, 0);
    g.players[0].gold = price - 1;
    talk_to(2);
    CHECK(p.screen == SCREEN_TALK && line_with("peace") >= 0 && !p.menu.lines[line_with("peace")].on);
    g.players[0].gold = price + 5;
    int theirs = g.players[2].gold;
    choose_line("peace");
    CHECK(!at_war(&g, 0, 2) && g.players[0].gold == 5 && g.players[2].gold == theirs + price);
    CHECK(!war_allowed(&g, 2, 0));                          // the usual truce
    CHECK(p.screen == SCREEN_LETTER);
}

static void who_is_losing_takes_peace_for_nothing(void)
{
    three(8, 0, 1);
    int gold = g.players[0].gold;
    talk_to(2);
    choose_line("peace");
    CHECK(!at_war(&g, 0, 2) && g.players[0].gold == gold);
}

static void a_friend_joins_a_war(void)
{
    three(6, 6, 5);
    CHECK(ai_joins_war(&g, 1, 0, 2) == JOIN_YES);
    talk_to(1);
    CHECK(line_with("Declare war") >= 0);
    choose_line("join");
    CHECK(at_war(&g, 1, 2) && !at_war(&g, 0, 1) && p.screen == SCREEN_LETTER);
}

// Two rivals fight each other. If you have a launch site, that matters more.
static void rivals_drop_a_quarrel_to_stop_a_ship(void)
{
    for (int building = 0; building < 2; building++) {
        three(9, 8, 8);                                     // too strong to attack for no good reason
        g.players[0].relation[2] = g.players[2].relation[0] = PEACE;
        g.players[0].since[2] = g.players[2].since[0] = 30;
        g.players[1].relation[2] = g.players[2].relation[1] = WAR;
        g.players[1].since[2] = g.players[2].since[1] = 12;
        g.players[0].techs |= 1u << K_INDUSTRY;
        if (building) city_add(&g.cities[0], B_LAUNCH);
        for (int i = 0; i < 3; i++) game_end_turn(&g);
        CHECK_MSG((at_war(&g, 1, 0) || at_war(&g, 2, 0)) == building, "building %d", building);
    }
}

// A long peace makes them restless.
static void a_long_peace_does_not_last(void)
{
    int wars[2] = {0};
    for (int longer = 0; longer < 2; longer++)
        for (int people = 0; people < PEOPLES * 8; people++) {
            three(people / PEOPLES + 2, 6, people / PEOPLES + 2);
            g.turn = AIM_FROM - 2;                            // before plans to win, which matter more
            for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) if (i != j) { g.players[i].relation[j] = PEACE; g.players[i].since[j] = longer ? 45 : 12; }
            g.players[1].nature = people % PEOPLES;
            for (int o = 0; o < 3; o += 2) while (ties_feeling(&g, 1, o) != -1) ties_warm(&g, 1, o, ties_feeling(&g, 1, o) < -1 ? 1 : -1);
            game_end_turn(&g);
            wars[longer] += at_war(&g, 1, 0) || at_war(&g, 1, 2) || ties_demands(&g, 1, 0);
        }
    CHECK_MSG(wars[1] > wars[0], "%d after a long peace, %d after a short one", wars[1], wars[0]);
}

// All at peace, and 1 feels this way about you, whatever it felt before.
static void feels(int about_you)
{
    three(4, 6, 4);
    g.players[0].relation[2] = g.players[2].relation[0] = PEACE;
    g.players[0].since[2] = g.players[2].since[0] = 30;
    for (int i = 0; i < 16 && ties_feeling(&g, 1, 0) != about_you; i++) ties_warm(&g, 1, 0, ties_feeling(&g, 1, 0) < about_you ? 1 : -1);
    CHECK(ties_feeling(&g, 1, 0) == about_you);
}

// What was done to them is said again when you talk, and an alliance that you left does not come back.
static void leaders_remember(void)
{
    feels(5);
    g.players[0].gold = 5000;
    talk_to(1);
    CHECK(!p.menu.note[0] && ties_deed(&g, 1, 0) == DEED_NONE);
    ties_give(&g, 0, 1);
    press((Input){0});
    CHECK_MSG(strstr(p.menu.note, "gift around turn 64"), "%s", p.menu.note);
    ties_ally_make(&g, 0, 1);
    g.turn = 80;
    ties_ally_end(&g, 0, 1);
    ties_give(&g, 0, 1);                                        // soon after, and it changes nothing
    for (int i = 0; i < 16; i++) ties_warm(&g, 1, 0, 1);        // friends once more
    press((Input){0});
    int line = line_with("Alliance");
    CHECK(strstr(p.menu.note, "left our alliance around turn 80") && line >= 0 && !p.menu.lines[line].on && strstr(p.menu.lines[line].text, "never again"));
    CHECK(!ai_accepts_ally(&g, 1, 0));
    CHECK((int)strlen(p.menu.note) <= TALK_WIDTH + 1);
    g.turn = 80 + 45;                                           // much later, a newer thing takes its place
    war_declare(&g, 2, 1, CAUSE_NONE);
    war_declare(&g, 0, 2, CAUSE_NONE);
    CHECK(ties_deed(&g, 1, 0) == DEED_HELP && ties_deed(&g, 2, 0) == DEED_WAR && ties_deed_turn(&g, 1, 0) == 128);
}

// A rival that goes to war says why, once, with its picture.
static void war_comes_with_a_reason(void)
{
    feels(-3);
    war_declare(&g, 1, 0, CAUSE_BORDER);
    player_news(&p, &g);
    press((Input){0});
    CHECK_MSG(p.screen == SCREEN_LETTER && p.speaker == 1 && strstr(p.letter[0], "declare war") && strstr(p.letter[1], "too close"), "%s", p.letter[1]);
    press((Input){.a = true});
    CHECK(p.war_from < 0 && at_war(&g, 0, 1));
    feels(-3);
    ties_remember(&g, 1, 0, DEED_CITY);
    war_declare(&g, 1, 0, CAUSE_GRUDGE);
    player_news(&p, &g);
    press((Input){0});
    CHECK_MSG(strstr(p.letter[1], "took our city around turn 64"), "%s", p.letter[1]);
}

// Rivals want a war with those at their border, not because the game is old.
static void borders_make_wars(void)
{
    int wars[3] = {0};
    for (int kind = 0; kind < 3; kind++)                        // far off, late in the game, and all along the border
        for (int people = 0; people < PEOPLES * 4; people++) {
            three(0, 8, 0);
            int feeling = people / PEOPLES;
            g.players[0].relation[2] = g.players[2].relation[0] = PEACE;
            g.players[1].nature = people % PEOPLES;
            g.turn = kind == 1 ? 180 : 40;
            g.players[0].human = 0;
            for (int i = 0; i < 4 && kind == 2; i++) settle_at(0, 11 + i * 4, 26);
            for (int i = 0; i < 5; i++) put(U_SWORDSMAN, 0, 4 + i, 40), put(U_SWORDSMAN, 2, 24 + i, 40);
            for (int i = 0; i < g.city_count; i++) g.players[g.cities[i].owner].gold = 0;
            g.players[1].aim = WAY_NONE;
            for (int o = 0; o < 3; o += 2) while (ties_feeling(&g, 1, o) != feeling) ties_warm(&g, 1, o, ties_feeling(&g, 1, o) < feeling ? 1 : -1);
            game_end_turn(&g);
            wars[kind] += at_war(&g, 1, 0) || at_war(&g, 1, 2);
        }
    CHECK_MSG(wars[1] <= wars[0] + 2 && wars[2] > wars[0], "%d early, %d late, %d at a border", wars[0], wars[1], wars[2]);
}

static void gifts_win_friends(void)
{
    feels(1);
    g.players[0].gold = 1000;
    int first = ties_gift_price(&g, 0, 1), theirs = g.players[1].gold;
    talk_to(1);
    CHECK(!p.menu.lines[line_with("Alliance")].on);
    choose_line("gift");
    CHECK(p.screen == SCREEN_LETTER && g.players[0].gold == 1000 - first && g.players[1].gold == theirs + first);
    CHECK(ties_feeling(&g, 1, 0) == 1 + PRESENT_WARMTH && ties_gift_price(&g, 0, 1) >= first);
    talk_to(1);
    choose_line("gift");
    CHECK(ties_mood(&g, 1, 0) == MOOD_FRIENDLY);
    talk_to(1);
    choose_line("Alliance");
    CHECK(ties_allied(&g, 0, 1) && ties_allied(&g, 1, 0) && ties_ally(&g, 0) == 1 && !war_allowed(&g, 1, 0));
    talk_to(1);
    CHECK(line_with("Declare war") < 0);
    g.players[0].gold = 0;
    CHECK(!ties_give(&g, 0, 1));
}

static void allies_stand_together(void)
{
    feels(FRIENDLY_FROM);
    ties_ally_make(&g, 0, 1);
    CHECK(!ties_ally_allowed(&g, 1, 2) && !ties_ally_allowed(&g, 2, 0));           // one is enough
    war_declare(&g, 2, 0, CAUSE_NONE);
    CHECK(at_war(&g, 2, 0) && at_war(&g, 1, 2) && !at_war(&g, 0, 1));
    feels(FRIENDLY_FROM);
    ties_ally_make(&g, 0, 1);
    war_declare(&g, 2, 1, CAUSE_NONE);                                      // you decide for yourself
    CHECK(at_war(&g, 2, 1) && !at_war(&g, 0, 2));
    talk_to(1);
    choose_line("End the alliance");
    CHECK(!ties_allied(&g, 0, 1) && g.players[0].since[1] == 0 && !war_allowed(&g, 1, 0));
}

// However strong it is, and even when you are about to win.
static void friends_never_attack(void)
{
    for (int friendly = 0; friendly < 2; friendly++) {
        feels(0);
        for (int i = 0; i < 8; i++) put(U_SWORDSMAN, 1, 14 + i, 32);
        city_add(&g.cities[0], B_LAUNCH);
        g.players[0].techs |= 1u << K_INDUSTRY;
        while ((ties_feeling(&g, 1, 0) >= FRIENDLY_FROM) != friendly) { g.seed++; ties_warm(&g, 1, 0, friendly ? 1 : -1); }
        ties_warm(&g, 2, 0, 15);
        CHECK((ties_feeling(&g, 1, 0) >= FRIENDLY_FROM) == friendly);
        for (int i = 0; i < 3; i++) game_end_turn(&g);
        CHECK_MSG(at_war(&g, 1, 0) == !friendly, "friendly %d", friendly);
    }
}

static void gold_or_war(void)
{
    for (int pays = 0; pays < 2; pays++) {
        feels(-3);
        for (int i = 0; i < 4; i++) put(U_SWORDSMAN, 1, 14 + i, 32);
        g.players[1].since[0] = g.players[0].since[1] = 40;
        g.players[0].gold = 200;
        game_end_turn(&g);
        CHECK(!at_war(&g, 0, 1) && ties_demands(&g, 1, 0));
        int gold = g.players[0].gold, price = ties_demand_price(&g, 0), felt = ties_feeling(&g, 1, 0);
        p.screen = SCREEN_MAP;
        press((Input){0});
        CHECK(p.screen == SCREEN_LETTER && p.demand && strstr(p.menu.foot, "pay"));
        press(pays ? (Input){.a = true} : (Input){.b = true});
        CHECK(!ties_demands(&g, 1, 0) && g.players[0].gold == gold - (pays ? price : 0));
        CHECK(pays ? !war_allowed(&g, 1, 0) : ties_feeling(&g, 1, 0) < felt);
        for (int i = 0; i < 4; i++) game_end_turn(&g);
        CHECK_MSG(at_war(&g, 0, 1) == !pays, "pays %d", pays);
    }
}

// The settlers say so first, and what they think of it wears off.
static void settling_too_close_annoys(void)
{
    for (int away = CROWD_TILES - 1; away <= CROWD_TILES; away++) {
        feels(1);
        int unit = put(U_SETTLER, 0, 18, 20 + away);            // 1 lives at 18, 20
        bool close = away < CROWD_TILES;
        p.selected = unit;
        press((Input){.a = true});
        CHECK(p.screen == SCREEN_ORDERS && line_with("Found a city") == p.menu.at);
        CHECK_MSG(!!strstr(p.menu.note, "Too close") == close, "%d away: %s", away, p.menu.note);
        CHECK(unit_found(&g, unit) >= 0);
        CHECK(ties_feeling(&g, 1, 0) == (close ? 1 - CROWD_GRUDGE : 1));
        CHECK(!strcmp(ties_reason(&g, 1, 0), "You settled too close.") == close);
    }
    for (int hidden = 0; hidden < 2; hidden++) {                // nobody can keep away from a city they do not know, or from strangers
        feels(1);
        if (hidden) g.tiles[20][18].seen &= ~1;
        else g.players[0].relation[1] = g.players[1].relation[0] = UNMET;
        int before = ties_feeling(&g, 1, 0);
        settle_at(0, 18, 25);
        CHECK(ties_feeling(&g, 1, 0) == before);
    }
    feels(1);                                                   // who was there first has done nothing wrong
    ties_warm(&g, 1, 0, -4);
    settle_at(1, 10, 25);
    CHECK(strcmp(ties_reason(&g, 1, 0), "You settled too close."));
}

// The longest name still fits in the bar.
static void the_warning_fits(void)
{
    for (int people = 0; people < PEOPLES; people++) {
        feels(1);
        g.players[1].people = 1 + people;
        p.selected = put(U_SETTLER, 0, 18, 24);
        press((Input){.a = true});
        CHECK_MSG(strstr(p.menu.note, "They will mind."), "%s", p.menu.note);
    }
}

// Gold buys no time for someone who leads the Trade League: this is about more than gold.
static void a_league_leader_is_not_asked_for_gold(void)
{
    for (int leads = 0; leads < 2; leads++) {
        feels(-3);
        for (int i = 0; i < 4; i++) put(U_SWORDSMAN, 1, 14 + i, 32);
        g.players[1].since[0] = g.players[0].since[1] = 40;
        g.players[0].gold = 200;
        if (leads) {
            for (int i = 1; i < LEAGUE_LEAST; i++) settle_at(1, 14 + i * 5, 40);
            g.players[0].techs = g.players[0].late_techs = ~0u;
            g.players[0].league = LEAGUE_NEAR;
            for (int i = 0; i < g.city_count; i++) if (g.cities[i].owner == 1) league_welcome(&g, 0, i);
            CHECK(league_near(&g, 0));
        }
        units_see(&g);
        for (ai_start(&g, 1); ai_step(&g);) {}
        CHECK_MSG(ties_demands(&g, 1, 0) == !leads && at_war(&g, 0, 1) == leads, "leads %d", leads);
    }
}

// Nobody is talked into a war against a friend.
static void no_war_against_a_friend(void)
{
    three(6, 6, 5);
    CHECK(ai_joins_war(&g, 1, 0, 2) == JOIN_YES);
    for (int i = 0; i < 16; i++) { ties_warm(&g, 1, 2, 1); if (ties_feeling(&g, 1, 0) < 2) ties_warm(&g, 1, 0, 1); }
    CHECK(ties_feeling(&g, 1, 2) >= FRIENDLY_FROM && ai_joins_war(&g, 1, 0, 2) == JOIN_NO);
}

static void a_gift_that_changes_nothing_is_not_taken(void)
{
    feels(1);
    g.players[0].gold = 5000;
    int gifts = 0;
    while (gifts < 10 && ties_give(&g, 0, 1)) gifts++;
    CHECK_MSG(gifts > 0 && gifts < 6, "%d gifts", gifts);
    talk_to(1);
    CHECK(line_with("Give a gift") >= 0 && !p.menu.lines[line_with("Give a gift")].on);
}

static void raiders_do_not_ask(void)
{
    feels(-3);
    for (int i = 0; i < 4; i++) put(U_SWORDSMAN, 1, 14 + i, 32);
    g.players[1].nature = ASHFOLK;
    g.players[0].gold = 200;
    game_end_turn(&g);
    CHECK(at_war(&g, 0, 1) && !ties_demands(&g, 1, 0));
}

static void a_rival_may_offer_an_alliance(void)
{
    for (int yes = 0; yes < 2; yes++) {
        feels(FRIENDLY_FROM + 1);
        for (int i = 0; i < 9; i++) if (ties_feeling(&g, 1, 2) > 0) ties_warm(&g, 1, 2, -1);
        game_end_turn(&g);
        CHECK(g.players[1].offers & 1);
        p.screen = SCREEN_MAP;
        press((Input){0});
        CHECK(p.screen == SCREEN_LETTER && p.offer == 1 && !p.demand);
        press(yes ? (Input){.a = true} : (Input){.b = true});
        CHECK(ties_allied(&g, 0, 1) == yes && !(g.players[1].offers & 1));
    }
}

// Who likes whom is not the same every time, and deeds are forgotten.
static void feelings_differ_and_fade(void)
{
    int friendly = 0, hostile = 0;
    for (int seed = 1; seed <= 100; seed++) {
        three(4, 4, 4);
        g.seed = seed;
        g.players[0].relation[2] = g.players[2].relation[0] = PEACE;
        friendly += ties_mood(&g, 1, 0) == MOOD_FRIENDLY;
        hostile += ties_mood(&g, 1, 0) == MOOD_HOSTILE;
        CHECK(ties_feeling(&g, 1, 0) == ties_feeling(&g, 0, 1));
    }
    CHECK_MSG(friendly > 8 && friendly < 35 && hostile > 8 && hostile < 35, "%d friendly, %d hostile", friendly, hostile);
    three(4, 4, 4);
    int before = ties_feeling(&g, 1, 0);
    ties_warm(&g, 1, 0, -3);
    ties_warm(&g, 1, 2, 7);
    CHECK(ties_feeling(&g, 1, 0) == before - 3);
    for (g.turn = 1; g.turn <= 100; g.turn++) ties_fade(&g, 1);
    CHECK(ties_feeling(&g, 1, 0) == before);
}

static void friends_have_reasons_to_refuse(void)
{
    three(6, 6, 5);
    g.players[1].wary = 1;
    CHECK(ai_joins_war(&g, 1, 0, 2) == JOIN_WARY);
    three(1, 1, 12);
    CHECK(ai_joins_war(&g, 1, 0, 2) == JOIN_WEAK);
    three(6, 6, 5);
    g.players[1].since[2] = g.players[2].since[1] = 2;
    CHECK(ai_joins_war(&g, 1, 0, 2) == JOIN_TREATY);
    g.players[1].relation[2] = g.players[2].relation[1] = UNMET;
    CHECK(ai_joins_war(&g, 1, 0, 2) == JOIN_STRANGERS);
    three(6, 6, 5);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 1;
    CHECK(ai_joins_war(&g, 1, 0, 2) == JOIN_FAR);           // it does not know where they live
    talk_to(1);
    choose_line("join");
    CHECK(!at_war(&g, 1, 2) && p.screen == SCREEN_LETTER && p.letter[1][0]);
}

// Every line of a talk fits in its frame, whoever it is about.
static void words_fit_in_the_talk(void)
{
    for (int who = 0; who < PEOPLES; who++) {
        three(6, 6, 5);
        g.players[1].nature = g.players[2].nature = who;
        for (int other = 1; other <= 2; other++) {
            talk_to(other);
            CHECK(p.menu.count > 0 && strlen(p.menu.note) <= TALK_WIDTH);
            for (int i = 0; i < p.menu.count; i++) {
                const char *text = p.menu.lines[i].text, *second = strchr(text, '\t');
                int wide = second ? p.menu.column + (int)strlen(second + 1) : (int)strlen(text);
                CHECK_MSG(wide <= TALK_WIDTH, "%d letters: %s", wide, text);
            }
        }
    }
}

static void one_war_at_a_time(void)
{
    three(6, 6, 5);
    g.player_count = 4;
    g.players[3] = g.players[1];
    g.players[3].human = 0;
    g.players[1].relation[3] = g.players[3].relation[1] = WAR;
    CHECK(ai_joins_war(&g, 1, 0, 2) == JOIN_BUSY);
    for (int i = 0; i < 3; i++) g.players[3].relation[i] = g.players[i].relation[3] = i == 1 ? WAR : PEACE;
    talk_to(1);
    CHECK(rival_wars(&g, 1) == 1 && line_with("join") >= 0 && !p.menu.lines[line_with("join")].on);
}

// Only enemies of yours whom they do not fight already.
static void only_asks_what_makes_sense(void)
{
    three(6, 6, 5);
    g.players[0].relation[2] = g.players[2].relation[0] = PEACE;
    talk_to(1);
    CHECK(line_with("join") < 0 && line_with("Declare war") >= 0);
    three(6, 6, 5);
    g.players[1].relation[2] = g.players[2].relation[1] = WAR;
    talk_to(1);
    CHECK(line_with("join") < 0);
    press((Input){.b = true});
    CHECK(p.screen == SCREEN_RIVALS && menu_value(&p.menu) == 1);
}

// Asking changes nothing by itself, and does not disturb what rivals do.
static void asking_is_free(void)
{
    static Game before;
    three(1, 1, 12);
    before = g;
    ai_joins_war(&g, 1, 0, 2);
    ai_peace_price(&g, 2, 0);
    CHECK(!memcmp(&before, &g, sizeof g));
}

// What stands beside a leader's picture.
static void a_rival_has_a_card(void)
{
    RivalCard c;
    three(6, 1, 5);
    rival_card(&g, 2, &c);
    CHECK(c.kind == TIES_WAR && c.people == STONEKIN && strstr(c.wars, "you") && c.leader[0]);
    rival_card(&g, 1, &c);
    CHECK(c.kind == TIES_PEACE && strstr(c.army, "weaker") && strstr(c.wars, "peace"));
    g.players[0].since[1] = 3;
    rival_card(&g, 1, &c);
    CHECK(c.kind == TIES_TREATY && strstr(c.ties, "7"));
    g.players[0].relation[1] = g.players[1].relation[0] = UNMET;
    rival_card(&g, 1, &c);
    CHECK(c.kind == TIES_UNMET && c.people == ANYONE && !c.leader[0]);         // gives nothing away
    // What a rival seems to be after shows once you have met, and never for a person.
    g.players[1].aim = WAY_SPACE;
    CHECK(!hope_words(&g, 1));
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    g.turn = AIM_SHOWS - 1;
    CHECK(!hope_words(&g, 1));
    g.turn = AIM_SHOWS;
    CHECK(strstr(hope_words(&g, 1), "stars"));
    p.screen = SCREEN_MAP;
    talk_to(1);
    p.screen = SCREEN_RIVALS;
    press((Input){0});
    for (int i = 0; i < 4 && menu_value(&p.menu) != 1; i++) press((Input){.dir = {0, 1}});
    CHECK(strstr(p.menu.about[1], "stars") || strstr(p.menu.about[2], "stars"));
    g.players[1].human = 1;
    CHECK(!hope_words(&g, 1));
    g.players[1].human = 0;
    // Names of the longest peoples still fit.
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    g.player_count = 4;
    g.players[3] = g.players[1];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) if (i != j) g.players[i].relation[j] = WAR;
    g.players[1].nature = TIDEWARDENS; g.players[3].nature = SUNFIELDERS;
    rival_card(&g, 2, &c);
    CHECK_MSG(strstr(c.wars, "Sunfielders") && strstr(c.wars, "Tidewardens"), "%s", c.wars);
}

// The star goes with the city, whoever holds it now.
static void a_captured_capital_keeps_its_star(void)
{
    world();
    settle_at(0, 12, 20);
    int theirs = settle_at(1, 30, 20);
    CityCard card;
    g.cities[theirs].owner = 0;
    city_card(&g, theirs, &card);
    CHECK_MSG(card.name[0] == '*', "%s", card.name);
}

int main(void)
{
    RUN(peace_has_a_price); RUN(a_new_war_costs_more_to_end); RUN(the_leader_cannot_buy_peace); RUN(peace_can_be_bought);
    RUN(who_is_losing_takes_peace_for_nothing); RUN(a_friend_joins_a_war); RUN(friends_have_reasons_to_refuse); RUN(words_fit_in_the_talk); RUN(one_war_at_a_time);
    RUN(only_asks_what_makes_sense); RUN(asking_is_free); RUN(a_rival_has_a_card);
    RUN(rivals_drop_a_quarrel_to_stop_a_ship); RUN(a_long_peace_does_not_last);
    RUN(gifts_win_friends); RUN(leaders_remember); RUN(war_comes_with_a_reason); RUN(borders_make_wars); RUN(allies_stand_together); RUN(friends_never_attack); RUN(gold_or_war); RUN(a_captured_capital_keeps_its_star); RUN(raiders_do_not_ask); RUN(a_league_leader_is_not_asked_for_gold); RUN(no_war_against_a_friend); RUN(a_gift_that_changes_nothing_is_not_taken); RUN(settling_too_close_annoys); RUN(the_warning_fits);
    RUN(a_rival_may_offer_an_alliance); RUN(feelings_differ_and_fade);
    return FINISH();
}
