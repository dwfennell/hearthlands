// Buildings there can be only one of.
#include "world.h"
#include "../src/rules/government.h"
#include "../src/rules/great.h"
#include "../src/view/city_card.h"
#include "../src/view/menu.h"
#include "../src/view/player.h"
#include "../src/view/tree.h"

static void finish(int city, int wonder)
{
    if (wonder_in(&g, city)) { wonder_place(&g, wonder, city); return; }      // more than one, as in older saves
    g.cities[city].item = ITEM_WONDER(wonder);
    g.cities[city].build_store = WONDERS_OF_THE_WORLD[wonder].cost;
    city_produce(&g, city);
}

static void two_cities(int *a, int *b)
{
    world();
    *a = settle_at(0, 12, 12);
    *b = settle_at(1, 32, 32);
    g.players[0].techs = g.players[1].techs = ~0u;
}

static void only_one_city_can_have_it(void)
{
    int a, b;
    two_cities(&a, &b);
    CHECK(city_can_make(&g, a, ITEM_WONDER(W_GARDENS)) && city_can_make(&g, b, ITEM_WONDER(W_GARDENS)));
    CHECK(wonder_holder(&g, W_GARDENS) == NOBODY);
    finish(a, W_GARDENS);
    CHECK(wonder_holder(&g, W_GARDENS) == 0 && g.cities[a].item == ITEM_NONE);
    CHECK(!city_can_make(&g, a, ITEM_WONDER(W_GARDENS)) && !city_can_make(&g, b, ITEM_WONDER(W_GARDENS)) && city_can_make(&g, b, ITEM_WONDER(W_LIBRARY)));
}

static void the_loser_gets_gold_for_the_work(void)
{
    int a, b;
    two_cities(&a, &b);
    g.cities[b].item = ITEM_WONDER(W_WALL);
    g.cities[b].build_store = 100;
    finish(a, W_WALL);
    int gold = g.players[1].gold;
    g.event_count = 0;
    city_produce(&g, b);
    CHECK(g.players[1].gold == gold + 100 && g.cities[b].build_store == 0 && g.cities[b].item == ITEM_NONE);
    CHECK(g.event_count == 1 && g.events[0].kind == EVENT_BEATEN && g.events[0].who == 1 && g.events[0].what == ITEM_WONDER(W_WALL));
}

static void it_needs_its_idea(void)
{
    int a, b;
    two_cities(&a, &b);
    g.players[0].techs = 0;
    for (int w = 0; w < WONDERS; w++) CHECK(!city_can_make(&g, a, ITEM_WONDER(w)));
    g.players[0].techs = ~0u;
    city_set_item(&g, a, ITEM_WONDER(W_WALL));
    CHECK(g.cities[a].item == ITEM_WONDER(W_WALL));
}

static void it_goes_with_the_city(void)
{
    int a, b;
    two_cities(&a, &b);
    finish(b, W_BAZAAR);
    g.cities[b].owner = 0;
    CHECK(wonder_holder(&g, W_BAZAAR) == 0);
}

static void each_does_what_it_says(void)
{
    int a, b;
    two_cities(&a, &b);
    crowd(a, 6);
    int food = g.cities[a].food, trade = g.cities[a].trade;
    finish(a, W_GARDENS);
    city_assign_workers(&g);
    CHECK(g.cities[a].food == food + GARDEN_FOOD);

    finish(a, W_LIGHTHOUSE);
    city_assign_workers(&g);
    CHECK(g.cities[a].trade == trade);                       // no sea here
    g.tiles[12][15].sea = 1;
    for (int y = 0; y < MAP_SIZE; y++) g.tiles[y][13].sea = 1, g.tiles[y][13].terrain = g.tiles[y][13].density ? T_GRASS : T_OCEAN;
    city_assign_workers(&g);
    int without = g.wonders[W_LIGHTHOUSE];
    trade = g.cities[a].trade;
    g.wonders[W_LIGHTHOUSE] = 0;
    city_assign_workers(&g);
    CHECK(without && g.cities[a].trade == trade - HARBOR_TRADE);

    two_cities(&a, &b);
    int attacker = put(U_SWORDSMAN, 1, 13, 12), bare = combat_defense_strength(&g, g.units[attacker].type, (Point){12, 12});
    finish(a, W_WALL);
    CHECK(combat_defense_strength(&g, g.units[attacker].type, (Point){12, 12}) == bare * (100 + GREAT_WALL_PERCENT) / 100);

    g.cities[a].item = ITEM_UNIT(U_RIFLEMAN);
    g.cities[a].build_store = 500;
    finish(b, W_ACADEMY);
    city_produce(&g, a);
    CHECK(!g.units[unit_soldier_at(&g, (Point){12, 12})].veteran);
    g.cities[b].owner = 0;
    g.cities[a].item = ITEM_UNIT(U_RIFLEMAN);
    g.cities[a].build_store = 500;
    city_produce(&g, a);
    CHECK(g.units[g.unit_count - 1].type == U_RIFLEMAN && g.units[g.unit_count - 1].veteran);

    two_cities(&a, &b);
    g.cities[a].trade = 80;
    player_take_turn(&g, 0);
    int gold = g.players[0].gold_rate, science = g.players[0].science_rate;
    finish(a, W_LIBRARY);
    finish(a, W_BAZAAR);
    player_take_turn(&g, 0);
    CHECK_MSG(g.players[0].gold_rate == gold + 40 * BAZAAR_PERCENT / 100 && g.players[0].science_rate == science + 40 * GREAT_LIBRARY_PERCENT / 100, "%d %d, %d %d", gold, g.players[0].gold_rate, science, g.players[0].science_rate);
}

static void it_stands_in_its_city(void)
{
    int a, b;
    Point at;
    two_cities(&a, &b);
    CHECK(!wonder_spot(&g, W_WALL, &at));
    crowd(a, 12);
    finish(a, W_WALL);
    finish(a, W_LIBRARY);
    CHECK(wonder_spot(&g, W_WALL, &at) && g.tiles[at.y][at.x].density && g.tiles[at.y][at.x].city == a && (at.x != 12 || at.y != 12));
    Point other;
    CHECK(wonder_spot(&g, W_LIBRARY, &other) && (other.x != at.x || other.y != at.y));
    finish(b, W_GARDENS);                                    // one house: right there
    CHECK(wonder_spot(&g, W_GARDENS, &at) && at.x == 32 && at.y == 32);
}

static void two_help_only_their_own_city(void)
{
    int a, b;
    two_cities(&a, &b);
    int c = settle_at(0, 12, 32);
    crowd(a, 6);
    crowd(c, 6);
    int trade = g.cities[a].trade, other = g.cities[c].trade, room = city_content_limit(&g, &g.cities[c]);
    finish(a, W_COLOSSUS);
    city_assign_workers(&g);
    CHECK(trade > 0 && g.cities[a].trade == trade * 2 && g.cities[c].trade == other);
    int mine = city_content_limit(&g, &g.cities[a]);
    finish(a, W_CATHEDRAL);
    CHECK(city_content_limit(&g, &g.cities[a]) == mine + CATHEDRAL_ROOM && city_content_limit(&g, &g.cities[c]) == room);
    g.cities[a].owner = 1;                                  // whoever holds the city has it
    CHECK(city_content_limit(&g, &g.cities[a]) == mine + CATHEDRAL_ROOM);
}

static void the_late_ones_help_everywhere(void)
{
    int a, b;
    two_cities(&a, &b);
    for (int i = 0; i < 4; i++) g.wonders[i] = 1 + a;
    int renown = great_renown(&g, 0), theirs = great_renown(&g, 1);
    finish(a, W_THEATER);
    CHECK(great_renown(&g, 0) == (renown + WONDER_RENOWN) * (100 + THEATER_PERCENT) / 100 && great_renown(&g, 1) == theirs);

    int hurt = put(U_WARRIOR, 0, 20, 20), foe = put(U_WARRIOR, 1, 36, 20);
    g.units[hurt].damage = g.units[foe].damage = 8;
    finish(a, W_HOSPITAL);
    units_refresh(&g);
    CHECK(g.units[hurt].damage == 8 - 2 * HEAL_FIELD && g.units[foe].damage == 8 - HEAL_FIELD);

    int c = settle_at(0, 12, 32);
    g.cities[c].production = g.cities[b].production = 100;
    int made = city_production(&g, &g.cities[c]), foes = city_production(&g, &g.cities[b]);
    finish(a, W_FOUNDRY);
    CHECK(city_production(&g, &g.cities[c]) == made + FOUNDRY_PERCENT && city_production(&g, &g.cities[b]) == foes);

    int knight = put(U_KNIGHT, 0, 22, 20), rival = put(U_KNIGHT, 1, 34, 20);
    int before = combat_attack_strength(&g, knight, (Point){23, 20});
    finish(a, W_ARCH);
    CHECK(combat_attack_strength(&g, knight, (Point){23, 20}) == before * (100 + ARCH_PERCENT) / 100);
    CHECK(combat_attack_strength(&g, rival, (Point){33, 20}) == before);
}

// So which one goes where is a choice, and nobody can have them all in one place.
static void one_in_each_city(void)
{
    int a, b;
    two_cities(&a, &b);
    g.players[0].techs = g.players[1].techs = ~0u;
    CHECK(city_can_make(&g, a, ITEM_WONDER(W_WALL)) && city_can_make(&g, b, ITEM_WONDER(W_WALL)));
    g.wonders[W_WALL] = 1 + a;
    CHECK(!city_can_make(&g, a, ITEM_WONDER(W_GARDENS)) && city_can_make(&g, b, ITEM_WONDER(W_GARDENS)));
    g.players[0].late_techs = ~0u;
    CHECK(city_can_make(&g, a, ITEM_BUILDING(B_LAUNCH)));
}

// Twice what other things cost.
static void gold_can_finish_one(void)
{
    int c, other;
    two_cities(&c, &other);
    g.players[0].techs = ~0u;
    city_set_item(&g, c, ITEM_WONDER(W_WALL));
    g.cities[c].build_store = 100;
    int cost = city_buy_cost(&g, c), missing = WONDERS_OF_THE_WORLD[W_WALL].cost - 100;
    CHECK_MSG(cost == BUY_FEE + missing * BUY_GOLD * 2, "%d", cost);
    g.players[0].gold = cost - 1;
    CHECK(!city_buy(&g, c));
    g.players[0].gold = cost;
    CHECK(city_buy(&g, c) && g.players[0].gold == 0);
    city_produce(&g, c);
    CHECK(wonder_holder(&g, W_WALL) == 0);
}

static void two_are_late(void)
{
    int a, b;
    two_cities(&a, &b);
    CHECK(unit_full_moves(&g, U_GALLEY, 0) == UNITS[U_GALLEY].moves);
    finish(a, W_CANAL);
    CHECK(unit_full_moves(&g, U_GALLEY, 0) == UNITS[U_GALLEY].moves + CANAL_MOVES && unit_full_moves(&g, U_WARRIOR, 0) == UNITS[U_WARRIOR].moves);
    CHECK(unit_full_moves(&g, U_GALLEY, 1) == UNITS[U_GALLEY].moves);
    g.cities[a].production = 100;
    int before = city_production(&g, &g.cities[a]);
    finish(b, W_DAM);
    int holder = wonder_holder(&g, W_DAM);
    CHECK(holder != NOBODY);
    g.cities[b].owner = 0;
    CHECK(city_production(&g, &g.cities[a]) == before + DAM_PERCENT);
}

static void the_words_fit(void)
{
    for (int w = 0; w < WONDERS; w++) {
        const BuildingInfo *b = &WONDERS_OF_THE_WORLD[w];
        CHECK_MSG(strlen(b->name) <= 16 && strlen(b->name) + 2 + strlen(b->help) <= MENU_WIDTH, "%s: %s", b->name, b->help);
        CHECK_MSG(strlen(b->help) + strlen("Wonder: .") <= MENU_WIDTH, "%s", b->help);
        char note[MENU_WIDTH + 2];                  // two short lines beside the city
        snprintf(note, sizeof note, "Wonder: %s.", b->help);
        CHECK_MSG(strlen(note + wrap_words(note, CITY_LIST_WIDTH)) <= CITY_LIST_WIDTH + 1, "%s", note);
        bool only = w == W_COLOSSUS || w == W_CATHEDRAL;
        CHECK_MSG(only == (strstr(b->help, "its city only") != NULL), "%s", b->help);
    }
    // The list leaves a gap before the arrow that says there is more.
    Menu m = {0};
    game_setup(&g, 1, 4, 1);
    menu_wonders(&m, &g);
    for (int i = 0; i < m.count; i++) CHECK_MSG(strlen(m.lines[i].text) <= 42, "%s", m.lines[i].text);
}

static void rivals_build_them(void)
{
    int built = 0;
    for (int map = 1; map <= 3; map++) {
        game_setup(&g, map, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 150 && g.win_kind == WIN_NONE) game_end_turn(&g);
        for (int w = 0; w < WONDERS; w++) built += wonder_holder(&g, w) != NOBODY;
    }
    CHECK_MSG(built >= 18, "%d", built);
}

static bool said(const Player *p, const char *words)
{
    for (int i = 0; i < p->news_count; i++) if (strstr(p->news[i], words)) return true;
    return false;
}

static void the_screens_tell(void)
{
    static Player p;
    Menu m = {0};
    TreeText t;
    int a, b;
    two_cities(&a, &b);
    menu_city(&m, &g, a);
    int at = -1;
    for (int i = 0; i < m.count; i++) if (strstr(m.lines[i].text, "Great Wall")) at = i;
    CHECK(at >= 0 && strstr(m.lines[m.count - 1].text, "Wealth"));
    menu_wonders(&m, &g);
    CHECK(m.count == WONDERS && strstr(m.lines[W_WALL].text, "not built"));
    player_start(&p, &g);
    g.event_count = 0;
    finish(a, W_WALL);
    player_news(&p, &g);
    CHECK(said(&p, "Great Wall"));
    g.event_count = 0;
    finish(b, W_LIBRARY);
    player_news(&p, &g);
    CHECK(said(&p, "Great Library"));                        // even though it is someone else's
    menu_wonders(&m, &g);
    CHECK(strstr(m.lines[W_WALL].text, "You") && !strstr(m.lines[W_LIBRARY].text, "not built"));
    for (int i = 0; i < m.count; i++) CHECK_MSG(strlen(m.lines[i].text) <= MENU_WIDTH, "%s", m.lines[i].text);
    for (int w = 0; w < WONDERS; w++) {
        bool found = false;
        tree_describe(&t, &g, WONDERS_OF_THE_WORLD[w].tech);
        for (int i = 0; i < TREE_LINES; i++) {
            found |= strstr(t.lines[i], WONDERS_OF_THE_WORLD[w].name) != NULL;
            CHECK_MSG(strlen(t.lines[i]) <= MENU_WIDTH, "%s", t.lines[i]);
        }
        CHECK_MSG(found, "%s", WONDERS_OF_THE_WORLD[w].name);
    }
}

static void three_are_about_government(void)
{
    int a, b;
    two_cities(&a, &b);
    g.players[0].government = GOV_MONARCHY;                 // the hall: no unrest, but never two governments in one turn
    finish(a, W_HALL);
    CHECK(government_change(&g, 0, GOV_REPUBLIC) && !government_unrest(&g, 0) && government_of(&g, 0) == GOV_MONARCHY);
    CHECK(!government_can_change(&g, 0, GOV_COUNCIL));
    g.cities[a].item = ITEM_BUILDING(B_TEMPLE);
    g.cities[a].build_store = 0;
    city_produce(&g, a);
    CHECK(g.cities[a].build_store > 0);
    player_take_turn(&g, 0);
    CHECK(government_of(&g, 0) == GOV_REPUBLIC && !government_unrest(&g, 0));

    CHECK(government_free_units(&g, 0) == 0 && government_free_units(&g, 1) == FREE_UNITS);
    finish(a, W_ARMORY);
    CHECK(government_free_units(&g, 0) == ARMORY_UNITS);

    finish(a, W_CHARTER);
    CHECK(government_free_units(&g, 0) == FREE_UNITS + ARMORY_UNITS && government_percent(&g, 0, EFFECT_GOLD) == REPUBLIC_TRADE);
    g.players[0].government = g.players[1].government = GOV_MONARCHY;
    CHECK(government_percent(&g, 0, EFFECT_SCIENCE) == 0 && government_percent(&g, 0, EFFECT_FIGHT) == MONARCHY_FIGHT);
    CHECK(government_percent(&g, 1, EFFECT_SCIENCE) == -MONARCHY_SCIENCE);
    g.players[0].government = GOV_FASCISM;                  // the charter leaves the large army
    CHECK(government_percent(&g, 0, EFFECT_SCIENCE) == 0 && government_free_units(&g, 0) == LARGE_ARMY + ARMORY_UNITS);
    g.players[0].government = GOV_MONARCHY;
    g.cities[a].owner = 1;                                  // they go with the city
    CHECK(government_percent(&g, 1, EFFECT_SCIENCE) == 0 && government_percent(&g, 0, EFFECT_SCIENCE) == -MONARCHY_SCIENCE);
}

int main(void)
{
    RUN(three_are_about_government);
    RUN(only_one_city_can_have_it); RUN(the_loser_gets_gold_for_the_work); RUN(it_needs_its_idea);
    RUN(it_goes_with_the_city); RUN(each_does_what_it_says); RUN(two_help_only_their_own_city); RUN(the_late_ones_help_everywhere); RUN(one_in_each_city); RUN(gold_can_finish_one); RUN(two_are_late); RUN(the_words_fit);
    RUN(it_stands_in_its_city); RUN(rivals_build_them); RUN(the_screens_tell);
    return FINISH();
}
