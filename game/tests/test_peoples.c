// Peoples and what each is good at, and choosing who plays.
#include "world.h"
#include "../src/rules/caravan.h"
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

// --- Their own units ---

static void each_people_has_a_unit_of_its_own(void)
{
    int kinds = 0;
    world();
    for (int i = 0; i < PEOPLES; i++) {
        const OwnUnit *own = &OWN_UNIT[i];
        const UnitInfo *mine = &own->info, *common = &UNITS[own->type];
        CHECK(own->type < UNIT_TYPES && !(kinds >> own->type & 1));
        kinds |= 1 << own->type;
        CHECK(mine->tech == common->tech && mine->becomes == common->becomes && mine->range == common->range && strcmp(mine->name, common->name) && strlen(own->better));
        // Better than the common kind, and worse in nothing.
        CHECK(mine->attack >= common->attack && mine->defense >= common->defense && mine->moves >= common->moves && mine->cost <= common->cost);
        CHECK_MSG(mine->attack > common->attack || mine->defense > common->defense || mine->moves > common->moves || mine->cost < common->cost || own->more, "%s", mine->name);
        g.players[0].people = 1 + i;
        for (int t = 0; t < UNIT_TYPES; t++) CHECK(unit_info(&g, 0, t) == (t == own->type ? mine : &UNITS[t]) && unit_info(&g, 1, t) == &UNITS[t] && unit_info(&g, WILD, t) == &UNITS[t]);
    }
}

static void their_own_soldiers_fight_better(void)
{
    world();
    int spear = put(U_SPEARMAN, 0, 10, 10), stone = put(U_CATAPULT, 0, 10, 12), foe = put(U_SWORDSMAN, 1, 11, 10), c = settle_at(0, 20, 20);
    int holds = combat_defense_strength(&g, U_SWORDSMAN, g.units[spear].at), hits = combat_attack_strength(&g, stone, g.units[foe].at);
    CHECK(WITH(FROSTMERE, combat_defense_strength(&g, U_SWORDSMAN, g.units[spear].at)) > holds * (100 + TRAIT[STEADFAST].amount) / 100);
    CHECK(WITH(STONEKIN, combat_attack_strength(&g, stone, g.units[foe].at)) > hits);
    CHECK(WITH(ASHFOLK, unit_full_moves(&g, U_HORSEMAN, 0)) > UNITS[U_HORSEMAN].moves);
    CHECK(WITH(DUSKMARCH, city_item_cost(&g, c, ITEM_UNIT(U_KNIGHT))) < UNITS[U_KNIGHT].cost * (100 - TRAIT[DISCIPLINED].amount) / 100);
}

static void their_own_settlers_workers_and_caravans_do_more(void)
{
    world();
    g.players[0].people = 1 + SUNFIELDERS;
    int c = settle_at(0, 20, 20);
    CHECK(g.cities[c].population == 1 + HOMESTEAD_MORE && g.cities[settle_at(1, 30, 30)].population == 1);

    g.players[0].people = 1 + REEDFOLK;
    int w = put(U_WORKER, 0, 24, 20), other = put(U_WORKER, 1, 34, 30), turns = 0, common = 0;
    unit_order(&g, w, ORDER_IMPROVE), unit_order(&g, other, ORDER_IMPROVE);
    g.players[1].human = 1;                         // so that nobody sends its worker elsewhere
    for (int i = 0; i < 6; i++) { game_end_turn(&g); turns += !g.tiles[20][24].improved, common += !g.tiles[30][34].improved; }
    CHECK_MSG(turns == common - DIKE_MORE, "%d turns, others %d", turns, common);

    world();
    int home = settle_at(0, 10, 20), far = settle_at(0, 22, 20), pays = caravan_pays(&g, 0, home, far);
    CHECK(pays && WITH(TIDEWARDENS, caravan_pays(&g, 0, home, far)) == pays * (100 + CONVOY_MORE) / 100);
}

static void whoever_seizes_them_gets_the_common_kind(void)
{
    world();
    g.players[0].people = 1 + REEDFOLK, g.players[1].people = 1 + ASHFOLK;
    int w = put(U_WORKER, 0, 24, 20);
    CHECK(!strcmp(unit_of(&g, &g.units[w])->name, "Dike Builders"));
    g.units[w].owner = 1;
    CHECK(!strcmp(unit_of(&g, &g.units[w])->name, "Workers"));
}

static void each_people_has_a_building_of_its_own(void)
{
    int kinds = 0;
    world();
    for (int i = 0; i < PEOPLES; i++) {
        const OwnBuilding *own = &OWN_BUILDING[i];
        const BuildingInfo *mine = &own->info, *common = &BUILDINGS[own->type];
        CHECK(own->type < BUILDING_TYPES && !(kinds >> own->type & 1));
        kinds |= 1 << own->type;
        CHECK(strcmp(mine->name, common->name) && strlen(own->better) && mine->upkeep == common->upkeep && mine->cost <= common->cost);
        CHECK_MSG(mine->cost < common->cost || mine->tech != common->tech || own->more, "%s", mine->name);
        g.players[0].people = 1 + i;
        for (int b = 0; b < BUILDING_TYPES; b++) CHECK(building_info(&g, 0, b) == (b == own->type ? mine : &BUILDINGS[b]) && building_info(&g, 1, b) == &BUILDINGS[b]);
    }
}

static void their_own_buildings_do_more(void)
{
    world();
    int c = settle_at(0, 20, 20), spear = put(U_SPEARMAN, 0, 20, 20), gold, science, more, learned;
    City *city = &g.cities[c];
    CHECK(WITH(STONEKIN, city_item_cost(&g, c, ITEM_BUILDING(B_WORKSHOP))) < BUILDINGS[B_WORKSHOP].cost && WITH(REEDFOLK, city_item_cost(&g, c, ITEM_BUILDING(B_AQUEDUCT))) < BUILDINGS[B_AQUEDUCT].cost);
    g.players[0].techs = 1u << K_BRONZE;
    CHECK(WITH(ASHFOLK, city_can_make(&g, c, ITEM_BUILDING(B_MONUMENT))) && !city_can_make(&g, c, ITEM_BUILDING(B_MONUMENT)));

    city->trade = 100;
    city->buildings = 1 << B_MARKET | 1 << B_TEMPLE;
    g.players[0].people = 1 + STONEKIN;                 // a merchant too, with a common Market
    money(&gold, &science);
    g.players[0].people = 1 + TIDEWARDENS;
    city->trade = 100;
    money(&more, &learned);
    CHECK_MSG(more > gold && learned == science, "%d %d", more, gold);
    g.players[0].people = 1 + REEDFOLK;                 // a scholar too, with a common Temple
    city->trade = 100;
    money(&gold, &science);
    g.players[0].people = 1 + OAKHOLDERS;
    city->trade = 100;
    money(&more, &learned);
    CHECK_MSG(more == gold && learned > science, "%d %d", learned, science);

    // Both Oakholders and Frostmere are steadfast; only the walls differ.
    city->buildings = 1 << B_WALLS;
    CHECK(WITH(FROSTMERE, combat_defense_full(&g, U_SWORDSMAN, city->center, -1)) > WITH(OAKHOLDERS, combat_defense_full(&g, U_SWORDSMAN, city->center, -1)));
    CHECK(g.units[spear].active);
}

static int left_after_growing(int people, int building)
{
    world();
    g.players[0].people = 1 + people;
    int c = settle_at(0, 20, 20);
    g.cities[c].buildings = building;
    g.cities[c].trade = 1000;
    g.cities[c].food = city_store_size(&g, &g.cities[c]);
    city_take_turn(&g, c);
    return g.cities[c].food_store;
}

static int wins_when_made(int people)
{
    world();
    g.players[0].people = 1 + people;
    int c = settle_at(0, 20, 20);
    g.cities[c].buildings = 1 << B_BARRACKS;
    g.cities[c].item = ITEM_UNIT(U_WARRIOR);
    g.cities[c].build_store = 200;
    city_produce(&g, c);
    for (int i = 0; i < g.unit_count; i++) if (g.units[i].active && g.units[i].type == U_WARRIOR) return unit_wins(&g.units[i]);
    return -1;
}

static void their_own_granary_keeps_more_and_barracks_train_harder(void)
{
    int common = left_after_growing(REEDFOLK, 1 << B_GRANARY), sun = left_after_growing(SUNFIELDERS, 1 << B_GRANARY);
    CHECK_MSG(common > 0 && sun > common, "%d, others %d", sun, common);
    int usual = wins_when_made(FROSTMERE), shadow = wins_when_made(DUSKMARCH);
    CHECK_MSG(usual == VETERAN_WINS && shadow == ELITE_WINS, "%d, others %d", shadow, usual);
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
    RUN(builders_and_settlers_get_more_done); RUN(the_new_ones_grow_or_arm_for_less); 
    RUN(each_people_has_a_unit_of_its_own); RUN(their_own_soldiers_fight_better); RUN(their_own_settlers_workers_and_caravans_do_more); RUN(whoever_seizes_them_gets_the_common_kind);
    RUN(each_people_has_a_building_of_its_own); RUN(their_own_buildings_do_more); RUN(their_own_granary_keeps_more_and_barracks_train_harder);
    RUN(players_get_the_peoples_they_chose); RUN(the_map_stays_the_same);
    RUN(cities_are_named_after_their_people);
    return FINISH();
}
