#include "world.h"
#include "../src/rules/ai_parts.h"

// Two meadows with a channel five tiles wide between them, x = 20 to 24, and a lake.
static void channel(void)
{
    world();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)
        if ((x >= 20 && x <= 24) || !x || !y || x == MAP_SIZE - 1 || y == MAP_SIZE - 1) g.tiles[y][x].terrain = T_OCEAN;
    g.tiles[10][8].terrain = T_OCEAN;
    map_mark_sea(&g);
}

static void everyone(int tech) { for (int p = 0; p < 2; p++) g.players[p].techs |= 1u << tech; }

static void boats_keep_to_the_sea(void)
{
    channel();
    CHECK(g.tiles[20][22].sea && !g.tiles[10][8].sea && !g.tiles[20][19].sea);
    int b = put(U_GALLEY, 0, 20, 20);
    CHECK(!unit_move(&g, b, -1, 0));
    CHECK(unit_move(&g, b, 1, 0) && g.units[b].at.x == 21 && g.units[b].moves == 4);
    int s = put(U_WARRIOR, 0, 19, 24);
    CHECK(!unit_move(&g, s, 1, 0));                     // nobody swims
}

static void a_galley_carries_units_across(void)
{
    channel();
    int b = put(U_GALLEY, 0, 20, 20), s = put(U_WARRIOR, 0, 19, 20), w = put(U_SETTLER, 0, 19, 21);
    CHECK(unit_move(&g, s, 1, 0) && unit_move(&g, w, 1, -1));
    CHECK(unit_aboard(&g, s) && unit_aboard(&g, w) && !g.units[s].moves && unit_cargo_count(&g, b) == 2);
    CHECK(unit_at(&g, (Point){20, 20}) == b && unit_civilian_at(&g, (Point){20, 20}) < 0);
    for (int i = 0; i < 4; i++) CHECK(unit_move(&g, b, 1, 0));
    CHECK(g.units[s].at.x == 24 && g.units[w].at.x == 24);
    CHECK(!unit_move(&g, s, 1, 0));                     // boarding took the whole turn
    units_refresh(&g);
    CHECK(unit_move(&g, s, 1, 0) && unit_move(&g, w, 1, 1));
    CHECK(!unit_aboard(&g, s) && !g.units[s].moves && !unit_cargo_count(&g, b));      // and so does landing
    CHECK(unit_next_waiting(&g, -1) == b);
}

static void a_galley_has_room_for_four(void)
{
    channel();
    int b = put(U_GALLEY, 0, 20, 20), n = 0;
    for (int i = 0; i < 6; i++) n += unit_move(&g, put(U_WARRIOR, 0, 19, 20), 1, 0);
    CHECK_MSG(n == GALLEY_ROOM && unit_cargo_count(&g, b) == GALLEY_ROOM, "%d", n);
    int theirs = put(U_WARRIOR, 1, 19, 19);
    CHECK(!unit_can_step(&g, theirs, (Point){20, 20}));
}

static void passengers_go_down_with_the_boat(void)
{
    channel();
    int b = put(U_GALLEY, 0, 20, 20), s = put(U_KNIGHT, 0, 19, 20), other = put(U_KNIGHT, 0, 19, 22);
    unit_move(&g, s, 1, 0);
    g.units[s].moves = 4;
    put(U_WARRIOR, 1, 19, 19);
    CHECK(!combat_can_attack(&g, s, (Point){19, 19}));  // nobody fights from a boat
    int f = put(U_FRIGATE, 1, 21, 20);
    g.units[b].damage = 9;
    CHECK(combat_attack(&g, f, (Point){20, 20}) == FIGHT_SHOT);
    CHECK(!g.units[b].active && !g.units[s].active && g.units[other].active);
}

static void nobody_digs_or_settles_aboard(void)
{
    channel();
    put(U_GALLEY, 0, 20, 20);
    int s = put(U_SETTLER, 0, 19, 20), w = put(U_WORKER, 0, 19, 21);
    CHECK(unit_move(&g, s, 1, 0) && unit_move(&g, w, 1, -1));
    units_refresh(&g);
    CHECK(!unit_can_found(&g, s) && !unit_can_improve(&g, w) && !unit_can_road(&g, w));
}

static void who_can_fight_whom(void)
{
    channel();
    int war = put(U_WAR_GALLEY, 0, 20, 20), galley = put(U_GALLEY, 0, 20, 22), knight = put(U_KNIGHT, 0, 19, 24), archer = put(U_ARCHER, 0, 19, 26);
    put(U_WARRIOR, 1, 19, 20);
    int foe = put(U_GALLEY, 1, 21, 20);
    put(U_GALLEY, 1, 20, 24);
    put(U_GALLEY, 1, 21, 26);
    CHECK(!combat_can_attack(&g, war, (Point){19, 20}) && combat_can_attack(&g, war, (Point){21, 20}));
    CHECK(!combat_can_attack(&g, galley, (Point){21, 21}) && !combat_can_attack(&g, knight, (Point){20, 24}));
    CHECK(combat_can_attack(&g, archer, (Point){21, 26}));
    g.units[foe].damage = 9;
    CHECK(combat_attack(&g, war, (Point){21, 20}) == FIGHT_WON && g.units[war].at.x == 21);
    int frigate = put(U_FRIGATE, 0, 20, 30), city = settle_at(1, 18, 30);
    CHECK(combat_can_attack(&g, frigate, (Point){18, 30}));
    for (int i = 0; i < 20; i++) { g.units[frigate].moves = 6; combat_attack(&g, frigate, (Point){18, 30}); }
    CHECK(g.cities[city].owner == 1 && g.units[frigate].at.x == 20);
}

static void only_ports_make_boats(void)
{
    channel();
    int port = settle_at(0, 19, 20), inland = settle_at(0, 9, 10);
    CHECK(!city_can_make(&g, port, ITEM_UNIT(U_GALLEY)));
    everyone(K_SAILING);
    CHECK(city_can_make(&g, port, ITEM_UNIT(U_GALLEY)) && !city_can_make(&g, inland, ITEM_UNIT(U_GALLEY)));     // a lake will not do
    city_set_item(&g, port, ITEM_UNIT(U_GALLEY));
    g.cities[port].build_store = 100;
    city_produce(&g, port);
    int b = g.unit_count - 1;
    for (int i = 0; i < g.unit_count; i++) if (g.units[i].active && g.units[i].type == U_GALLEY) b = i;
    CHECK(g.units[b].type == U_GALLEY && g.tiles[g.units[b].at.y][g.units[b].at.x].sea);
}

static void boats_go_a_long_way(void)
{
    channel();
    settle_at(0, 10, 20);
    int b = put(U_GALLEY, 0, 22, 5);
    unit_go(&g, b, (Point){22, 30});
    for (int i = 0; i < 8 && g.units[b].order == ORDER_GOTO; i++) game_end_turn(&g);
    CHECK(g.units[b].at.y == 30);
}

static void every_island_world_is_fair(void)
{
    static uint8_t land[MAP_MAX][MAP_MAX];
    for (int seed = 1; seed <= 150; seed++)
        for (int players = 2; players <= 4; players += 2) {
            game_setup_world(&g, seed, players, 1, WORLD_ISLANDS);
            map_regions(&g, false, land);
            int size[256] = {0}, home[MAX_PLAYERS] = {0}, pieces = 0;
            for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (land[y][x]) size[land[y][x]]++;
            for (int i = 1; i < 256; i++) pieces += size[i] >= ISLAND_HOME_MIN;
            for (int i = 0; i < g.unit_count; i++) {
                const Unit *u = &g.units[i];
                if (u->owner == WILD) continue;
                int at = land[u->at.y][u->at.x];
                if (!home[u->owner]) home[u->owner] = at;
                CHECK_MSG(at == home[u->owner] && size[at] >= ISLAND_HOME_MIN, "seed %d: player %d starts on %d tiles", seed, u->owner, size[at]);
            }
            for (int a = 0; a < players; a++) for (int b = 0; b < a; b++) CHECK_MSG(home[a] != home[b], "seed %d: a shared island", seed);
            CHECK_MSG(pieces >= 4, "seed %d: %d islands", seed, pieces);
        }
}

static void half_of_them_share_each_continent(void)
{
    static uint8_t land[MAP_MAX][MAP_MAX];
    for (int seed = 1; seed <= 100; seed++)
        for (int players = 2; players <= 4; players++) {
            game_setup_with(&g, &(GameSetup){seed, players, 1, WORLD_CONTINENTS, {ANYONE, ANYONE, ANYONE, ANYONE}, 1, seed % 2 ? MAP_LARGE : 0});
            map_regions(&g, false, land);
            int size[256] = {0}, homes[256] = {0}, big = 0;
            for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) if (land[y][x]) size[land[y][x]]++;
            for (int i = 1; i < 256; i++) big += size[i] >= CONTINENT_MIN;
            for (int i = 0; i < g.unit_count; i++) if (g.units[i].owner != WILD && g.units[i].type == U_SCOUT) homes[land[g.units[i].at.y][g.units[i].at.x]]++;
            CHECK_MSG(big == 2, "map %d has %d continents", seed, big);
            for (int i = 1; i < 256; i++) CHECK_MSG(homes[i] <= (players + 1) / 2 && (!homes[i] || size[i] >= CONTINENT_MIN), "map %d: %d of %d on one land", seed, homes[i], players);
        }
}

static void rivals_cross_the_sea(void)
{
    int met = 0, abroad = 0, captures = 0, landings = 0;
    static uint8_t land[MAP_MAX][MAP_MAX];
    for (int seed = 1; seed <= 8; seed++) {
        game_setup_world(&g, seed, 4, 1, WORLD_ISLANDS);
        g.players[0].human = 0;
        map_regions(&g, false, land);
        while (!g.win_kind) {
            game_end_turn(&g);
            for (int i = 0; i < g.event_count; i++) {
                const Event *e = &g.events[i];
                if (e->kind != EVENT_CAPTURE) continue;
                captures++;
                Point c = g.cities[e->what].center;
                int capital = player_capital(&g, e->who);
                if (capital >= 0) landings += land[c.y][c.x] != land[g.cities[capital].center.y][g.cities[capital].center.x];
            }
        }
        for (int i = 0; i < g.city_count; i++) {
            int capital = player_capital(&g, g.cities[i].name / 16);
            Point a = g.cities[i].center, b = g.cities[capital].center;
            abroad += land[a.y][a.x] != land[b.y][b.x];
        }
        for (int a = 0; a < 4; a++) for (int b = 0; b < a; b++) met += g.players[a].relation[b] != UNMET;
    }
    CHECK_MSG(met >= 40 && abroad >= 8 && landings >= 8, "%d of 48 met, %d cities founded abroad, %d of %d captures over the sea", met, abroad, landings, captures);
}

// A rival with a foothold abroad must still fetch the army it left at home.
static void the_army_at_home_is_not_forgotten(void)
{
    channel();
    for (int x = 25; x < MAP_SIZE; x++) for (int y = 22; y < 26; y++) g.tiles[y][x].terrain = T_OCEAN;
    map_mark_sea(&g);
    settle_at(1, 19, 34);
    settle_at(1, 27, 26);                               // closer to the prey than home is
    int prey = settle_at(0, 27, 18);
    everyone(K_SAILING);
    put(U_GALLEY, 1, 26, 25);
    put(U_GALLEY, 1, 28, 25);
    for (int i = 0; i < 9; i++) put(U_SWORDSMAN, 1, 14 + i % 3, 33 + i / 3);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 3;
    g.players[1].gold = 2000;
    int turn = 0, landed = 0;
    while (g.cities[prey].owner == 0 && turn++ < 30) {
        game_end_turn(&g);
        int now = 0;
        for (int i = 0; i < g.unit_count; i++) now += g.units[i].active && g.units[i].owner == 1 && g.units[i].type == U_SWORDSMAN && g.units[i].at.x > 24 && g.units[i].at.y < 22;
        if (now > landed) landed = now;
    }
    CHECK_MSG(landed >= 3, "only %d crossed in %d turns", landed, turn);
}

static void everything_is_known(void) { for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 3; }

static void let_rival_move(int player)
{
    units_see(&g);
    ai_start(&g, player);
    while (ai_step(&g)) {}
}

// A strait one tile wide: the boat behind has its turn first, and used to stay there for it.
static void a_convoy_keeps_moving(void)
{
    channel();
    for (int y = 14; y < 27; y++) for (int x = 20; x <= 24; x++) if (x != 22) g.tiles[y][x].terrain = T_MOUNTAIN;
    map_mark_sea(&g);
    settle_at(1, 19, 40);
    settle_at(0, 26, 6);
    everyone(K_SAILING);
    everything_is_known();
    int boat[2];
    for (int i = 0; i < 2; i++) {
        boat[i] = put(U_GALLEY, 1, 22, 21 - i);
        for (int n = 0; n < GALLEY_ROOM; n++) put(U_SWORDSMAN, 1, 22, 21 - i);
        g.units[boat[i]].order = ORDER_GOTO;
    }
    let_rival_move(1);
    CHECK_MSG(g.units[boat[0]].at.y <= 17 && g.units[boat[1]].at.y <= 16, "at %d and %d", g.units[boat[0]].at.y, g.units[boat[1]].at.y);
}

// The best place to land is for those who carry soldiers.
static void warships_keep_off_the_landing(void)
{
    channel();
    settle_at(1, 19, 30);
    settle_at(0, 26, 20);
    everyone(K_SAILING);
    everything_is_known();
    int w = put(U_WAR_GALLEY, 1, 24, 20), b = put(U_GALLEY, 1, 20, 30);
    for (int n = 0; n < GALLEY_ROOM; n++) put(U_SWORDSMAN, 1, 20, 30);
    g.units[b].order = ORDER_GOTO;
    g.players[1].marching = 1;
    g.players[1].target_city = 1;
    let_rival_move(1);
    CHECK_MSG(g.units[w].at.x < 24, "still at %d,%d", g.units[w].at.x, g.units[w].at.y);
}

// Home from a war: other boats lie at the only town, so they get off on the shore beside it.
static void a_full_harbor_keeps_nobody_aboard(void)
{
    channel();
    settle_at(1, 19, 20);
    settle_at(0, 26, 40);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    everyone(K_SAILING);
    everything_is_known();
    for (int y = 17; y <= 23; y++) put(U_GALLEY, 1, 21, y);
    int boat = put(U_GALLEY, 1, 22, 26);
    for (int i = 0; i < 3; i++) put(U_SWORDSMAN, 1, 22, 26);
    CHECK(unit_cargo_count(&g, boat) == 3);
    for (int turn = 0; turn < 6; turn++) { let_rival_move(1); units_refresh(&g); }
    CHECK_MSG(!unit_cargo_count(&g, boat), "%d still aboard at %d,%d", unit_cargo_count(&g, boat), g.units[boat].at.x, g.units[boat].at.y);
}

// In a war with no fleet to meet and no landing to cover, guns go to a town on the shore.
static void idle_guns_shell_the_coast(void)
{
    channel();
    settle_at(1, 19, 36);
    settle_at(0, 26, 12);
    everyone(K_SAILING);
    everything_is_known();
    int w = put(U_FRIGATE, 1, 22, 34);
    bool hit = false;
    for (int turn = 0; turn < 8; turn++) {
        g.event_count = 0;
        let_rival_move(1);
        for (int i = 0; i < g.event_count; i++) hit |= g.events[i].kind == EVENT_SHOT && g.events[i].what == U_FRIGATE && g.events[i].at.y == 12;
        units_refresh(&g);
    }
    CHECK_MSG(hit, "at %d,%d", g.units[w].at.x, g.units[w].at.y);
}

// Engines cannot take a city, however many there are: others have to come after them.
static void engines_abroad_get_company(void)
{
    channel();
    settle_at(1, 19, 20);
    settle_at(1, 27, 30);
    settle_at(0, 26, 16);
    everyone(K_SAILING);
    everything_is_known();
    for (int i = 0; i < 6; i++) put(U_CATAPULT, 1, 27 + i % 3, 27 + i / 3);
    int b = put(U_GALLEY, 1, 20, 20);
    for (int i = 0; i < 6; i++) put(U_SWORDSMAN, 1, 17 + i % 3, 18 + i / 3);
    int most = 0;
    for (int turn = 0; turn < 4; turn++) {
        let_rival_move(1);
        int count = unit_cargo_count(&g, b), over = 0;
        for (int i = 0; i < g.unit_count; i++) over += g.units[i].active && g.units[i].owner == 1 && g.units[i].type == U_SWORDSMAN && g.units[i].at.x > 24;
        if (count + over > most) most = count + over;
        units_refresh(&g);
    }
    CHECK_MSG(most >= 3, "%d left home", most);
}

// No more boats than there are soldiers to fill them.
static void a_small_army_needs_few_boats(void)
{
    channel();
    for (int i = 0; i < 6; i++) settle_at(1, 19, 4 + i * 7);
    settle_at(0, 26, 20);
    everyone(K_SAILING);
    everything_is_known();
    for (int i = 0; i < 6; i++) put(U_SPEARMAN, 1, 19, 4 + i * 7);
    for (int i = 0; i < 8; i++) put(U_WORKER, 1, 15, 4 + i * 4);
    put(U_SWORDSMAN, 1, 17, 20);
    g.players[1].nature = STONEKIN;                     // six cities are enough for them
    g.players[1].gold = 0;
    g.difficulty = 2;                                   // or it is too poor for even one
    for (int i = 0; i < 6; i++) g.cities[i].population = 6, g.cities[i].buildings |= 1 << B_GRANARY | 1 << B_TEMPLE | 1 << B_MONUMENT | 1 << B_WALLS;
    let_rival_move(1);
    int boats = 0;
    for (int i = 0; i < 6; i++) boats += g.cities[i].item == ITEM_UNIT(U_GALLEY);
    CHECK_MSG(boats >= 1 && boats <= 2, "%d boats for one soldier", boats);
}

// Before a war over the sea, soldiers and boats wait where they will leave from, not all over the country.
static void an_army_gathers_before_it_sails(void)
{
    channel();
    settle_at(1, 19, 40);
    settle_at(1, 19, 20);
    int prey = settle_at(0, 26, 20);
    everyone(K_SAILING);
    everything_is_known();
    g.world = WORLD_ISLANDS;
    g.turn = 60;
    g.players[0].human = 0;
    g.players[1].nature = ASHFOLK;
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    g.players[0].since[1] = g.players[1].since[0] = 40;
    g.cities[prey].buildings |= 1 << B_WALLS;
    unit_order(&g, put(U_RIFLEMAN, 0, 26, 20), ORDER_FORTIFY);
    int b = put(U_GALLEY, 1, 20, 40), far_off = 0;
    for (int i = 0; i < 2; i++) put(U_SPEARMAN, 1, 19, 40 - i * 20);
    int first = g.unit_count;
    for (int i = 0; i < 5; i++) put(U_SWORDSMAN, 1, 15 + i % 3, 40 + i / 3);
    for (int turn = 0; turn < 12; turn++) { let_rival_move(1); units_refresh(&g); }
    CHECK(g.players[1].stance == STANCE_PREPARE && !at_war(&g, 1, 0));
    for (int i = first; i < first + 5; i++) far_off += abs(g.units[i].at.y - 20) > 6;
    CHECK_MSG(far_off <= 1 && abs(g.units[b].at.y - 20) <= 5, "%d far away, the boat at %d,%d", far_off, g.units[b].at.x, g.units[b].at.y);
}

static void rivals_earn_less_among_islands(void)
{
    channel();
    for (g.difficulty = 0; g.difficulty < 3; g.difficulty++) {
        g.world = WORLD_LAND;
        int land = income_percent(&g, 1);
        g.world = WORLD_ISLANDS;
        CHECK(income_percent(&g, 1) < land && income_percent(&g, 0) == 100);
    }
}

static void a_loaded_galley_is_never_let_go_for_gold(void)
{
    channel();
    settle_at(0, 12, 20);
    int b = put(U_GALLEY, 0, 20, 20), k = put(U_KNIGHT, 0, 19, 20), s = put(U_SWORDSMAN, 0, 15, 20);
    CHECK(unit_move(&g, k, 1, 0));
    g.players[0].gold = -500;
    player_take_turn(&g, 0);
    CHECK(g.units[b].active && g.units[k].active && !g.units[s].active);
}

static void boarding_ends_standing_orders(void)
{
    channel();
    put(U_GALLEY, 0, 20, 20);
    int w = put(U_WORKER, 0, 19, 20);
    unit_order(&g, w, ORDER_AUTO);
    CHECK(unit_move(&g, w, 1, 0));
    CHECK(g.units[w].order == ORDER_NONE && !g.units[w].automatic);
}

static void a_long_walk_can_start_aboard(void)
{
    channel();
    put(U_GALLEY, 0, 20, 20);
    int s = put(U_SWORDSMAN, 0, 19, 20);
    CHECK(unit_move(&g, s, 1, 0));
    units_refresh(&g);
    unit_go(&g, s, (Point){12, 20});
    CHECK(!unit_aboard(&g, s) && g.units[s].order == ORDER_GOTO);
    for (int i = 0; i < 12 && g.units[s].at.x != 12; i++) { units_refresh(&g); unit_keep_going(&g, s); }
    CHECK(g.units[s].at.x == 12);
}

static void galleons_take_over_from_galleys(void)
{
    channel();
    int port = settle_at(0, 19, 20), b = put(U_GALLEY, 0, 20, 20), n = 0;
    everyone(K_SAILING);
    CHECK(city_can_make(&g, port, ITEM_UNIT(U_GALLEY)) && !city_can_make(&g, port, ITEM_UNIT(U_GALLEON)));
    everyone(K_GUNPOWDER);
    CHECK(!city_can_make(&g, port, ITEM_UNIT(U_GALLEY)) && city_can_make(&g, port, ITEM_UNIT(U_GALLEON)));
    CHECK(unit_is_boat(U_GALLEON) && !unit_is_soldier(U_GALLEON) && !unit_is_civilian(U_GALLEON) && UNITS[U_GALLEON].defense > UNITS[U_GALLEY].defense);
    int s = put(U_WARRIOR, 0, 19, 21);
    CHECK(unit_move(&g, s, 1, -1));
    g.players[0].gold = 500;
    CHECK(unit_upgrade_cost(&g, b) > 0 && unit_upgrade(&g, b) && g.units[b].type == U_GALLEON && unit_cargo_count(&g, b) == 1);     // nobody gets wet
    for (int i = 0; i < 9; i++) n += unit_move(&g, put(U_WARRIOR, 0, 19, 20), 1, 0);
    CHECK_MSG(n == GALLEON_ROOM - 1 && GALLEON_ROOM > GALLEY_ROOM, "%d", n);
}

// Beside a city of their own, even after sailing there this turn.
static void warships_are_refitted_in_port(void)
{
    channel();
    settle_at(0, 19, 20);
    int b = put(U_WAR_GALLEY, 0, 22, 20);
    everyone(K_METALLURGY);
    everyone(K_STEAM);
    g.players[0].gold = 2000;
    CHECK(unit_upgrade_state(&g, b, U_FRIGATE) == UPGRADE_AWAY);
    CHECK(unit_move(&g, b, -1, 0) && unit_move(&g, b, -1, 0) && g.units[b].moves > 0);
    CHECK(unit_upgrade_to(&g, b, U_FRIGATE) && g.units[b].type == U_FRIGATE && !g.units[b].moves);
    CHECK(unit_upgrade_state(&g, b, U_IRONCLAD) == UPGRADE_TIRED);
    units_refresh(&g);
    CHECK(unit_upgrade_to(&g, b, U_IRONCLAD) && g.units[b].type == U_IRONCLAD);
}

static void ironclads_rule_the_late_sea(void)
{
    channel();
    int port = settle_at(0, 19, 20);
    everyone(K_METALLURGY);
    CHECK(city_can_make(&g, port, ITEM_UNIT(U_FRIGATE)) && !city_can_make(&g, port, ITEM_UNIT(U_IRONCLAD)));
    everyone(K_STEAM);
    CHECK(!city_can_make(&g, port, ITEM_UNIT(U_FRIGATE)) && city_can_make(&g, port, ITEM_UNIT(U_IRONCLAD)));
    CHECK(unit_is_boat(U_IRONCLAD) && !unit_capacity(U_IRONCLAD) && UNITS[U_FRIGATE].becomes == U_IRONCLAD);
    int i = put(U_IRONCLAD, 0, 20, 30), f = put(U_FRIGATE, 1, 22, 30);
    int hits = combat_odds(&g, i, (Point){22, 30}), back = combat_odds(&g, f, (Point){20, 30});
    CHECK_MSG(hits >= back * 3 / 2, "%d %d", hits, back);
}

static void rivals_use_the_new_boats(void)
{
    int galleons = 0, ironclads = 0, galleys = 0;
    for (int seed = 1; seed <= 6; seed++) {
        game_setup_world(&g, seed, 4, 1, WORLD_ISLANDS);
        g.players[0].human = 0;
        while (!g.win_kind) {
            game_end_turn(&g);
            for (int i = 0; i < g.event_count; i++) {
                galleons += g.events[i].kind == EVENT_BUILT && g.events[i].what == ITEM_UNIT(U_GALLEON);
                ironclads += g.events[i].kind == EVENT_BUILT && g.events[i].what == ITEM_UNIT(U_IRONCLAD);
            }
        }
        for (int i = 0; i < g.unit_count; i++) {
            const Unit *u = &g.units[i];
            galleons += u->active && u->type == U_GALLEON;
            galleys += u->active && u->type == U_GALLEY && tech_known(&g, u->owner, K_STEAM);
        }
    }
    CHECK_MSG(galleons >= 12 && ironclads >= 6 && galleys * 4 <= galleons, "%d galleons, %d ironclads, %d old galleys", galleons, ironclads, galleys);
}

// An empty colony over the water is no place to gather for a war on this side of it.
static void a_war_at_home_needs_no_boats(void)
{
    channel();
    everyone(K_SAILING); everyone(K_BRONZE);
    settle_at(1, 19, 34);
    settle_at(1, 25, 34);
    int target = settle_at(0, 17, 14);
    g.cities[target].buildings |= 1 << B_WALLS;
    for (int i = 0; i < 4; i++) unit_order(&g, put(U_MUSKETEER, 0, 17, 14 + i % 2), ORDER_FORTIFY);
    put(U_GALLEY, 1, 22, 34);
    everything_is_known();
    let_rival_move(1);
    CHECK_MSG(!ai.overseas && g.players[1].rally.x < 20, "rally at %d,%d", g.players[1].rally.x, g.players[1].rally.y);
}

int main(void)
{
    RUN(galleons_take_over_from_galleys); RUN(warships_are_refitted_in_port); RUN(ironclads_rule_the_late_sea); RUN(rivals_use_the_new_boats);
    RUN(a_loaded_galley_is_never_let_go_for_gold); RUN(boarding_ends_standing_orders); RUN(a_long_walk_can_start_aboard);
    RUN(a_war_at_home_needs_no_boats); RUN(a_convoy_keeps_moving); RUN(warships_keep_off_the_landing); RUN(idle_guns_shell_the_coast); RUN(a_full_harbor_keeps_nobody_aboard); RUN(engines_abroad_get_company); RUN(a_small_army_needs_few_boats); RUN(an_army_gathers_before_it_sails);
    RUN(rivals_earn_less_among_islands); RUN(half_of_them_share_each_continent);
    RUN(the_army_at_home_is_not_forgotten);
    RUN(boats_keep_to_the_sea); RUN(a_galley_carries_units_across); RUN(a_galley_has_room_for_four); RUN(passengers_go_down_with_the_boat);
    RUN(nobody_digs_or_settles_aboard); RUN(who_can_fight_whom); RUN(only_ports_make_boats); RUN(boats_go_a_long_way); RUN(every_island_world_is_fair); RUN(rivals_cross_the_sea);
    return FINISH();
}
