// The late technologies, and the buildings that come with them.
#include "world.h"
#include "../src/view/menu.h"
#include "../src/view/save_format.h"
#include "../src/view/slots.h"

static int city;
static void know(int tech) { tech_learn(&g, 0, tech); }

static void town(void)
{
    world();
    city = settle_at(0, 20, 20);
    crowd(city, 6);
}

static void every_technology_and_building_has_its_own_place(void)
{
    town();
    for (int t = 0; t < TECHS; t++) {
        CHECK(!tech_known(&g, 0, t) && tech_count(&g, 0) == t);
        know(t);
        CHECK(tech_known(&g, 0, t) && !tech_known(&g, 1, t) && tech_count(&g, 0) == t + 1);
    }
    City c = {0};
    for (int b = 0; b < BUILDING_TYPES; b++) { CHECK(!city_has(&c, b)); city_add(&c, b); CHECK(city_has(&c, b)); }
    for (int b = 0; b < BUILDING_TYPES; b++) {
        city_lose(&c, b);
        for (int o = 0; o < BUILDING_TYPES; o++) CHECK(city_has(&c, o) == (o > b));
    }
}

static void an_exchange_follows_a_bank_and_a_lab_a_university(void)
{
    static const uint8_t PAIRS[][3] = {{B_EXCHANGE, B_BANK, K_ECONOMICS}, {B_LAB, B_UNIVERSITY, K_COMPUTERS}};
    for (int i = 0; i < 2; i++) {
        town();
        int item = ITEM_BUILDING(PAIRS[i][0]);
        know(PAIRS[i][2]);
        CHECK(city_lacks(&g, city, item) && !city_can_make(&g, city, item));
        city_add(&g.cities[city], PAIRS[i][1]);
        CHECK(!city_lacks(&g, city, item) && city_can_make(&g, city, item));
    }
}

static void a_power_plant_burns_coal_or_oil(void)
{
    static const uint8_t FUEL[] = {GOOD_COAL, GOOD_OIL};
    for (int i = 0; i < 2; i++) {
        town();
        know(K_ELECTRICITY);
        CHECK(!city_can_make(&g, city, ITEM_BUILDING(B_POWER)));
        g.players[0].goods = 1 << FUEL[i];
        CHECK(city_can_make(&g, city, ITEM_BUILDING(B_POWER)));
        city_set_item(&g, city, ITEM_BUILDING(B_POWER));
        g.players[0].goods = 0;
        g.cities[city].build_store = POWER_COST;
        city_produce(&g, city);                             // one that has begun is finished
        CHECK(city_has(&g.cities[city], B_POWER));
    }
}

static void each_does_what_it_says(void)
{
    town();
    City *c = &g.cities[city];
    c->production = c->trade = 100;
    int made = city_production(&g, c);
    know(K_ELECTRICITY);
    CHECK(city_production(&g, c) == made);
    city_add(c, B_POWER);
    CHECK(city_production(&g, c) == made + POWER_PERCENT);
    player_count_income(&g, 0);
    int gold = g.players[0].gold_rate, science = g.players[0].science_rate;
    city_add(c, B_EXCHANGE);
    player_count_income(&g, 0);
    CHECK(g.players[0].gold_rate == gold + 50 * EXCHANGE_PERCENT / 100 && g.players[0].science_rate == science);
    city_add(c, B_LAB);
    player_count_income(&g, 0);
    CHECK(g.players[0].science_rate == science + 50 * LAB_PERCENT / 100);
}

static void a_hospital_feeds_growth_and_heals_at_once(void)
{
    town();
    City *c = &g.cities[city];
    int need = city_store_size(&g, c), in = put(U_SPEARMAN, 0, 20, 20), out = put(U_SPEARMAN, 0, 30, 30), foe = put(U_SPEARMAN, 1, 40, 40);
    g.units[in].damage = g.units[out].damage = g.units[foe].damage = 9;
    units_refresh(&g);
    CHECK(g.units[in].damage == 9 - HEAL_CITY && g.units[out].damage == 9 - HEAL_FIELD);
    city_add(c, B_HOSPITAL);
    units_refresh(&g);
    CHECK(!g.units[in].damage && g.units[out].damage && g.units[foe].damage);
    CHECK(city_store_size(&g, c) == need * (100 - HOSPITAL_GROWTH) / 100);
}

static void the_list_says_what_is_missing(void)
{
    static Menu m;
    town();
    know(K_COMPUTERS);
    menu_clear(&m, "");
    menu_city(&m, &g, city);
    int row = -1;
    for (int i = 0; i < m.count; i++) if (m.lines[i].value == ITEM_BUILDING(B_LAB)) row = i;
    CHECK(row >= 0 && !m.lines[row].on);
    m.at = row;
    menu_city(&m, &g, city);
    CHECK_MSG(strstr(m.note, "a University"), "%s", m.note);
    city_add(&g.cities[city], B_UNIVERSITY);
    menu_city(&m, &g, city);
    CHECK(m.lines[row].value == ITEM_BUILDING(B_LAB) && m.lines[row].on);
    city_add(&g.cities[city], B_LAB);
    menu_city(&m, &g, city);
    for (int i = 0; i < m.count; i++) CHECK(m.lines[i].value != ITEM_BUILDING(B_LAB));
}

static void a_captured_city_can_lose_them_too(void)
{
    int kept = 0;
    for (int seed = 1; seed <= 40; seed++) {
        town();
        g.rng = seed * 7919;
        city_add(&g.cities[city], B_LAB);
        int tank = put(U_TANK, 1, 21, 20);
        g.units[tank].wins = 9;
        combat_attack(&g, tank, (Point){20, 20});
        CHECK(g.cities[city].owner == 1);
        kept += city_has(&g.cities[city], B_LAB);
    }
    CHECK_MSG(kept > 15 && kept < 40, "%d of 40", kept);
}

static uint8_t memory[SAVE_SPACE];
static void from_memory(void *to, uint32_t at, uint32_t bytes) { memcpy(to, memory + at, bytes); }
static void to_memory(const void *from, uint32_t at, uint32_t bytes) { memcpy(memory + at, from, bytes); }

static void saves_keep_the_late_ones(void)
{
    static Slots s;
    static Game back;
    game_setup(&g, 3, 4, 1);
    city = settle_at(0, g.units[0].at.x, g.units[0].at.y);
    know(K_COMPUTERS);
    city_add(&g.cities[city], B_LAB);
    slots_open(&s, (SaveMemory){from_memory, to_memory}, &back);
    CHECK(slots_write(&s, 0, &g) && slots_read(&s, 0, &back));
    CHECK(tech_known(&back, 0, K_COMPUTERS) && !tech_known(&back, 0, K_MEDICINE));
    CHECK(city_has(&back.cities[city], B_LAB) && !city_has(&back.cities[city], B_EXCHANGE));
}

int main(void)
{
    RUN(every_technology_and_building_has_its_own_place); RUN(an_exchange_follows_a_bank_and_a_lab_a_university);
    RUN(a_power_plant_burns_coal_or_oil); RUN(each_does_what_it_says); RUN(a_hospital_feeds_growth_and_heals_at_once);
    RUN(the_list_says_what_is_missing); RUN(a_captured_city_can_lose_them_too); RUN(saves_keep_the_late_ones);
    return FINISH();
}
