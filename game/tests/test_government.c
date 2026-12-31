// How a player rules: what each government gives, what it takes, and changing it.
#include "world.h"
#include "../src/rules/government.h"
#include "../src/view/menu.h"
#include "../src/view/player.h"
#include "../src/view/tree.h"

static int a;

static void one_city(void)
{
    world();
    a = settle_at(0, 12, 12);
    settle_at(1, 32, 32);
    g.players[0].techs = g.players[1].techs = ~0u;
}

static void rule(int player, int government) { g.players[player].government = government; }
static void take_turn(void) { city_produce(&g, a); player_take_turn(&g, 0); }

static void everyone_starts_as_a_chiefdom(void)
{
    world();
    CHECK(government_of(&g, 0) == GOV_CHIEFDOM && !government_unrest(&g, 0));
    for (int e = 0; e < EFFECTS; e++) CHECK(government_percent(&g, 0, e) == 0);
    CHECK(government_free_units(&g, 0) == FREE_UNITS);
    for (int i = 0; i < GOVERNMENTS; i++) CHECK(!government_can_change(&g, 0, i));      // nothing learned yet
    g.players[0].techs = 1u << GOVERNMENT[GOV_REPUBLIC].tech;
    CHECK(government_can_change(&g, 0, GOV_REPUBLIC) && !government_can_change(&g, 0, GOV_MONARCHY) && !government_can_change(&g, 0, GOV_CHIEFDOM));
}

static void a_change_costs_two_turns(void)
{
    one_city();
    g.cities[a].trade = 40;
    g.cities[a].production = 10;
    city_set_item(&g, a, ITEM_BUILDING(B_UNIVERSITY));
    int turns = city_turns_to_make(&g, a, ITEM_BUILDING(B_UNIVERSITY));
    CHECK(government_change(&g, 0, GOV_REPUBLIC) && government_unrest(&g, 0));
    CHECK(city_turns_to_make(&g, a, ITEM_BUILDING(B_UNIVERSITY)) == turns + UNREST_TURNS);
    CHECK(!government_can_change(&g, 0, GOV_MONARCHY) && !government_change(&g, 0, GOV_MONARCHY));     // one at a time
    int gold = g.players[0].gold;
    for (int i = 0; i < UNREST_TURNS; i++) {
        CHECK(government_of(&g, 0) == GOV_CHIEFDOM);
        take_turn();
        CHECK(g.cities[a].build_store == 0 && g.players[0].science == 0);
    }
    CHECK(g.players[0].gold > gold);                        // people still pay
    CHECK(government_of(&g, 0) == GOV_REPUBLIC && !government_unrest(&g, 0));
    take_turn();
    CHECK(g.cities[a].build_store > 0 && g.players[0].science > 0);
}

static void wealth_waits_too(void)
{
    one_city();
    g.cities[a].production = 40;
    g.cities[a].trade = 0;
    g.cities[a].item = ITEM_WEALTH;
    government_change(&g, 0, GOV_COUNCIL);
    int gold = g.players[0].gold;
    city_produce(&g, a);
    CHECK(g.players[0].gold == gold);
}

static void a_monarchy_is_for_war(void)
{
    one_city();
    int u = put(U_KNIGHT, 0, 20, 20), v = put(U_KNIGHT, 1, 21, 20);
    int attack = combat_attack_strength(&g, u, (Point){21, 20}), defense = combat_defense_strength(&g, U_KNIGHT, (Point){20, 20});
    int theirs = combat_attack_strength(&g, v, (Point){20, 20});
    rule(0, GOV_MONARCHY);
    CHECK(combat_attack_strength(&g, u, (Point){21, 20}) == attack * (100 + MONARCHY_FIGHT) / 100);
    CHECK(combat_defense_strength(&g, U_KNIGHT, (Point){20, 20}) == defense * (100 + MONARCHY_FIGHT) / 100);
    CHECK(combat_attack_strength(&g, v, (Point){20, 20}) == theirs);
}

static void rates(int government, int *gold, int *science)
{
    rule(0, government);
    g.cities[a].trade = 200;
    player_take_turn(&g, 0);
    *gold = g.players[0].gold_rate;
    *science = g.players[0].science_rate;
}

static void each_has_its_price(void)
{
    int gold, science, gold2, science2;
    one_city();
    rates(GOV_CHIEFDOM, &gold, &science);
    rates(GOV_MONARCHY, &gold2, &science2);
    CHECK(gold2 == gold && science2 == science * (100 - MONARCHY_SCIENCE) / 100);
    rates(GOV_REPUBLIC, &gold2, &science2);
    CHECK_MSG(gold2 == gold * (100 + REPUBLIC_TRADE) / 100 && science2 == science * (100 + REPUBLIC_TRADE) / 100, "%d %d, %d %d", gold, gold2, science, science2);
    rates(GOV_COUNCIL, &gold2, &science2);
    CHECK(gold2 == gold * (100 - COUNCIL_GOLD) / 100 && science2 == science);
    g.cities[a].production = 100;
    int made = city_production(&g, &g.cities[a]);
    rule(0, GOV_CHIEFDOM);
    CHECK(made == city_production(&g, &g.cities[a]) + COUNCIL_PRODUCTION);
}

static void a_republic_pays_every_soldier(void)
{
    int gold, less, science;
    one_city();
    rates(GOV_REPUBLIC, &gold, &science);
    for (int i = 0; i < 3; i++) put(U_ARCHER, 0, 20 + i, 20);
    rates(GOV_REPUBLIC, &less, &science);
    CHECK(less == gold - 3);
    rates(GOV_CHIEFDOM, &less, &science);
    for (int i = 0; i < 3; i++) unit_remove(&g, g.unit_count - 1 - i);
    rates(GOV_CHIEFDOM, &gold, &science);
    CHECK(less == gold - (3 - FREE_UNITS));
}

static void the_modern_three_go_further(void)
{
    int gold, science, gold2, science2;
    one_city();
    rates(GOV_CHIEFDOM, &gold, &science);
    rates(GOV_DEMOCRACY, &gold2, &science2);
    CHECK_MSG(gold2 == gold * (100 + DEMOCRACY_TRADE) / 100 && science2 == science * (100 + DEMOCRACY_TRADE) / 100, "%d %d, %d %d", gold, science, gold2, science2);
    CHECK(government_free_units(&g, 0) == 0 && government_percent(&g, 0, EFFECT_FIGHT) == -DEMOCRACY_FIGHT);
    rule(0, GOV_COMMUNISM);
    CHECK(government_free_units(&g, 0) == LARGE_ARMY && LARGE_ARMY > FREE_UNITS && government_percent(&g, 0, EFFECT_PRODUCTION) > COUNCIL_PRODUCTION);
    CHECK(government_percent(&g, 0, EFFECT_GOLD) == -COMMUNISM_GOLD);
    rule(0, GOV_FASCISM);
    CHECK(government_free_units(&g, 0) == LARGE_ARMY && government_percent(&g, 0, EFFECT_FIGHT) > MONARCHY_FIGHT && government_percent(&g, 0, EFFECT_SCIENCE) == -FASCISM_SCIENCE);
}

static void people_choose_on_a_screen(void)
{
    Player p;
    Menu m = {0};
    one_city();
    player_start(&p, &g);
    g.players[0].techs = 1u << K_IRON | 1u << K_PHILOSOPHY;
    menu_game(&m, &g);
    int line = -1;
    for (int i = 0; i < m.count; i++) if (m.lines[i].value == GAME_GOVERNMENT) line = i;
    CHECK(line >= 0 && strstr(m.lines[line].text, "Chiefdom"));
    menu_clear(&m, "");
    menu_government(&m, &g);
    CHECK(m.count == GOVERNMENTS && strstr(m.lines[GOV_COUNCIL].text, "Guilds") && !m.lines[GOV_COUNCIL].on && m.lines[GOV_REPUBLIC].on);
    p.screen = SCREEN_GOVERNMENT;
    p.menu.at = GOV_REPUBLIC;
    player_update(&p, &g, (Input){.a = true}, 0.02f);
    CHECK(government_unrest(&g, 0) && p.news_count);
    menu_game(&m, &g);
    CHECK(strstr(m.lines[line].text, "Republic") && strstr(m.lines[line].text, "2 turns"));
    char words[MENU_WIDTH + 2];
    CHECK(research_words(&g, words, sizeof words) && strstr(words, "Unrest"));
    for (int i = 0; i < UNREST_TURNS; i++) { g.event_count = 0; player_take_turn(&g, 0); }
    p.news_count = 0;
    player_news(&p, &g);
    bool told = false;
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "Republic") != NULL;
    CHECK(told);
}

static void a_new_way_to_rule_is_announced(void)
{
    Player p;
    one_city();
    player_start(&p, &g);
    g.event_count = 0;
    event_add(&g, (Event){.kind = EVENT_TECH, .who = 0, .other = NOBODY, .what = K_PHILOSOPHY});
    player_news(&p, &g);
    bool told = false;
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "Republic") != NULL;
    CHECK(told);
}

static void the_words_say_the_right_numbers(void)
{
    char number[8];
    TreeText t;
    world();
#define SAYS(words, n) (snprintf(number, sizeof number, "%d%%", n), strstr(words, number) != NULL)
    CHECK(SAYS(GOVERNMENT[GOV_MONARCHY].good, MONARCHY_FIGHT) && SAYS(GOVERNMENT[GOV_MONARCHY].bad, MONARCHY_SCIENCE));
    CHECK(SAYS(GOVERNMENT[GOV_REPUBLIC].good, REPUBLIC_TRADE));
    CHECK(SAYS(GOVERNMENT[GOV_COUNCIL].good, COUNCIL_PRODUCTION) && SAYS(GOVERNMENT[GOV_COUNCIL].bad, COUNCIL_GOLD));
    CHECK(SAYS(GOVERNMENT[GOV_DEMOCRACY].good, DEMOCRACY_TRADE) && SAYS(GOVERNMENT[GOV_DEMOCRACY].bad, DEMOCRACY_FIGHT));
    CHECK(SAYS(GOVERNMENT[GOV_COMMUNISM].good, COMMUNISM_PRODUCTION) && SAYS(GOVERNMENT[GOV_COMMUNISM].bad, COMMUNISM_GOLD));
    CHECK(SAYS(GOVERNMENT[GOV_FASCISM].good, FASCISM_FIGHT) && SAYS(GOVERNMENT[GOV_FASCISM].bad, FASCISM_SCIENCE));
    for (int i = 1; i < GOVERNMENTS; i++) {
        bool found = false;
        char first[MENU_WIDTH] = "";
        snprintf(first, sizeof first, "%.*s", (int)strcspn(GOVERNMENT[i].good, ","), GOVERNMENT[i].good);
        tree_describe(&t, &g, GOVERNMENT[i].tech);
        for (int n = 0; n < TREE_LINES; n++) found |= strstr(t.lines[n], GOVERNMENT[i].name) && strstr(t.lines[n], first);
        CHECK_MSG(found, "%s", GOVERNMENT[i].name);
        CHECK(strlen(GOVERNMENT[i].name) + strlen(GOVERNMENT[i].good) + 2 <= MENU_WIDTH && strlen(GOVERNMENT[i].bad) + 6 <= MENU_WIDTH);
    }
}

static void rivals_change_when_it_pays(void)
{
    int seen[GOVERNMENTS] = {0}, changes = 0, games = 0;
    // Fascism is rare, about one rival in 24, so it takes as many games as it takes, within reason.
    for (int seed = 1; seed <= 6 || (seed <= 30 && !(seen[GOV_DEMOCRACY] && seen[GOV_COMMUNISM] && seen[GOV_FASCISM])); seed++) {
        games++;
        game_setup(&g, seed, 4, 1);
        g.players[0].human = 0;
        while (!g.win_kind && g.turn < 170) {
            int before[4];
            for (int p = 0; p < 4; p++) before[p] = g.players[p].government;
            game_end_turn(&g);
            for (int p = 0; p < 4; p++) changes += before[p] != g.players[p].government;
        }
        for (int p = 0; p < 4; p++) seen[g.players[p].government]++;
    }
    CHECK_MSG(seen[GOV_DEMOCRACY] && seen[GOV_COMMUNISM] && seen[GOV_FASCISM] && seen[GOV_CHIEFDOM] < games, "%d %d %d %d %d %d %d", seen[0], seen[1], seen[2], seen[3], seen[4], seen[5], seen[6]);
    CHECK_MSG(changes >= games * 3 && changes < games * 20, "%d", changes);        // neither stuck nor fickle
}

int main(void)
{
    RUN(everyone_starts_as_a_chiefdom); RUN(a_change_costs_two_turns); RUN(wealth_waits_too); RUN(a_monarchy_is_for_war);
    RUN(each_has_its_price); RUN(a_republic_pays_every_soldier); RUN(the_modern_three_go_further); RUN(people_choose_on_a_screen); RUN(a_new_way_to_rule_is_announced);
    RUN(the_words_say_the_right_numbers); RUN(rivals_change_when_it_pays);
    return FINISH();
}
