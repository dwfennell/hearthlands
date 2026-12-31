#include "world.h"
#include "../src/rules/air.h"
#include "../src/rules/ai_parts.h"

static int home;

static void airfield(void)
{
    world();
    home = settle_at(0, 20, 20);
    units_see(&g);
}

static void sea(int x0, int x1)
{
    for (int y = 0; y < MAP_SIZE; y++) for (int x = x0; x <= x1; x++) g.tiles[y][x].sea = 1, g.tiles[y][x].terrain = T_COAST;
}

static void planes_strike_and_come_back(void)
{
    airfield();
    int bomber = put(U_BOMBER, 0, 20, 20), foe = put(U_WARRIOR, 1, 27, 20);
    Point at = {27, 20};
    CHECK(air_trip(&g, bomber, at) == AIR_LOOK);            // nobody has seen them yet
    unit_reveal(&g, 0, at, 1);
    CHECK(air_trip(&g, bomber, at) == AIR_STRIKE && air_trip(&g, bomber, (Point){29, 20}) == AIR_FAR);
    CHECK(air_fly(&g, bomber, at) == FIGHT_SHOT);
    CHECK(g.units[foe].damage > 0 || !g.units[foe].active);
    CHECK(g.units[bomber].active && g.units[bomber].at.x == 20 && !g.units[bomber].damage);     // warriors cannot shoot that high
    CHECK(air_trip(&g, bomber, at) == AIR_TIRED);
}

static void planes_never_take_a_city(void)
{
    airfield();
    int city = settle_at(1, 26, 20), bomber = put(U_BOMBER, 0, 20, 20);
    unit_reveal(&g, 0, (Point){26, 20}, 1);
    for (int i = 0; i < 20; i++) { g.units[bomber].moves = 1; air_fly(&g, bomber, (Point){26, 20}); }
    CHECK(g.cities[city].owner == 1 && g.cities[city].damage == HEALTH - 1);
}

static void planes_look_around(void)
{
    airfield();
    int fighter = put(U_FIGHTER, 0, 20, 20);
    CHECK(!(g.tiles[14][14].seen & 1));
    CHECK(air_trip(&g, fighter, (Point){14, 14}) == AIR_LOOK && air_fly(&g, fighter, (Point){14, 14}) == FIGHT_NONE);
    CHECK((g.tiles[14][14].visible & 1) && (g.tiles[12][12].seen & 1) && g.units[fighter].at.x == 20 && !g.units[fighter].moves);
}

static void ships_and_tired_fighters_shoot_as_well_as_they_can(void)
{
    static const struct { uint8_t type; int guns; } SHIPS[] = {{U_DESTROYER, DESTROYER_GUNS}, {U_BATTLESHIP, SHIP_GUNS}, {U_CARRIER, SHIP_GUNS}, {U_FRIGATE, 0}};
    int shooter;
    for (int i = 0; i < 4; i++) {
        airfield();
        sea(30, 40);
        int ship = put(SHIPS[i].type, 1, 35, 20);
        CHECK_MSG(air_guns(&g, 1, (Point){35, 20}, &shooter) == SHIPS[i].guns, "%s", UNITS[SHIPS[i].type].name);
        CHECK(shooter == (SHIPS[i].guns ? ship : -1));
    }
    airfield();
    int fighter = put(U_FIGHTER, 0, 20, 20), whole = air_guns(&g, 0, (Point){20, 20}, &shooter);
    CHECK(shooter == fighter);
    g.units[fighter].damage = 5;
    int hurt = air_guns(&g, 0, (Point){20, 20}, &shooter);
    CHECK_MSG(hurt > 0 && hurt < whole, "%d, whole %d", hurt, whole);
}

static void planes_move_between_bases(void)
{
    airfield();
    settle_at(0, 27, 20);
    int plane[CITY_PLANES + 1];
    for (int i = 0; i <= CITY_PLANES; i++) plane[i] = put(U_FIGHTER, 0, 20, 20);
    CHECK(unit_soldier_at(&g, (Point){20, 20}) < 0 && unit_civilian_at(&g, (Point){20, 20}) < 0);       // they are in nobody's way
    for (int i = 0; i < CITY_PLANES; i++) CHECK(air_trip(&g, plane[i], (Point){27, 20}) == AIR_LAND && air_fly(&g, plane[i], (Point){27, 20}) == FIGHT_NONE);
    CHECK(g.units[plane[0]].at.x == 27 && air_trip(&g, plane[CITY_PLANES], (Point){27, 20}) == AIR_FULL);
    CHECK(!unit_can_step(&g, plane[CITY_PLANES], (Point){21, 20}) && !unit_move(&g, plane[CITY_PLANES], 1, 0));
}

static void guns_and_fighters_shoot_back(void)
{
    int shooter;
    airfield();
    int city = settle_at(1, 26, 20);
    Point at = {26, 20};
    CHECK(!air_guns(&g, 1, at, &shooter));
    int rifles = put(U_RIFLEMAN, 1, 26, 20);
    CHECK(air_guns(&g, 1, at, &shooter) == FIELD_GUNS && shooter == rifles);
    int fighter = put(U_FIGHTER, 1, 26, 20);
    CHECK(air_guns(&g, 1, at, &shooter) == UNITS[U_FIGHTER].defense && shooter == fighter);
    CHECK(!air_guns(&g, 1, (Point){26 + FIGHTER_GUARDS + 1, 20}, &shooter));
    g.cities[city].buildings |= 1 << B_FLAK;
    CHECK(air_guns(&g, 1, at, &shooter) == FLAK_GUNS && shooter < 0);
    unit_reveal(&g, 0, at, 1);
    int bomber = put(U_BOMBER, 0, 20, 20), flights = 0;
    for (; g.units[bomber].active && flights < 20; flights++) { g.units[bomber].moves = 1; air_fly(&g, bomber, at); }
    CHECK_MSG(flights >= 2 && flights <= 4, "%d", flights);
    bool told = false;
    for (int i = 0; i < g.event_count; i++) told |= g.events[i].kind == EVENT_SHOT_DOWN && g.events[i].who == 1 && g.events[i].other == 0 && g.events[i].what == U_BOMBER;
    CHECK(told);
}

static void a_carrier_takes_planes_to_sea(void)
{
    airfield();
    sea(24, 40);
    int carrier = put(U_CARRIER, 0, 26, 20), plane = put(U_FIGHTER, 0, 20, 20), soldier = put(U_WARRIOR, 0, 23, 20);
    CHECK(air_trip(&g, plane, (Point){26, 20}) == AIR_LAND);
    air_fly(&g, plane, (Point){26, 20});
    CHECK(g.units[plane].at.x == 26 && unit_cargo_count(&g, carrier) == 1 && !unit_can_step(&g, soldier, (Point){24, 20}));
    CHECK(unit_move(&g, carrier, 1, 0) && g.units[plane].at.x == 27);
    g.units[plane].moves = 1;
    int foe = put(U_TRANSPORT, 1, 32, 20);
    unit_reveal(&g, 0, (Point){32, 20}, 1);
    CHECK(air_trip(&g, plane, (Point){32, 20}) == AIR_STRIKE && air_fly(&g, plane, (Point){32, 20}) == FIGHT_SHOT && g.units[foe].damage);
    unit_remove(&g, carrier);
    CHECK(!g.units[plane].active);
}

static void planes_need_somewhere_to_land(void)
{
    airfield();
    int plane = put(U_FIGHTER, 0, 20, 20);
    units_refresh(&g);
    CHECK(g.units[plane].active);
    g.cities[home].owner = 1;
    units_refresh(&g);
    CHECK(!g.units[plane].active);
}

static void peace_keeps_them_away(void)
{
    airfield();
    settle_at(1, 26, 20);
    unit_reveal(&g, 0, (Point){26, 20}, 1);
    int plane = put(U_FIGHTER, 0, 20, 20);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    CHECK(air_trip(&g, plane, (Point){26, 20}) == AIR_PEACE && air_fly(&g, plane, (Point){26, 20}) == FIGHT_NONE && g.units[plane].moves);
}

static void cities_make_planes_at_the_center(void)
{
    airfield();
    g.players[0].techs = 1u << K_FLIGHT;
    CHECK(city_can_make(&g, home, ITEM_UNIT(U_BOMBER)) && !city_can_make(&g, home, ITEM_UNIT(U_CARRIER)));      // no sea
    for (int i = 0; i <= CITY_PLANES; i++) {
        city_set_item(&g, home, ITEM_UNIT(U_BOMBER));
        g.cities[home].build_store = UNITS[U_BOMBER].cost;
        city_produce(&g, home);
    }
    CHECK(air_count(&g, g.cities[home].center) == CITY_PLANES && g.cities[home].item == ITEM_UNIT(U_BOMBER));   // the last one waits for room
}

static void modern_boats(void)
{
    CHECK(unit_is_boat(U_CARRIER) && unit_is_boat(U_TRANSPORT) && !unit_is_boat(U_BOMBER) && !unit_is_soldier(U_FIGHTER));
    CHECK(unit_capacity(U_TRANSPORT) == TRANSPORT_ROOM && !unit_capacity(U_CARRIER));
    CHECK(unit_upgrade_type(U_GALLEON, 0) == U_TRANSPORT && unit_upgrade_type(U_IRONCLAD, 0) == U_BATTLESHIP);
    CHECK(unit_needs(U_BATTLESHIP) == GOOD_OIL && unit_needs(U_FIGHTER) == GOOD_OIL);
}

static void the_broadcast_keeps_goodwill(void)
{
    airfield();
    ties_warm(&g, 1, 0, 4);
    int before = ties_feeling(&g, 1, 0);
    g.turn = 10;
    ties_fade(&g, 1);
    CHECK(ties_feeling(&g, 1, 0) == before - 1);
    wonder_place(&g, W_BROADCAST, home);
    ties_fade(&g, 1);
    CHECK(ties_feeling(&g, 1, 0) == before - 1);
}

static void rival_thinks(void) { ai_start(&g, 1); while (ai_step(&g)) {} }
static void rival_turn(void) { units_see(&g); rival_thinks(); }

// Two that it could strike: one is worth more, but there are guns around it.
static void rivals_keep_planes_from_guns(void)
{
    for (int hurt = 0; hurt < 2; hurt++) {
        world();
        settle_at(1, 20, 20);
        int town = settle_at(0, 26, 20), in = put(U_WARRIOR, 0, 26, 20), out = put(U_WARRIOR, 0, 20, 26), plane = put(U_BOMBER, 1, 20, 20);
        g.cities[town].buildings |= 1 << B_FLAK;
        if (hurt) { unit_remove(&g, out); g.units[plane].damage = PLANE_HURT - 1; }
        units_see(&g);
        unit_reveal(&g, 1, (Point){26, 20}, 1);
        unit_reveal(&g, 1, (Point){20, 26}, 1);
        rival_thinks();
        CHECK_MSG(g.units[plane].active && !g.units[in].damage && (hurt || !g.units[out].active || g.units[out].damage), "case %d: plane %d, damage %d and %d", hurt, g.units[plane].active, g.units[in].damage, g.units[out].damage);
    }
}

// The enemy is over the sea, further than a plane flies from any city.
static int over_the_sea(bool carrier)
{
    world();
    g.world = WORLD_ISLANDS;
    g.turn = 130;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)
        if ((x >= 16 && x <= 34) || !x || !y || x == MAP_SIZE - 1 || y == MAP_SIZE - 1) g.tiles[y][x].terrain = T_OCEAN;
    map_mark_sea(&g);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 3;
    int port = settle_at(1, 15, 20);
    settle_at(0, 35, 20);
    g.players[1].techs = g.players[1].late_techs = 0xFFFFFFFF;
    g.players[1].techs &= ~(K_ROCKETRY < 32 ? 1u << K_ROCKETRY % 32 : 0);
    g.players[1].late_techs &= ~(K_ROCKETRY < 32 ? 0 : 1u << K_ROCKETRY % 32);
    g.players[1].target_city = 1;
    g.players[1].marching = 1;
    put(U_RIFLEMAN, 1, 15, 20);
    for (int i = 0; i < 3; i++) put(U_BOMBER, 1, 15, 20);
    int boat = put(U_TRANSPORT, 1, 16, 20);
    for (int n = 0; n < TRANSPORT_ROOM; n++) put(U_RIFLEMAN, 1, 16, 20);
    g.units[boat].order = ORDER_GOTO;
    return carrier ? put(U_CARRIER, 1, 16, 21) : port;
}

static void carriers_bring_planes_to_the_war(void)
{
    int ship = over_the_sea(true), most = 0, near = 99;
    for (int turn = 0; turn < 10 && g.units[ship].active && g.cities[1].owner == 0; turn++) {
        rival_turn();
        int count = unit_cargo_count(&g, ship), dx = 35 - g.units[ship].at.x, dy = abs(20 - g.units[ship].at.y), away = dx > dy ? dx : dy;
        if (count > most) most = count;
        if (count && away < near && g.cities[1].owner == 0) near = away;
        units_refresh(&g);
    }
    CHECK_MSG(most >= 2 && near <= AIR_REACH && near > 2, "%d planes, %d tiles from the city", most, near);
}

static void planes_ask_for_a_carrier(void)
{
    int port = over_the_sea(false);
    g.tiles[20][15].improved = 0;
    g.cities[port].buildings = 0xFFFF & ~(1u << B_LAUNCH);
    for (int i = 0; i < 4; i++) put(U_WORKER, 1, 5 + i, 20);
    for (int i = 0; i < 3; i++) put(U_BATTLESHIP, 1, 17, 22 + i);
    for (int i = 0; i < 3; i++) put(U_TRANSPORT, 1, 17, 25 + i);
    rival_turn();
    CHECK_MSG(g.cities[port].item == ITEM_UNIT(U_CARRIER), "it makes %s", item_name(&g, 0, g.cities[port].item));
}

int main(void)
{
    RUN(rivals_keep_planes_from_guns); RUN(carriers_bring_planes_to_the_war); RUN(planes_ask_for_a_carrier);
    RUN(planes_strike_and_come_back); RUN(planes_never_take_a_city); RUN(planes_look_around); RUN(ships_and_tired_fighters_shoot_as_well_as_they_can); RUN(planes_move_between_bases);
    RUN(guns_and_fighters_shoot_back); RUN(a_carrier_takes_planes_to_sea); RUN(planes_need_somewhere_to_land);
    RUN(peace_keeps_them_away); RUN(cities_make_planes_at_the_center); RUN(modern_boats); RUN(the_broadcast_keeps_goodwill);
    return FINISH();
}
