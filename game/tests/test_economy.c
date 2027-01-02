#include "world.h"
#include "../src/view/borders.h"

static void city_makes_a_unit(void)
{
    world();
    int c = settle_at(0, 20, 20);
    city_set_item(&g, c, ITEM_UNIT(U_WARRIOR));
    int turns = city_turns_to_make(&g, c, g.cities[c].item), before = g.unit_count;
    for (int i = 0; i < turns; i++) city_produce(&g, c);
    int u = unit_soldier_at(&g, (Point){20, 20});
    CHECK(u >= 0 && g.units[u].type == U_WARRIOR && g.unit_count <= before + 1 && g.cities[c].item == ITEM_NONE);
    CHECK(g.events[g.event_count - 1].kind == EVENT_BUILT);
}

static void settlers_take_people_along(void)
{
    world();
    int c = settle_at(0, 20, 20);
    city_set_item(&g, c, ITEM_UNIT(U_SETTLER));
    g.cities[c].build_store = 100;
    city_produce(&g, c);
    CHECK(unit_civilian_at(&g, (Point){20, 20}) < 0);       // too small to send anyone
    crowd(c, 6);
    city_produce(&g, c);
    CHECK(unit_civilian_at(&g, (Point){20, 20}) >= 0 && g.cities[c].population == 4);
}

// What is left over goes into the next thing, but a city cannot pile up work for a wonder while it makes warriors.
static void work_left_over_is_kept_for_a_turn(void)
{
    world();
    int c = settle_at(0, 20, 20), cost = city_item_cost(&g, c, ITEM_UNIT(U_WARRIOR));
    g.cities[c].production = cost * 3;
    int made = city_production(&g, &g.cities[c]);
    for (int i = 0; i < 9; i++) {
        g.cities[c].item = ITEM_UNIT(U_WARRIOR);
        city_produce(&g, c);
        CHECK_MSG(g.cities[c].item == ITEM_NONE && g.cities[c].build_store == (i ? made : made - cost), "%d kept of %d", g.cities[c].build_store, made);
    }
    for (int u = 0; u < g.unit_count; u++) g.units[u].active = false;       // room for one more
    g.cities[c].production = 1;                     // what a caravan brought is not lost in a small city
    g.cities[c].item = ITEM_UNIT(U_WARRIOR);
    g.cities[c].build_store = cost * 2;
    city_produce(&g, c);
    CHECK_MSG(g.cities[c].item == ITEM_NONE && g.cities[c].build_store == cost / 2, "%d kept", g.cities[c].build_store);
}

static void needs_the_technology(void)
{
    world();
    int c = settle_at(0, 20, 20);
    CHECK(!city_can_make(&g, c, ITEM_UNIT(U_ARCHER)) && !city_can_make(&g, c, ITEM_BUILDING(B_LIBRARY)));
    g.players[0].techs = 1 << K_ARCHERY | 1 << K_BRONZE;
    CHECK(city_can_make(&g, c, ITEM_UNIT(U_ARCHER)) && city_can_make(&g, c, ITEM_UNIT(U_SPEARMAN)));
    CHECK(!city_can_make(&g, c, ITEM_UNIT(U_WARRIOR)));     // spearmen replace them
    CHECK(tech_available(&g, 0, K_IRON) && !tech_available(&g, 0, K_CURRENCY) && !tech_available(&g, 0, K_BRONZE));
}

static void buying_finishes_it(void)
{
    world();
    int c = settle_at(0, 20, 20);
    g.players[0].techs = 1 << K_PHILOSOPHY;
    city_set_item(&g, c, ITEM_BUILDING(B_TEMPLE));
    int cost = city_buy_cost(&g, c);
    CHECK(cost == BUY_FEE + 30 * BUY_GOLD && city_buy(&g, c) && g.players[0].gold == 100 - cost);
    city_produce(&g, c);
    CHECK(city_has(&g.cities[c], B_TEMPLE));
    city_set_item(&g, c, ITEM_BUILDING(B_TEMPLE));
    CHECK(g.cities[c].item == ITEM_NONE);
    g.players[0].gold = 0;
    city_set_item(&g, c, ITEM_UNIT(U_SETTLER));
    CHECK(!city_buy(&g, c));
}

static void digging_improves_the_land(void)
{
    static const Terrain LAND[] = {T_GRASS, T_HILLS, T_FOREST};
    for (int i = 0; i < 3; i++) {
        world();
        g.tiles[20][21].terrain = LAND[i];
        int c = settle_at(0, 20, 20), w = put(U_WORKER, 0, 21, 20);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)
            if ((x != 20 && x != 21) || y != 20) g.tiles[y][x].terrain = T_OCEAN;
        city_assign_workers(&g);
        int before = g.cities[c].food + g.cities[c].production;
        unit_order(&g, w, ORDER_IMPROVE);
        for (int t = 0; t < IMPROVE_TURNS; t++) { CHECK(!g.tiles[20][21].improved); units_refresh(&g); }
        city_assign_workers(&g);
        CHECK(g.tiles[20][21].improved && g.units[w].order == ORDER_NONE && !unit_can_improve(&g, w));
        CHECK_MSG(g.cities[c].food + g.cities[c].production >= before + 2, "terrain %d", LAND[i]);     // worth a team's time
    }
}

static void limits_pause_growth(void)
{
    world();
    int c = settle_at(0, 20, 20);
    crowd(c, CONTENT_BASE + 5);
    g.cities[c].buildings = 0;
    g.cities[c].trade = 0;
    g.cities[c].links = 0;
    int people = g.cities[c].population;
    CHECK(city_limit(&g, &g.cities[c]) == LIMIT_CONTENT);
    g.cities[c].food = 1000;
    city_take_turn(&g, c);
    CHECK(g.cities[c].population == people);
    g.cities[c].buildings = 1 << B_MONUMENT;
    CHECK(city_limit(&g, &g.cities[c]) == LIMIT_NONE);
    city_take_turn(&g, c);
    CHECK(g.cities[c].population == people + 1);
    g.cities[c].population = DRY_POPULATION;
    CHECK(city_limit(&g, &g.cities[c]) == LIMIT_WATER);
    // Room is what really stops it: trade brings none, and without an aqueduct nothing helps past DRY_POPULATION.
    CHECK(city_room(&g, &g.cities[c]) == DRY_POPULATION && city_content_limit(&g, &g.cities[c]) == CONTENT_BASE + CONTENT_LANDMARK);
    g.cities[c].trade = 50;
    CHECK(city_content_limit(&g, &g.cities[c]) == CONTENT_BASE + CONTENT_LANDMARK);
    g.cities[c].buildings |= 1 << B_AQUEDUCT;
    CHECK(city_room(&g, &g.cities[c]) == CONTENT_BASE + CONTENT_LANDMARK);
}

static void trade_becomes_gold_and_science(void)
{
    world();
    int c = settle_at(0, 20, 20);
    g.cities[c].trade = 20;
    g.players[0].researching = K_MASONRY;
    player_take_turn(&g, 0);
    CHECK(g.players[0].gold == 110 && g.players[0].science == 10);
    g.players[0].science = tech_cost(&g, K_MASONRY);
    player_take_turn(&g, 0);
    CHECK(tech_known(&g, 0, K_MASONRY) && g.players[0].researching == NO_TECH);
    g.players[0].focus = FOCUS_GOLD;
    int gold = g.players[0].gold;
    player_take_turn(&g, 0);
    CHECK(g.players[0].gold == gold + 16);
}

static void a_temple_comes_later_and_brings_trade(void)
{
    world();
    int c = settle_at(0, 20, 20);
    CHECK(!city_can_make(&g, c, ITEM_BUILDING(B_TEMPLE)));
    g.players[0].techs = 1 << K_PHILOSOPHY;
    CHECK(city_can_make(&g, c, ITEM_BUILDING(B_TEMPLE)));
    city_assign_workers(&g);
    int before = g.cities[c].trade, room = city_content_limit(&g, &g.cities[c]);
    g.cities[c].buildings |= 1 << B_TEMPLE;
    city_assign_workers(&g);
    CHECK(g.cities[c].trade == before + TEMPLE_TRADE);
    CHECK(city_content_limit(&g, &g.cities[c]) == room + CONTENT_TEMPLE);
}

static void what_a_turn_brings_is_known_before_it(void)
{
    world();
    int c = settle_at(0, 20, 20);
    g.cities[c].trade = 20;
    for (int focus = 0; focus < 3; focus++) {
        Player_State *p = &g.players[0];
        p->focus = focus;
        player_count_income(&g, 0);
        int gold = p->gold, science = p->science, more = p->gold_rate, ideas = p->science_rate;
        CHECK(gold == p->gold && science == p->science);
        player_take_turn(&g, 0);
        CHECK(p->gold == gold + more && p->science == science + ideas);
    }
}

static void every_technology_can_be_learned(void)
{
    world();
    g.cities[settle_at(0, 20, 20)].trade = 200;
    for (int turn = 0; turn < 2000 && tech_count(&g, 0) < TECHS; turn++) {
        for (int t = 0; t < TECHS && g.players[0].researching == NO_TECH; t++) if (tech_available(&g, 0, t)) g.players[0].researching = t;
        player_take_turn(&g, 0);
    }
    CHECK_MSG(tech_count(&g, 0) == TECHS, "%d", tech_count(&g, 0));
}

static void playing_alone_still_has_an_end(void)
{
    world();
    g.player_count = 1;
    settle_at(0, 20, 20);
    g.players[0].land = g.land = 10;
    players_check_win(&g);
    CHECK(g.win_kind == WIN_NONE);                      // all the land is no feat with nobody else there
    g.players[0].flight = 1;                            // the ship is there
    players_check_win(&g);
    CHECK_MSG(g.win_kind == WIN_SPACE && g.winner == 0, "kind %d, winner %d", g.win_kind, g.winner);
}

static void broke_players_lose_soldiers(void)
{
    world();
    settle_at(0, 20, 20);
    g.cities[0].trade = 0;
    g.players[0].gold = 0;
    for (int i = 0; i < 6; i++) put(U_WARRIOR, 0, 10 + i, 10);
    player_take_turn(&g, 0);
    int left = 0;
    for (int i = 0; i < g.unit_count; i++) left += g.units[i].active;
    CHECK(left == 5 && g.players[0].gold == 0);
}

static void paths_go_around(void)
{
    world();
    static PathField f;
    for (int y = 0; y < MAP_SIZE - 1; y++) g.tiles[y][25].terrain = T_MOUNTAIN;
    Point goal = {30, 5};
    int u = put(U_SCOUT, 0, 20, 5), steps = 0;
    path_field(&g, 0, &goal, 1, 200, f);
    CHECK(f[5][20] != PATH_FAR && f[5][20] > 60);
    Point s;
    while (path_next(&g, u, f, &s) && steps++ < 200) g.units[u].at = s;
    CHECK_MSG(g.units[u].at.x == 30 && g.units[u].at.y == 5, "stopped at %d,%d", g.units[u].at.x, g.units[u].at.y);
}

static void holding_the_land_wins(void)
{
    world();
    settle_at(0, 20, 20);
    settle_at(1, 40, 40);
    players_count_land(&g);
    g.land = 100;
    // One turn after another, with a pause: the count goes on where it was.
    for (int turn = 0; turn <= DOMINION_TURNS; turn++) {
        CHECK_MSG(g.win_kind == WIN_NONE, "won on turn %d", turn);
        g.players[0].land = players_dominion(&g) - 1;
        dominion_take_turn(&g);
        CHECK(!dominion_holds(&g, 0) && dominion_turns(&g, 0) == DOMINION_TURNS + 1 - turn);
        g.players[0].land = players_dominion(&g);
        g.players[1].land = 1;
        dominion_take_turn(&g);
        players_check_win(&g);
    }
    CHECK(g.win_kind == WIN_DOMINION && g.winner == 0);
}

// Their land is the rows from 26 to 34, all the way across.
static int wall_of_land(void)
{
    world();
    settle_at(0, 10, 20);
    int theirs = settle_at(1, 30, 20);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 26; x <= 34; x++) g.tiles[y][x].city = theirs;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 3;
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    for (g.seed = 1; ties_feeling(&g, 1, 0) != 0; g.seed++) {}
    return theirs;
}

static void borders_close(void)
{
    static PathField field;
    wall_of_land();
    int walker = put(U_SWORDSMAN, 0, 25, 24), trader = put(U_CARAVAN, 0, 25, 26);
    Point in = {26, 24}, beyond = {40, 24};
    CHECK(!border_closed(&g, 1, 0) && unit_can_step(&g, walker, in));       // until they know how
    tech_learn(&g, 1, BORDER_TECH);
    CHECK(border_closed(&g, 1, 0) && !border_closed(&g, 0, 1));
    CHECK(!unit_can_step(&g, walker, in) && unit_shut_out(&g, walker, in) && unit_can_step(&g, walker, (Point){24, 24}));
    CHECK(unit_can_step(&g, trader, (Point){26, 26}));                      // trade goes on
    path_for(&g, walker, &beyond, 1, 60, field);
    CHECK(field[24][25] == PATH_FAR);
    path_for(&g, trader, &beyond, 1, 60, field);
    CHECK(field[26][25] != PATH_FAR);
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    CHECK(unit_can_step(&g, walker, in));
    path_for(&g, walker, &beyond, 1, 60, field);
    CHECK(field[24][25] != PATH_FAR);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    ties_warm(&g, 1, 0, FRIENDLY_FROM);
    CHECK(ties_mood(&g, 1, 0) == MOOD_FRIENDLY && unit_can_step(&g, walker, in));      // a friend is let in
    ties_warm(&g, 1, 0, -FRIENDLY_FROM);
    ties_ally_make(&g, 0, 1);
    CHECK(unit_can_step(&g, walker, in));
}

static void strangers_are_shown_out(void)
{
    wall_of_land();
    int walker = put(U_SWORDSMAN, 0, 28, 24), trader = put(U_CARAVAN, 0, 28, 26), own = put(U_WARRIOR, 1, 28, 28);
    units_leave_shut_land(&g);
    CHECK(g.units[walker].at.x == 28);
    tech_learn(&g, 1, BORDER_TECH);
    g.event_count = 0;
    units_leave_shut_land(&g);
    CHECK_MSG(g.units[walker].at.x == 25 && g.units[trader].at.x == 28 && g.units[own].at.x == 28, "at %d", g.units[walker].at.x);
    CHECK(g.event_count == 1 && g.events[0].kind == EVENT_SHUT_OUT && g.events[0].who == 1 && g.events[0].other == 0);
}

// Who sails also owns the water beside their houses, and boats at peace stay out of it.
static void water_beside_houses_is_theirs(void)
{
    static PathField field;
    world();
    int theirs = settle_at(1, 30, 20);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x <= 27; x++) g.tiles[y][x] = (Tile){.terrain = T_OCEAN, .sea = 1, .city = NO_CITY, .seen = 3};
    g.tiles[20][28].density = 1;
    g.tiles[20][28].city = theirs;
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    for (g.seed = 1; ties_feeling(&g, 1, 0) != 0; g.seed++) {}
    int boat = put(U_GALLEY, 0, 26, 20), aboard = put(U_SWORDSMAN, 0, 26, 20);
    Point in = {27, 20}, far = {27, 30};
    tech_learn(&g, 1, BORDER_TECH);
    CHECK(land_holder(&g, 27, 20) == NOBODY && unit_can_step(&g, boat, in));
    tech_learn(&g, 1, PORT_TECH);
    CHECK(land_holder(&g, 27, 20) == 1 && land_holder(&g, 26, 20) == NOBODY);
    CHECK(!unit_can_step(&g, boat, in) && !unit_can_step(&g, boat, (Point){27, 21}) && unit_can_step(&g, boat, (Point){25, 20}));
    path_for(&g, boat, &far, 1, 60, field);
    CHECK(field[20][26] != PATH_FAR);                                       // around it
    unit_place(&g, boat, in), unit_place(&g, aboard, in);
    units_leave_shut_land(&g);
    CHECK_MSG(g.units[boat].at.x == 26 && g.units[aboard].at.x == 26 && g.units[aboard].at.y == g.units[boat].at.y, "boat at %d, aboard at %d", g.units[boat].at.x, g.units[aboard].at.x);
    players_count_land(&g);
    int counted = g.players[1].land;
    g.players[1].late_techs = g.players[1].techs = 0;
    players_count_land(&g);
    CHECK(counted == g.players[1].land);                                    // it wins nobody anything
    unit_place(&g, boat, (Point){26, 20}), unit_place(&g, aboard, (Point){26, 20});
    tech_learn(&g, 1, BORDER_TECH), tech_learn(&g, 1, PORT_TECH);
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    CHECK(unit_can_step(&g, boat, in));
}

static void houses_follow_what_is_known(void)
{
    world();
    CHECK(tech_age(&g, 0) == 0);
    tech_learn(&g, 0, K_INDUSTRY);                  // without the one before
    CHECK(tech_age(&g, 0) == 0);
    tech_learn(&g, 0, K_GUILDS);
    CHECK(tech_age(&g, 0) == 2 && tech_age(&g, 1) == 0);
    tech_learn(&g, 0, K_RADIO);
    CHECK(tech_age(&g, 0) == AGES - 1);
}

static void land_has_a_holder(void)
{
    world();
    int mine = settle_at(0, 20, 20), theirs = settle_at(1, 30, 20);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].city = NO_CITY;
    for (int y = 18; y <= 22; y++) for (int x = 18; x <= 22; x++) g.tiles[y][x].city = mine;
    g.tiles[20][23].city = theirs;
    CHECK(land_holder(&g, 18, 18) == 0 && land_holder(&g, 23, 20) == 1 && land_holder(&g, 21, 21) == 0);
    CHECK(land_holder(&g, 24, 20) == NOBODY && land_holder(&g, 23, 19) == NOBODY && land_holder(&g, -1, 0) == NOBODY);
    borders_all(&g);
    CHECK(border_at(18, 18) == (2 | 8) && border_owner(18, 18) == 0 && !border_at(20, 20) && !border_at(20, 19));
    CHECK(border_at(22, 20) == 1 && border_at(23, 20) == 15 && border_owner(23, 20) == 1 && !border_at(40, 40));
    g.tiles[20][23].city = NO_CITY;
    for (int i = 0; i < MAP_SIZE; i++) borders_some(&g);
    CHECK(!border_at(23, 20));
}

static void no_player_can_use_up_all_the_units(void)
{
    world();
    int city = settle_at(0, 20, 20);
    for (int i = 0; i < MAX_UNITS; i++) if (unit_add(&g, U_WARRIOR, 1, (Point){5, 5}) < 0) break;
    CHECK(unit_add(&g, U_WARRIOR, 0, (Point){20, 20}) >= 0);        // still room for the other
    CHECK(!units_room(&g, 1) && units_room(&g, 0) && city_can_make(&g, city, ITEM_UNIT(U_WARRIOR)));
}

static void the_unit_limit_is_the_same_for_everyone_always(void)
{
    world();
    for (int p = 0; p < 2; p++) g.players[p].alive = 1;
    int first = 0, alone = 0;
    while (unit_add(&g, U_WARRIOR, 0, (Point){5, 5}) >= 0) first++;
    g.players[1].alive = 0;                         // knocking someone out makes no room
    while (unit_add(&g, U_WARRIOR, 0, (Point){5, 5}) >= 0) alone++;
    CHECK(first == UNIT_LIMIT && alone == 0 && UNIT_LIMIT * MAX_PLAYERS <= MAX_UNITS);
}

static void big_armies_all_get_their_turn(void)
{
    world();
    g.players[0].alive = 1;
    g.player_count = 1;
    for (int i = 0; i < 300; i++) g.units[i] = (Unit){{5, 5}, 2, true, .type = U_WARRIOR};
    g.unit_count = 300;
    g.players[0].human = 1;
    g.units[299].at = (Point){20, 20};
    g.units[299].goal = (Point){20, 30};
    g.units[299].order = ORDER_GOTO;
    game_end_turn(&g);
    CHECK(g.units[299].at.y > 20);
}

static void debts_sell_buildings_when_no_soldiers_are_left(void)
{
    world();
    int city = settle_at(0, 20, 20);
    g.cities[city].buildings = 1 << B_LIBRARY | 1 << B_BANK | 1 << B_UNIVERSITY;
    g.cities[city].trade = 0;
    g.players[0].gold = 0;
    player_take_turn(&g, 0);
    CHECK(__builtin_popcount(g.cities[city].buildings) == 2);
    CHECK(g.events[g.event_count - 1].kind == EVENT_BROKE);
}

static void walks_survive_a_costly_step(void)
{
    world();
    int unit = put(U_WARRIOR, 0, 20, 20);
    for (int y = 0; y < MAP_SIZE; y++) g.tiles[y][21].terrain = g.tiles[y][22].terrain = T_FOREST;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 1;
    g.units[unit].moves = 1;
    unit_go(&g, unit, (Point){25, 20});
    CHECK(g.units[unit].order == ORDER_GOTO);
}

static void only_what_cities_do_is_left_to_show(void)
{
    world();
    int city = settle_at(0, 20, 20);
    (void)city;
    TurnWork w;
    turn_start(&g, &w);
    g.changes[g.change_count++] = (Change){CHANGE_SHRINK, {20, 21}, 0};         // a rival's capture
    while (w.phase <= TURN_RIVALS) turn_step(&g, &w);
    CHECK(g.change_count == 0);
}

static void peace_sends_soldiers_home(void)
{
    world();
    int city = settle_at(1, 20, 20);
    for (int y = 17; y <= 23; y++) for (int x = 17; x <= 23; x++) { g.tiles[y][x].density = 1; g.tiles[y][x].city = city; }
    int soldier = put(U_WARRIOR, 0, 21, 20), other = put(U_WARRIOR, 0, 10, 10);
    peace_make(&g, 0, 1);
    Point at = g.units[soldier].at;
    CHECK(g.units[soldier].active && !g.tiles[at.y][at.x].density && abs(at.x - 21) <= 4 && abs(at.y - 20) <= 4);
    CHECK(g.units[other].at.x == 10);
}

static void holding_every_capital_wins(void)
{
    world();
    g.player_count = 3;
    for (int p = 0; p < 3; p++) g.players[p].alive = 1;
    int home = settle_at(0, 10, 10), other = settle_at(1, 30, 30), second = settle_at(1, 30, 10);
    CHECK(player_capital(&g, 1) == other && player_capital(&g, 2) < 0);
    g.cities[other].owner = 0;                      // still named and founded by the other people
    CHECK(player_capital(&g, 1) == other && player_capitals(&g, 0) == 2);
    players_check_win(&g);
    CHECK(g.win_kind == WIN_NONE);                  // the third has not settled yet
    int third = settle_at(2, 10, 30);
    players_check_win(&g);
    CHECK(g.win_kind == WIN_NONE);
    g.cities[third].owner = 0;
    g.cities[home].owner = 1;
    players_check_win(&g);
    CHECK(g.win_kind == WIN_NONE);                  // your own counts too
    g.cities[home].owner = 0;
    players_check_win(&g);
    CHECK(g.win_kind == WIN_CONQUEST && g.winner == 0 && g.cities[second].owner == 1);
}

// The quick search for one unit must send it the same way as the full one.
static void a_quick_route_is_the_same_route(void)
{
    static PathField full, quick;
    int walks = 0;
    for (int world = 0; world < WORLDS; world++) {
        game_setup_world(&g, 12 + world, 4, 1, world);
        g.players[0].human = 0;
        for (int i = 0; i < 90; i++) game_end_turn(&g);
        for (int u = 0; u < g.unit_count; u++) {
            Unit *unit = &g.units[u];
            if (!unit->active) continue;
            for (int city = 0; city < g.city_count; city += 3) {
                Point goals[2] = {g.cities[city].center, g.cities[(city + 5) % g.city_count].center}, a = {-1, -1}, b = {-1, -1};
                if (unit_is_boat(unit->type)) path_sea(&g, unit->owner, goals, 2, 60, full);
                else if (unit->type == U_CARAVAN) path_trade(&g, unit->owner, goals, 2, 60, full);
                else path_field(&g, unit->owner, goals, 2, 60, full);
                path_for(&g, u, goals, 2, 60, quick);
                bool way = path_next(&g, u, full, &a);
                CHECK(path_next(&g, u, quick, &b) == way && a.x == b.x && a.y == b.y);
                CHECK(full[unit->at.y][unit->at.x] == quick[unit->at.y][unit->at.x]);
                walks += way;
            }
        }
    }
    CHECK(walks > 200);
}

static void a_search_in_pieces_finds_the_same_ways(void)
{
    static PathField whole, pieces;
    game_setup_world(&g, 77, 4, 1, WORLD_ISLANDS);
    g.players[0].human = 0;
    while (g.turn < 60) game_end_turn(&g);
    int most = 0;
    for (int city = 0; city < g.city_count; city++) {
        Point goal = g.cities[city].center;
        int steps = 1;
        path_field(&g, 1, &goal, 1, 120, whole);
        for (path_begin(&g, 1, false, &goal, 1, 120); !path_continue(40, pieces); steps++) {}
        CHECK(!memcmp(whole, pieces, sizeof whole));
        most = steps > most ? steps : most;
    }
    CHECK(most > 2);                                // it did stop on the way
}

int main(void)
{
    RUN(work_left_over_is_kept_for_a_turn); RUN(holding_every_capital_wins);
    RUN(peace_sends_soldiers_home);
    RUN(big_armies_all_get_their_turn); RUN(the_unit_limit_is_the_same_for_everyone_always); RUN(no_player_can_use_up_all_the_units); RUN(debts_sell_buildings_when_no_soldiers_are_left);
    RUN(walks_survive_a_costly_step); RUN(only_what_cities_do_is_left_to_show);
    RUN(city_makes_a_unit); RUN(settlers_take_people_along); RUN(needs_the_technology); RUN(buying_finishes_it);
    RUN(digging_improves_the_land); RUN(limits_pause_growth); RUN(trade_becomes_gold_and_science); RUN(a_temple_comes_later_and_brings_trade); RUN(what_a_turn_brings_is_known_before_it);
    RUN(every_technology_can_be_learned); RUN(playing_alone_still_has_an_end); RUN(broke_players_lose_soldiers);
    RUN(paths_go_around); RUN(holding_the_land_wins); RUN(land_has_a_holder); RUN(houses_follow_what_is_known); RUN(borders_close); RUN(strangers_are_shown_out); RUN(water_beside_houses_is_theirs);
    RUN(a_quick_route_is_the_same_route);
    RUN(a_search_in_pieces_finds_the_same_ways);
    return FINISH();
}
