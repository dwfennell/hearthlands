// Peoples and what each is good at, and choosing who plays.
#include "world.h"
#include "../src/view/names.h"

// Compares one number for a player with no people and for the same player with one.
#define WITH(people_, number) ({ g.players[0].people = 1 + (people_); int with_ = (number); g.players[0].people = 0; with_; })

static void money(int *gold, int *science)
{
    g.players[0].gold = g.players[0].science = 0;
    player_take_turn(&g, 0);
    *gold = g.players[0].gold_rate;
    *science = g.players[0].science_rate;
}

static void merchants_and_scholars_earn_more(void)
{
    world();
    int c = settle_at(0, 20, 20), gold, science, more, learned;
    g.cities[c].trade = 100;
    money(&gold, &science);
    g.players[0].people = 1 + TIDEWARDENS;
    money(&more, &learned);
    CHECK(more == gold + 50 * TRAIT[MERCHANT].amount / 100 && learned == science);
    g.players[0].people = 1 + OAKHOLDERS;
    money(&more, &learned);
    CHECK(more == gold && learned == science + 50 * TRAIT[SCHOLARLY].amount / 100);
}

static void fighters_hit_or_hold_harder(void)
{
    world();
    int mine = put(U_SPEARMAN, 0, 10, 10), theirs = put(U_SPEARMAN, 1, 11, 10);
    int attack = combat_attack_strength(&g, mine, g.units[theirs].at), defense = combat_defense_strength(&g, U_SPEARMAN, g.units[mine].at);
    CHECK(WITH(ASHFOLK, combat_attack_strength(&g, mine, g.units[theirs].at)) > attack);
    CHECK(WITH(ASHFOLK, combat_defense_strength(&g, U_SPEARMAN, g.units[mine].at)) == defense);
    CHECK(WITH(FROSTMERE, combat_defense_strength(&g, U_SPEARMAN, g.units[mine].at)) > defense);
    CHECK(WITH(FROSTMERE, combat_attack_strength(&g, mine, g.units[theirs].at)) == attack);
    CHECK(WITH(FROSTMERE, combat_defense_strength(&g, U_SPEARMAN, g.units[theirs].at)) == combat_defense_strength(&g, U_SPEARMAN, g.units[theirs].at));
}

static void builders_and_settlers_get_more_done(void)
{
    world();
    int c = settle_at(0, 20, 20);
    g.cities[c].production = 100;
    CHECK(WITH(STONEKIN, city_production(&g, &g.cities[c])) == city_production(&g, &g.cities[c]) + TRAIT[INDUSTRIOUS].amount);
    int less = 100 - TRAIT[PIONEERING].amount;
    CHECK(WITH(SUNFIELDERS, city_item_cost(&g, c, ITEM_UNIT(U_SETTLER))) == UNITS[U_SETTLER].cost * less / 100 && less < 100);
    CHECK(WITH(SUNFIELDERS, city_item_cost(&g, c, ITEM_UNIT(U_WORKER))) == UNITS[U_WORKER].cost * less / 100);
    CHECK(WITH(SUNFIELDERS, city_item_cost(&g, c, ITEM_UNIT(U_WARRIOR))) == UNITS[U_WARRIOR].cost);
}

static void the_new_ones_grow_or_arm_for_less(void)
{
    world();
    int c = settle_at(0, 20, 20), need = city_store_size(&g, &g.cities[c]);
    CHECK(WITH(REEDFOLK, city_store_size(&g, &g.cities[c])) == need * (100 - TRAIT[FERTILE].amount) / 100);
    CHECK(WITH(DUSKMARCH, city_store_size(&g, &g.cities[c])) == need);
    int less = 100 - TRAIT[DISCIPLINED].amount;
    CHECK(WITH(DUSKMARCH, city_item_cost(&g, c, ITEM_UNIT(U_SPEARMAN))) == UNITS[U_SPEARMAN].cost * less / 100 && less < 100);
    CHECK(WITH(DUSKMARCH, city_item_cost(&g, c, ITEM_UNIT(U_SETTLER))) == UNITS[U_SETTLER].cost && WITH(DUSKMARCH, city_item_cost(&g, c, ITEM_UNIT(U_GALLEY))) == UNITS[U_GALLEY].cost);
}

// Every trait leads one people and is the second of another, so none is left out and no two peoples are alike.
static void each_people_has_two_traits(void)
{
    int first = 0, second = 0;
    for (int i = 0; i < PEOPLES; i++) {
        const uint8_t *has = PEOPLE[i].traits;
        CHECK(has[0] < TRAITS && has[1] < TRAITS && has[0] != has[1]);
        first |= 1 << has[0], second |= 1 << has[1];
        for (int k = 0; k < i; k++) CHECK((1 << has[0] | 1 << has[1]) != (1 << PEOPLE[k].traits[0] | 1 << PEOPLE[k].traits[1]));
    }
    CHECK(first == (1 << TRAITS) - 1);
    CHECK_MSG(second == (1 << TRAITS) - 1, "second traits: %x", second);
    for (int i = 0; i < TRAITS; i++) CHECK(TRAIT[i].amount > 0 && strlen(TRAIT[i].good_at) > 0 && strlen(TRAIT[i].way) > 0);
}

static void both_traits_count_and_no_others(void)
{
    world();
    for (int i = 0; i < PEOPLES; i++)
        for (int t = 0; t < TRAITS; t++) {
            bool has = PEOPLE[i].traits[0] == t || PEOPLE[i].traits[1] == t;
            CHECK(WITH(i, player_trait(&g, 0, t)) == (has ? TRAIT[t].amount : 0));
        }
    CHECK(player_trait(&g, 0, FIERCE) == 0);                // nobody in particular, as in games from before peoples
}

static void players_get_the_peoples_they_chose(void)
{
    GameSetup s = {.seed = 5, .players = 4, .difficulty = 2, .world = WORLD_LAND, .people = {STONEKIN, ANYONE, ASHFOLK, ANYONE}};
    for (s.seed = 1; s.seed < 40; s.seed++) {
        game_setup_with(&g, &s);
        CHECK(g.players[0].people == 1 + STONEKIN && g.players[2].people == 1 + ASHFOLK && g.difficulty == 2);
        int seen = 0;
        for (int p = 0; p < 4; p++) { CHECK(g.players[p].people > 0 && g.players[p].nature == g.players[p].people - 1); seen |= 1 << g.players[p].people; }
        CHECK(__builtin_popcount(seen) == 4);               // nobody meets themselves
    }
}

// The people chosen must not change the land or where anyone starts.
static void the_map_stays_the_same(void)
{
    static Game other;
    GameSetup s = {.seed = 9, .players = 4, .difficulty = 1, .world = WORLD_ISLANDS, .people = {FROSTMERE, OAKHOLDERS, ANYONE, ANYONE}};
    game_setup_with(&g, &s);
    game_setup_world(&other, 9, 4, 1, WORLD_ISLANDS);
    CHECK(!memcmp(g.tiles, other.tiles, sizeof g.tiles) && !memcmp(g.units, other.units, sizeof g.units));
}

static void cities_are_named_after_their_people(void)
{
    world();
    int c = settle_at(0, 20, 20);
    const char *old = city_name(&g, c);
    CHECK(!strcmp(old, "Hearthome"));                       // as games from before peoples were chosen
    const char *seen[PEOPLES];
    for (int i = 0; i < PEOPLES; i++) {
        g.players[0].people = 1 + i;
        seen[i] = city_name(&g, c);
        for (int k = 0; k < i; k++) CHECK(strcmp(seen[i], seen[k]));
    }
}

int main(void)
{
    RUN(each_people_has_two_traits); RUN(both_traits_count_and_no_others); RUN(merchants_and_scholars_earn_more); RUN(fighters_hit_or_hold_harder);
    RUN(builders_and_settlers_get_more_done); RUN(the_new_ones_grow_or_arm_for_less); RUN(players_get_the_peoples_they_chose); RUN(the_map_stays_the_same);
    RUN(cities_are_named_after_their_people);
    return FINISH();
}
