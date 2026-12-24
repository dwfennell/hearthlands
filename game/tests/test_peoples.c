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
    CHECK(more == gold + 50 * PEOPLE[TIDEWARDENS].amount / 100 && learned == science);
    g.players[0].people = 1 + OAKHOLDERS;
    money(&more, &learned);
    CHECK(more == gold && learned == science + 50 * PEOPLE[OAKHOLDERS].amount / 100);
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

static void builders_and_diggers_are_quicker(void)
{
    world();
    int c = settle_at(0, 20, 20);
    g.cities[c].production = 100;
    CHECK(WITH(STONEKIN, city_production(&g, &g.cities[c])) == city_production(&g, &g.cities[c]) + PEOPLE[STONEKIN].amount);
    for (int people = 0; people < 2; people++) {
        world();
        if (people) g.players[0].people = 1 + SUNFIELDERS;
        int w = put(U_WORKER, 0, 10, 10), turns = 0;
        unit_order(&g, w, ORDER_IMPROVE);
        while (!g.tiles[10][10].improved && turns < 9) { units_refresh(&g); turns++; }
        CHECK(turns == IMPROVE_TURNS - (people ? PEOPLE[SUNFIELDERS].amount : 0));
    }
}

static void each_people_is_good_at_something(void)
{
    int kinds = 0;
    for (int i = 0; i < PEOPLES; i++) {
        CHECK(PEOPLE[i].amount > 0 && PEOPLE[i].bonus != BONUS_NONE && strlen(PEOPLE[i].good_at) > 0);
        kinds |= 1 << PEOPLE[i].bonus;
    }
    CHECK(__builtin_popcount(kinds) == PEOPLES);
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
    RUN(each_people_is_good_at_something); RUN(merchants_and_scholars_earn_more); RUN(fighters_hit_or_hold_harder);
    RUN(builders_and_diggers_are_quicker); RUN(players_get_the_peoples_they_chose); RUN(the_map_stays_the_same);
    RUN(cities_are_named_after_their_people);
    return FINISH();
}
