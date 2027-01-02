// The hints of a first game: when each comes, and how they are turned off.
#include "world.h"

#include "../src/view/seats.h"
#include "../src/view/settings.h"
#include "../src/view/tips.h"

static Player p;

static void frames(Input in, int more)
{
    player_update(&p, &g, in, 1 / 60.0f);
    for (int i = 0; i < more; i++) player_update(&p, &g, (Input){0}, 1 / 60.0f);
}
static void press(Input in) { frames(in, 40); }
static void quiet(void) { for (int i = 0; i < 20 && p.tip; i++) press((Input){.a = true}); }

static void begin(bool hints)
{
    world();
    settings = (Settings){.hints = hints};
    g.players[1].relation[0] = g.players[0].relation[1] = UNMET;
}

static void the_first_settler_is_told_what_to_do(void)
{
    begin(true);
    int settler = put(U_SETTLER, 0, 20, 20);
    player_start(&p, &g);
    press((Input){0});
    CHECK(p.tip == TIP_FOUND && g.units[settler].at.x == 20);
    frames((Input){.a = true}, 0);
    CHECK(!p.tip && p.screen == SCREEN_MAP);                    // that A only closed the hint
    press((Input){0});
    CHECK(!p.tip);                                              // once is enough
}

static void nothing_moves_under_a_hint(void)
{
    begin(true);
    put(U_SETTLER, 0, 20, 20);
    player_start(&p, &g);
    press((Input){0});
    frames((Input){.dir = {1, 0}}, 3);
    CHECK(p.tip == TIP_FOUND && !p.plan.count);
    CHECK(!player_update(&p, &g, (Input){.start = true}, 1 / 60.0f) && !p.tip);     // nor does the turn end
}

// Someone who presses A as the hint appears has not read it.
static void a_hint_cannot_be_missed(void)
{
    begin(true);
    put(U_SETTLER, 0, 20, 20);
    player_start(&p, &g);
    frames((Input){0}, 1);
    frames((Input){.a = true}, 0);
    CHECK(p.tip == TIP_FOUND);
}

static void one_button_ends_them_all(void)
{
    begin(true);
    put(U_SETTLER, 0, 20, 20);
    player_start(&p, &g);
    press((Input){0});
    frames((Input){.z = true}, 0);
    CHECK(!p.tip && !settings.hints && p.news_count);           // and says how to get them back
    settle_at(0, 30, 30);
    player_start(&p, &g);
    press((Input){.start = true});
    CHECK(!p.tip);
}

static void none_come_when_they_are_off(void)
{
    begin(false);
    put(U_SETTLER, 0, 20, 20);
    player_start(&p, &g);
    press((Input){0});
    CHECK(!p.tip);
}

static void the_menu_brings_them_back(void)
{
    begin(false);
    settings.told[0] = 0xFFFF;
    settle_at(0, 20, 20);
    player_start(&p, &g);
    g.cities[0].item = ITEM_WEALTH;
    p.screen = SCREEN_GAME;
    press((Input){0});
    int row = 0;
    while (row < p.menu.count - 1 && p.menu.lines[row].value != GAME_HINTS) row++;
    CHECK(p.menu.lines[row].value == GAME_HINTS && strstr(p.menu.lines[row].text, "Off") && p.menu.count <= MENU_ROWS);
    p.menu.at = row;
    press((Input){.a = true});
    CHECK(settings.hints && !settings.told[0] && strstr(p.menu.lines[row].text, "On") && strstr(p.menu.foot, "change"));
    settings.told[0] = 0xFFFF;
    tips_start();                                               // as a new game does
    CHECK(!settings.told[0]);
}

static void screens_explain_themselves(void)
{
    begin(true);
    int city = settle_at(0, 20, 20);
    player_start(&p, &g);
    quiet();
    p.city = city, p.screen = SCREEN_CITY;
    press((Input){0});
    CHECK(p.tip == TIP_CITY);
    press((Input){.a = true});
    CHECK(!p.tip && p.screen == SCREEN_CITY && g.cities[city].item == ITEM_NONE);
    crowd(city, 9);
    press((Input){0});
    CHECK(p.tip == TIP_GROW);                                   // now that a house could go up too
    quiet();
    p.screen = SCREEN_RESEARCH;
    press((Input){0});
    CHECK(p.tip == TIP_STUDY);
}

// Up is no choice yet in a small town.
static void growing_waits_for_a_choice(void)
{
    begin(true);
    int city = settle_at(0, 20, 20);
    player_start(&p, &g);
    quiet();
    p.city = city, p.screen = SCREEN_CITY;
    press((Input){0});
    press((Input){.a = true});
    CHECK(!p.tip);
}

static void workers_and_soldiers_have_their_own(void)
{
    begin(true);
    settle_at(0, 20, 20);
    g.cities[0].item = ITEM_WEALTH;
    put(U_WARRIOR, 0, 25, 25);
    player_start(&p, &g);
    press((Input){0});
    CHECK(p.tip == TIP_MOVE);
    begin(true);
    settle_at(0, 20, 20);
    g.cities[0].item = ITEM_WEALTH;
    put(U_WORKER, 0, 25, 25);
    player_start(&p, &g);
    press((Input){0});
    CHECK(p.tip == TIP_WORK);
}

// Someone who carries on an old game is not buried in them.
static void one_a_turn_about_the_realm(void)
{
    begin(true);
    settle_at(0, 20, 20);
    settle_at(0, 30, 20);
    g.cities[0].item = g.cities[1].item = ITEM_WEALTH;
    g.turn = 41;
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    settle_at(1, 40, 40);
    player_start(&p, &g);
    unsigned seen = 0;
    for (int turn = 0; turn < 8; turn++, g.turn++) {
        int now = 0;
        for (int i = 0; i < 12; i++) {
            press((Input){0});
            if (p.screen != SCREEN_MAP) { p.learned[0] = 0; p.screen = SCREEN_MAP; }
            if (p.tip >= TIP_BORDERS) now++;
            if (p.tip) seen |= 1u << p.tip;
            if (p.tip) press((Input){.a = true});
        }
        CHECK_MSG(now <= 1, "turn %d: %d", g.turn, now);
    }
    CHECK(seen >> TIP_BORDERS & 1 && seen >> TIP_WAR & 1 && seen >> TIP_MET & 1 && seen >> TIP_WIN & 1);
}

static void a_full_city_is_explained(void)
{
    begin(true);
    int city = settle_at(0, 20, 20);
    g.cities[city].item = ITEM_WEALTH;
    settings.told[0] = (uint16_t)~(1u << TIP_FULL);
    player_start(&p, &g);
    press((Input){0});
    CHECK(!p.tip);
    g.cities[city].population = CONTENT_BASE;
    press((Input){0});
    CHECK(p.tip == TIP_FULL);
}

// People who share a machine each get their own.
static void everyone_learns_for_themselves(void)
{
    begin(true);
    g.players[1].human = 1;
    put(U_SETTLER, 0, 20, 20);
    put(U_SETTLER, 1, 30, 30);
    player_start(&p, &g);
    press((Input){0});
    quiet();
    g.now = 1;
    player_start(&p, &g);
    press((Input){0});
    CHECK(p.tip == TIP_FOUND);
}

static void the_words_fit(void)
{
    TipCard card;
    for (int tip = TIP_NONE + 1; tip < TIPS; tip++) {
        tip_card(&card, tip);
        CHECK_MSG(card.count && !card.cut && card.title[0], "%d: %s", tip, card.title);
    }
    CHECK(TIPS <= 16);                                          // a bit for each in the settings
}

int main(void)
{
    RUN(the_first_settler_is_told_what_to_do); RUN(nothing_moves_under_a_hint); RUN(a_hint_cannot_be_missed); RUN(one_button_ends_them_all); RUN(none_come_when_they_are_off);
    RUN(the_menu_brings_them_back); RUN(screens_explain_themselves); RUN(growing_waits_for_a_choice); RUN(workers_and_soldiers_have_their_own);
    RUN(one_a_turn_about_the_realm); RUN(a_full_city_is_explained); RUN(everyone_learns_for_themselves); RUN(the_words_fit);
    return FINISH();
}
