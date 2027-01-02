#include "world.h"
#include "../src/rules/ai_parts.h"
#include "../src/rules/air.h"

// Everything that must hold in any game, however long.
static void check_world(int seed)
{
    int people[MAX_CITIES] = {0}, tiles[MAX_CITIES] = {0};
    for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) {
        const Tile *t = &g.tiles[y][x];
        CHECK(t->city == NO_CITY || t->city < g.city_count);
        if (!t->density) continue;
        CHECK_MSG(map_buildable(&g, x, y) && t->city != NO_CITY, "seed %d", seed);
        people[t->city] += t->density;
        tiles[t->city]++;
        const City *c = &g.cities[t->city];
        CHECK(x >= c->low.x && x <= c->high.x && y >= c->low.y && y <= c->high.y);
    }
    for (int i = 0; i < g.city_count; i++) {
        const City *c = &g.cities[i];
        CHECK_MSG(people[i] == c->population && tiles[i] == c->tiles, "seed %d turn %d city %d: %d/%d", seed, g.turn, i, people[i], c->population);
        CHECK(c->population > 0 && g.tiles[c->center.y][c->center.x].city == i && g.players[c->owner].alive);
    }
    for (int i = 0; i < g.unit_count; i++) {
        const Unit *a = &g.units[i];
        if (!a->active) continue;
        bool afloat = g.tiles[a->at.y][a->at.x].sea;
        if (unit_is_plane(a->type)) {               // many can wait in one place
            Point base;
            CHECK_MSG(air_base(&g, a->owner, a->at, &base) && air_count(&g, base) <= air_room(&g, base), "seed %d turn %d: a plane with no place", seed, g.turn);
            continue;
        }
        if (unit_aboard(&g, i)) {
            int boat = unit_soldier_at(&g, a->at);
            CHECK_MSG(boat >= 0 && g.units[boat].owner == a->owner && unit_cargo_count(&g, boat) <= unit_capacity(g.units[boat].type), "seed %d turn %d: %s in the water", seed, g.turn, UNITS[a->type].name);
        }
        CHECK((unit_is_boat(a->type) ? afloat : afloat || map_buildable(&g, a->at.x, a->at.y)) && a->damage < HEALTH && (a->owner == WILD || g.players[a->owner].alive));
        for (int j = 0; j < i; j++) {
            const Unit *b = &g.units[j];
            if (!b->active || unit_is_plane(b->type) || unit_aboard(&g, i) || unit_aboard(&g, j) || b->at.x != a->at.x || b->at.y != a->at.y) continue;
            CHECK_MSG(a->owner == b->owner && unit_is_civilian(a->type) != unit_is_civilian(b->type), "seed %d turn %d: two units at %d,%d", seed, g.turn, a->at.x, a->at.y);
        }
    }
    for (int a = 0; a < g.player_count; a++) for (int b = 0; b < g.player_count; b++)
        CHECK(g.players[a].relation[b] == g.players[b].relation[a] && g.players[a].gold >= 0);
}

static void rivals_play_sound_games(void)
{
    int cities = 0, fights = 0, techs = 0;
    for (int seed = 1; seed <= 12; seed++) {
        game_setup(&g, seed, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 200 && !g.win_kind) {
            game_end_turn(&g);
            for (int i = 0; i < g.event_count; i++) fights += g.events[i].kind == EVENT_FIGHT;
            if (g.turn % 5 == 0) check_world(seed);
        }
        cities += g.city_count;
        for (int p = 0; p < 4; p++) techs += tech_count(&g, p);
    }
    CHECK_MSG(cities >= 12 * 12 && fights > 100 && techs > 12 * 20, "%d cities, %d fights, %d techs", cities, fights, techs);
}

static void island_games_are_sound_too(void)
{
    for (int seed = 1; seed <= 8; seed++) {
        game_setup_world(&g, seed, 2 + seed % 3, 1, WORLD_ISLANDS);
        g.players[0].human = 0;
        while (g.turn < 200 && !g.win_kind) { game_end_turn(&g); if (g.turn % 3 == 0) check_world(seed); }
    }
}

static void so_are_continents_and_large_worlds(void)
{
    for (int kind = 0; kind < 4; kind++) {
        game_setup_with(&g, &(GameSetup){.seed = 21 + kind, .players = 4, .difficulty = 1, .world = kind ? kind - 1 : WORLD_CONTINENTS, .people = {ANYONE, ANYONE, ANYONE, ANYONE}, .humans = 1, .size = kind ? MAP_LARGE : 0});
        g.players[0].human = 0;
        while (!g.win_kind) { game_end_turn(&g); if (g.turn % 5 == 0) check_world(kind); }
        CHECK(g.turn > 60);
    }
}

static void rivals_defend_and_take_open_cities(void)
{
    world();
    int city = settle_at(0, 24, 20);
    settle_at(1, 16, 20);
    for (int i = 0; i < 4; i++) put(U_SWORDSMAN, 1, 18, 18 + i);
    unit_reveal(&g, 1, (Point){24, 20}, 2);
    units_see(&g);
    int turn = 0;
    while (g.cities[city].owner == 0 && turn++ < 25) game_end_turn(&g);
    CHECK_MSG(g.cities[city].owner == 1, "not taken in %d turns", turn);
}

// Two teams side by side once walked to the same tile, one behind the other.
static void workers_do_not_all_go_to_the_same_place(void)
{
    world();
    settle_at(0, 20, 20);
    crowd(0, 6);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].improved = 1;
    g.tiles[18][18] = g.tiles[22][18] = (Tile){.terrain = T_GRASS, .city = 0, .worked = 1};
    int a = put(U_WORKER, 0, 17, 20), b = put(U_WORKER, 0, 16, 20);
    ai_worker(&g, a);
    ai_worker(&g, b);
    CHECK_MSG((g.units[a].at.y - 20) * (g.units[b].at.y - 20) < 0, "at %d,%d and %d,%d", g.units[a].at.x, g.units[a].at.y, g.units[b].at.x, g.units[b].at.y);      // one up, one down
}

// Settlers who set out together head for different places.
static void settlers_do_not_share_a_site(void)
{
    world();
    settle_at(1, 20, 20);
    settle_at(0, 44, 44);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    for (int y = 0; y < MAP_SIZE; y++) g.tiles[y][10].river = g.tiles[y][31].river = 1;         // good places to live
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 3;
    int a = put(U_SETTLER, 1, 21, 20), b = put(U_SETTLER, 1, 21, 21), before = g.city_count;
    for (int i = 0; i < 4; i++) game_end_turn(&g);
    int dx = abs(g.units[a].at.x - g.units[b].at.x), dy = abs(g.units[a].at.y - g.units[b].at.y);
    CHECK_MSG((dx > dy ? dx : dy) >= 3, "%d apart", dx > dy ? dx : dy);
    for (int i = 0; i < 10; i++) game_end_turn(&g);
    CHECK_MSG(g.city_count >= before + 2, "%d cities", g.city_count);
}

// Rivals trade on rivers once they are fed, though few tiles have one, and still farm.
static void rivals_choose_what_to_build(void)
{
    int posts = 0, on_rivers = 0, others = 0;
    for (int seed = 1; seed <= 20; seed++) {            // on four maps, one time in five it is less than a third by chance
        game_setup(&g, seed, 4, 1);
        for (int i = 0; i < 70 && !g.win_kind; i++) game_end_turn(&g);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
            const Tile *t = &g.tiles[y][x];
            if (t->post) { posts++; on_rivers += t->river; CHECK(t->improved && !t->fort && !t->density); } else others += t->improved;
        }
    }
    CHECK_MSG(posts > 20 && others > posts && on_rivers * 3 > posts, "%d posts, %d on rivers, %d others", posts, on_rivers, others);
}

// The last soldier in a city does not run out at one enemy while another waits to walk in.
static void guards_stay_when_more_enemies_are_near(void)
{
    world();
    int c = settle_at(1, 20, 20), guard = put(U_SWORDSMAN, 1, 20, 20);
    settle_at(0, 34, 20);
    put(U_WARRIOR, 0, 21, 20); put(U_WARRIOR, 0, 21, 21); put(U_WARRIOR, 0, 19, 19);
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    units_see(&g);
    ai_start(&g, 1);
    while (ai_step(&g)) {}
    CHECK(g.units[guard].at.x == 20 && g.units[guard].at.y == 20 && g.cities[c].owner == 1);
}

static void automatic_workers_keep_going(void)
{
    world();
    int c = settle_at(0, 20, 20), w = put(U_WORKER, 0, 20, 20), improved = 0;
    crowd(c, 8);
    unit_order(&g, w, ORDER_AUTO);
    for (int i = 0; i < 40; i++) game_end_turn(&g);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) improved += g.tiles[y][x].improved;
    CHECK_MSG(improved >= 5, "%d improved", improved);
}

// --- Out of harm's way ---

// A rival's city, a worker in the middle of a job four tiles from its center, and an enemy close to them.
static int worker_in_danger(void)
{
    world();
    int c = settle_at(1, 20, 20);
    crowd(c, 4);
    int w = put(U_WORKER, 1, 20, 24);
    g.tiles[24][20].terrain = T_GRASS;
    g.units[w].order = ORDER_IMPROVE;
    put(U_WARRIOR, 0, 20, 26);
    units_see(&g);
    return w;
}

static void rival_turn(void)
{
    ai_start(&g, 1);
    while (ai_step(&g)) {}
}

static void busy_workers_leave_when_enemies_come(void)
{
    int w = worker_in_danger();
    rival_turn();
    CHECK_MSG(g.units[w].at.y < 24 && g.units[w].order != ORDER_IMPROVE, "at %d,%d", g.units[w].at.x, g.units[w].at.y);
}

static void an_enemy_out_of_sight_scares_nobody(void)
{
    int w = worker_in_danger();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (y > 25) g.tiles[y][x].visible &= ~2, g.tiles[y][x].seen &= ~2;
    ai_list_foes(&g, 1);
    ai_work(&g, w);
    CHECK(g.units[w].at.y == 24 && g.units[w].order == ORDER_IMPROVE);
}

static void workers_in_a_city_stay_inside(void)
{
    int w = worker_in_danger();
    unit_place(&g, w, (Point){20, 20});
    g.units[w].order = ORDER_NONE;
    put(U_WARRIOR, 0, 20, 22);
    units_see(&g);
    rival_turn();
    CHECK(g.units[w].at.x == 20 && g.units[w].at.y == 20);
}

// Only one of them fits at the center of the city.
static void those_in_danger_do_not_all_hide_in_one_place(void)
{
    int w = worker_in_danger();
    put(U_WORKER, 1, 20, 20);
    settle_at(1, 27, 24);
    ai_list_foes(&g, 1);
    for (int i = 0; i < UNIT_STEPS && ai_work(&g, w); i++) {}
    CHECK_MSG(g.units[w].at.x > 20, "at %d,%d", g.units[w].at.x, g.units[w].at.y);
}

static void automatic_workers_stay_automatic(void)
{
    int w = worker_in_danger();
    g.units[w].automatic = 1;
    ai_worker(&g, w);
    CHECK(g.units[w].at.y < 24 && g.units[w].automatic && g.units[w].order == ORDER_AUTO);
}

static void settlers_turn_back_from_an_enemy(void)
{
    world();
    crowd(settle_at(1, 20, 20), 4);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (y < 27) g.tiles[y][x].terrain = T_MOUNTAIN;
    for (int y = 20; y < 27; y++) g.tiles[y][20].terrain = T_GRASS;
    int s = put(U_SETTLER, 1, 20, 23);
    put(U_WARRIOR, 0, 20, 25);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 3;
    units_see(&g);
    rival_turn();
    CHECK_MSG(!g.units[s].active || g.units[s].at.y < 23, "at %d,%d", g.units[s].at.x, g.units[s].at.y);
}

static void same_seed_same_game(void)
{
    static Game first;
    for (int round = 0; round < 2; round++) {
        game_setup(&g, 5, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 80) game_end_turn(&g);
        if (!round) first = g;
    }
    CHECK(!memcmp(first.tiles, g.tiles, sizeof g.tiles) && first.rng == g.rng);
}

// Nobody attacks a person before they have found their feet.
static void people_get_a_grace_period(void)
{
    static const int GRACE[] = GRACE_TURNS;
    int wars = 0;
    for (int level = 0; level < 3; level++)
        for (int seed = 1; seed <= 6; seed++) {
            game_setup(&g, seed, 4, level);
            for (int p = 1; p < 4; p++) g.players[p].nature = 0;            // all of them warlike
            for (int i = 0; i < g.unit_count; i++) if (g.units[i].owner == 0 && g.units[i].type == U_SETTLER) unit_found(&g, i);
            while (g.turn < 90 && !g.win_kind) {
                int turn = g.turn;
                game_end_turn(&g);
                for (int i = 0; i < g.event_count; i++) {
                    if (g.events[i].kind != EVENT_WAR || g.events[i].other != 0) continue;
                    CHECK_MSG(turn >= GRACE[level], "level %d: war on turn %d", level, turn);
                    wars++;
                }
            }
        }
    CHECK_MSG(wars > 0, "nobody ever attacked");
}

// At war with a people it has never found, a rival sends a few to look and keeps the rest at home.
static void only_a_few_go_looking_for_an_enemy(void)
{
    game_setup(&g, 3, 4, 1);
    for (int i = 0; i < g.unit_count; i++) if (g.units[i].type == U_SETTLER) unit_found(&g, i);
    Point home = g.cities[player_capital(&g, 1)].center;
    int first = g.unit_count, added = 0, away = 0;
    for (int y = home.y - 3; y <= home.y + 3; y++)
        for (int x = home.x - 3; x <= home.x + 3; x++)
            if (added < 24 && map_inside(x, y) && path_open(&g, 1, x, y) && unit_at(&g, (Point){x, y}) < 0) added += unit_add(&g, U_HORSEMAN, 1, (Point){x, y}) >= 0;
    CHECK_MSG(added >= 16, "%d", added);
    g.players[1].relation[2] = g.players[2].relation[1] = WAR;
    for (int turn = 0; turn < 4; turn++) game_end_turn(&g);
    for (int i = first; i < first + added; i++) {
        int dx = abs(g.units[i].at.x - home.x), dy = abs(g.units[i].at.y - home.y);
        away += g.units[i].active && g.units[i].owner == 1 && (dx > dy ? dx : dy) > 5;
    }
    CHECK_MSG(away >= 1 && away <= 8, "%d of %d went", away, added);
}

// Fills the map with rival cities, `apart` tiles from each other, and lets everyone see all of it.
static void fill_with_cities(int apart)
{
    world();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
        g.tiles[y][x].seen = 3;
        if (x > 30 || y > 30) g.tiles[y][x].terrain = T_MOUNTAIN;
    }
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    g.tiles[42][42].terrain = T_GRASS;
    settle_at(0, 42, 42);               // far off, so that the game goes on
    for (int y = 3; y <= 27; y += apart) for (int x = 3; x <= 27; x += apart) settle_at(1, x, y);
    city_assign_workers(&g);
}

// Someone new may have the number of settlers that are gone.
static bool still_settlers(int unit) { return g.units[unit].active && g.units[unit].type == U_SETTLER; }

// With no roomy place left, settlers make do with a closer one instead of standing about.
static void settlers_with_little_room_settle_closer(void)
{
    fill_with_cities(12);
    int before = g.city_count, unit = put(U_SETTLER, 1, 9, 10);
    for (int turn = 0; turn < 12 && still_settlers(unit); turn++) game_end_turn(&g);
    CHECK(!still_settlers(unit) && g.city_count > before);
    for (int i = 0; i < g.city_count; i++) for (int j = 0; j < i; j++) {
        int dx = abs(g.cities[i].center.x - g.cities[j].center.x), dy = abs(g.cities[i].center.y - g.cities[j].center.y);
        CHECK_MSG((dx > dy ? dx : dy) >= 5, "%d apart", dx > dy ? dx : dy);
    }
}

// With no place at all, they go back to live in a city.
static void settlers_with_no_room_go_home(void)
{
    fill_with_cities(6);
    int before = g.city_count, people = 0, after = 0, unit = put(U_SETTLER, 1, 6, 6);
    for (int i = 0; i < g.city_count; i++) people += g.cities[i].population;
    for (int turn = 0; turn < 12 && still_settlers(unit); turn++) game_end_turn(&g);
    for (int i = 0; i < g.city_count; i++) after += g.cities[i].population;
    CHECK(!still_settlers(unit) && g.city_count == before);
    CHECK_MSG(after >= people + SETTLER_PEOPLE, "%d people, then %d", people, after);
}

static void joining_a_city_brings_its_people(void)
{
    world();
    int city = settle_at(1, 20, 20), theirs = settle_at(0, 30, 20), away = put(U_SETTLER, 1, 24, 20), unit = put(U_SETTLER, 1, 20, 20);
    CHECK(!city_join(&g, city, away) && g.units[away].active);
    CHECK(!city_join(&g, theirs, unit) && g.units[unit].active);
    CHECK(city_join(&g, city, unit) && !g.units[unit].active && g.cities[city].population == 1 + SETTLER_PEOPLE);
}

// A rival city with one guard, at peace, and an army of player 0 camped `away` tiles from it.
static int camp_beside(int away)
{
    world();
    settle_at(0, 42, 42);
    int city = settle_at(1, 20, 20);
    put(U_SPEARMAN, 1, 20, 20);
    crowd(city, 8);
    g.players[1].techs = 1 << K_BRONZE;
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    for (int i = 0; i < 6; i++) unit_order(&g, put(U_SWORDSMAN, 0, 20 + away, 17 + i), ORDER_FORTIFY);
    unit_reveal(&g, 1, (Point){20, 20}, 6);
    units_see(&g);
    return city;
}

static int soldiers_near(int player, Point at)
{
    int n = 0;
    for (int i = 0; i < g.unit_count; i++) {
        const Unit *u = &g.units[i];
        n += u->active && u->owner == player && unit_is_soldier(u->type) && abs(u->at.x - at.x) <= 2 && abs(u->at.y - at.y) <= 2;
    }
    return n;
}

// Even in peace, soldiers gathering beside a city are answered, and their owner hears of it once.
static void an_army_at_the_border_makes_a_rival_wary(void)
{
    int told = 0, near = 0, far = 0;
    camp_beside(4);
    g.players[1].gold = 150;                    // it can pay for soldiers, here and below
    put(U_SCOUT, 1, 22, 20);                    // it only knows what it sees
    for (int turn = 0; turn < 15; turn++) {
        game_end_turn(&g);
        for (int i = 0; i < g.event_count; i++) told += g.events[i].kind == EVENT_WARY && g.events[i].who == 1 && g.events[i].other == 0;
    }
    near = soldiers_near(1, (Point){20, 20});
    camp_beside(14);
    g.players[1].gold = 150;
    for (int turn = 0; turn < 15; turn++) {
        game_end_turn(&g);
        for (int i = 0; i < g.event_count; i++) CHECK(g.events[i].kind != EVENT_WARY);
    }
    far = soldiers_near(1, (Point){20, 20});
    CHECK_MSG(told == 1, "told %d times", told);
    CHECK_MSG(near >= 3 && near > far, "%d soldiers with an army near, %d without", near, far);
}

// A rival has enough teams of workers for its land, and they do not stand about.
static void rivals_improve_their_land(void)
{
    int worked = 0, done = 0;
    for (int seed = 1; seed <= 8; seed++) {
        game_setup(&g, seed, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 90 && !g.win_kind) game_end_turn(&g);
        for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) {
            const Tile *t = &g.tiles[y][x];
            if (!t->worked || t->density || !map_buildable(&g, x, y)) continue;
            worked++;
            done += t->improved || t->fort;
        }
    }
    CHECK_MSG(done * 100 >= worked * 48, "%d of %d", done, worked);
}

// Soldiers who start behind one another still reach the front, round those who wait there.
static void an_army_does_not_get_stuck_behind_itself(void)
{
    world();
    settle_at(1, 10, 20);
    int city = settle_at(0, 28, 20), first = g.unit_count, front = 0;
    g.players[1].nature = OAKHOLDERS;
    g.cities[city].buildings |= 1 << B_WALLS;
    unit_order(&g, put(U_MUSKETEER, 0, 28, 20), ORDER_FORTIFY);
    // A long pass, three tiles wide.
    for (int x = 13; x < 25; x++) for (int y = 0; y < MAP_SIZE; y++) if (y < 19 || y > 21) g.tiles[y][x].terrain = T_MOUNTAIN;
    for (int i = 0; i < 18; i++) put(U_SWORDSMAN, 1, 11 + i / 3, 19 + i % 3);
    unit_reveal(&g, 1, (Point){20, 20}, 12);
    units_see(&g);
    for (int turn = 0; turn < 8; turn++) game_end_turn(&g);
    for (int i = first; i < g.unit_count; i++) front += !g.units[i].active || g.units[i].at.x >= 24;
    CHECK_MSG(front >= 14, "%d of 18 came through", front);
}

// They bring something against walls, each people in its own measure, and do not sit on their gold.
static void rivals_bring_engines_and_spend_their_gold(void)
{
    int soldiers[PEOPLES] = {0}, shooters[PEOPLES] = {0}, all = 0, shoot = 0, gold = 0, players = 0;
    for (int seed = 1; seed <= 24; seed++) {
        game_setup(&g, seed, 4, 1);
        g.players[0].human = 0;
        while (g.turn < 100 && !g.win_kind) game_end_turn(&g);
        for (int i = 0; i < g.unit_count; i++) {
            const Unit *u = &g.units[i];
            if (!u->active || u->owner == WILD || !unit_is_soldier(u->type)) continue;
            int people = g.players[u->owner].nature % PEOPLES;
            soldiers[people]++; all++;
            if (UNITS[u->type].range > 1) shooters[people]++, shoot++;
        }
        for (int p = 0; p < 4; p++) if (g.players[p].alive) players++, gold += g.players[p].gold;
    }
    CHECK_MSG(shoot * 100 >= all * 15, "%d of %d shoot", shoot, all);
    CHECK_MSG(shooters[STONEKIN] * soldiers[ASHFOLK] > shooters[ASHFOLK] * soldiers[STONEKIN], "Stonekin %d of %d, Ashfolk %d of %d",
              shooters[STONEKIN], soldiers[STONEKIN], shooters[ASHFOLK], soldiers[ASHFOLK]);
    CHECK_MSG(gold < players * 900, "%d gold each", gold / players);
}

static bool on_the_edge(int player, int x, int y)
{
    if (!(g.tiles[y][x].seen >> player & 1)) return false;
    for (int v = -2; v <= 2; v += 2) for (int u = -2; u <= 2; u += 2)
        if (map_inside(x + u, y + v) && !(g.tiles[y + v][x + u].seen >> player & 1)) return true;
    return false;
}

// Explorers go by a list that is only brought up to date where something was revealed.
static void the_edge_of_the_known_world(void)
{
    static bool listed[MAP_SIZE][MAP_SIZE];
    game_setup_world(&g, 3, 4, 1, 0);
    known_forget();
    for (int i = 0; i < 60; i++) {
        int player = i / 20, count;                     // three of them, one after the other
        const Point *list = known_edge(&g, player, &count);
        memset(listed, 0, sizeof listed);
        for (int n = 0; n < count; n++) {
            CHECK(!listed[list[n].y][list[n].x]);
            listed[list[n].y][list[n].x] = true;
        }
        for (int y = 1; y < MAP_SIZE - 1; y++) for (int x = 1; x < MAP_SIZE - 1; x++) CHECK_MSG(listed[y][x] == on_the_edge(player, x, y), "step %d at %d,%d", i, x, y);
        for (int n = 0; n <= i % 3; n++) unit_reveal(&g, player, (Point){(i * 7 + n * 5) % MAP_SIZE, (i * 11 + n) % MAP_SIZE}, 1 + i % 3);
    }
}

// Workers go by the list of tiles for the next road, and it has to say the same as the map of them.
static void the_road_list_is_the_road(void)
{
    int found = 0;
    for (int seed = 1; seed <= 4; seed++) {
        game_setup_world(&g, seed, 4, 1, 0);
        g.players[0].human = false;
        while (g.turn < 60 && !g.win_kind) {
            game_end_turn(&g);
            for (int p = 0; p < 4; p++) {
                roads_plan(&g, p);
                int count, marked = 0;
                const Point *list = roads_wanted(&count);
                for (int i = 0; i < count; i++) CHECK(road_wanted(list[i].x, list[i].y));
                for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) marked += road_wanted(x, y);
                CHECK_MSG(marked == count, "%d marked, %d listed", marked, count);
                found += count;
            }
        }
    }
    CHECK(found > 50);
}

static void one_ai_turn(void) { for (ai_start(&g, 1); ai_step(&g);) {} }

// What a city that is safe makes for a war, when its scout sees so many of a kind on the way.
static int answer_to(int type, int count, int people)
{
    world();
    g.turn = 50;
    int city = settle_at(1, 12, 20), theirs = settle_at(0, 30, 20);
    crowd(city, 2);
    g.cities[city].trade = 0;
    g.cities[city].buildings = 0xFFFF & ~(1 << B_LAUNCH);       // so that only soldiers are left to make
    g.players[1].nature = people;
    g.players[1].techs = 1 << K_BRONZE | 1 << K_IRON | 1 << K_MASONRY | 1 << K_FEUDALISM | 1 << K_RIDING | 1 << K_CHIVALRY;
    put(U_SWORDSMAN, 1, 12, 20);
    for (int i = 0; i < 3; i++) put(U_WORKER, 1, 11 + i, 21);
    put(U_SCOUT, 1, 25, 20);
    for (int i = 0; i < count; i++) put(type, 0, 26 + i % 2, 16 + i);
    unit_reveal(&g, 1, g.cities[theirs].center, 2);
    units_see(&g);
    one_ai_turn();
    return g.cities[city].item;
}

// Spears for an army that will meet riders, and no riders against spears. One of a kind changes nothing.
static void rivals_answer_what_they_see(void)
{
    int plain = answer_to(U_SWORDSMAN, 6, OAKHOLDERS);
    CHECK_MSG(plain == ITEM_UNIT(U_KNIGHT), "%s against swords", item_name(&g, 0, plain));
    CHECK_MSG(answer_to(U_KNIGHT, 6, OAKHOLDERS) == ITEM_UNIT(U_PIKEMAN), "%s against knights", item_name(&g, 0, g.cities[0].item));
    CHECK_MSG(answer_to(U_PIKEMAN, 8, OAKHOLDERS) == ITEM_UNIT(U_SWORDSMAN), "%s against pikes", item_name(&g, 0, g.cities[0].item));
    CHECK(answer_to(U_HORSEMAN, 1, OAKHOLDERS) == plain);
    CHECK(answer_to(U_PIKEMAN, 1, OAKHOLDERS) == plain);
    CHECK_MSG(answer_to(U_PIKEMAN, 8, ASHFOLK) == ITEM_UNIT(U_KNIGHT), "Ashfolk make %s", item_name(&g, 0, g.cities[0].item));     // they ride whatever comes
}

// More engines for a siege of a city that is held well than for one that is nearly open.
static int engines_for(bool strong)
{
    world();
    g.turn = 50;
    int city = settle_at(1, 12, 20), theirs = settle_at(0, 30, 20);
    crowd(city, 2);
    g.cities[city].trade = 0;
    g.cities[city].buildings = 0xFFFF & ~(1 << B_LAUNCH);
    g.players[1].nature = OAKHOLDERS;
    g.players[1].techs = 1 << K_BRONZE | 1 << K_IRON | 1 << K_MATHEMATICS;
    for (int i = 0; i < 16; i++) put(U_WORKER, 1, 4 + i, 24);
    for (int i = 0; i < 6; i++) put(i < 4 ? U_SWORDSMAN : U_CATAPULT, 1, 12 + i % 2, 20 - i / 2);       // a third of them shoot
    if (strong) { g.cities[theirs].buildings |= 1 << B_WALLS; unit_order(&g, put(U_PIKEMAN, 0, 30, 20), ORDER_FORTIFY); }
    put(U_SCOUT, 1, 28, 21);                        // has a look at who is there
    unit_reveal(&g, 1, g.cities[theirs].center, 2);
    units_see(&g);
    one_ai_turn();
    return g.cities[city].item;
}

static void engines_go_where_the_walls_are(void)
{
    int strong = engines_for(true), open = engines_for(false);
    CHECK_MSG(strong == ITEM_UNIT(U_CATAPULT) && open == ITEM_UNIT(U_SWORDSMAN), "%s for a strong city, %s for an open one", item_name(&g, 0, strong), item_name(&g, 0, open));
}

// One warship is no answer to a fleet.
static int item_with_boats(int boats)
{
    world();
    g.turn = 50;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 21; x < MAP_SIZE; x++) g.tiles[y][x] = (Tile){.terrain = T_COAST, .sea = 1, .city = NO_CITY};
    int city = settle_at(1, 20, 20);
    settle_at(1, 8, 10); settle_at(1, 8, 20); settle_at(1, 8, 32);
    for (int i = 0; i < g.city_count; i++) put(U_SPEARMAN, 1, g.cities[i].center.x, g.cities[i].center.y);
    for (int i = 0; i < 6; i++) put(U_WORKER, 1, 12 + i, 20);
    crowd(city, 2);
    g.cities[city].buildings = 0xFFFF & ~(1 << B_LAUNCH);
    g.players[1].techs = 1u << K_BRONZE | 1u << K_IRON | 1u << K_SAILING | 1u << K_NAVIGATION;
    g.players[1].nature = REEDFOLK;
    g.cities[city].build_store = 38;
    put(U_WAR_GALLEY, 1, 36, 20);
    for (int i = 0; i < boats; i++) put(U_WAR_GALLEY, 0, 37, 19 + i);
    units_see(&g);
    one_ai_turn();
    return g.cities[city].item;
}

static void a_fleet_is_answered_with_warships(void)
{
    int one = item_with_boats(1), many = item_with_boats(4);
    CHECK_MSG(one != ITEM_UNIT(U_WAR_GALLEY) && many == ITEM_UNIT(U_WAR_GALLEY), "%s for one boat, %s for four", item_name(&g, 0, one), item_name(&g, 0, many));
}

// A guard with the enemy at the gate gets the arms its people know how to make.
static void guards_in_danger_get_better_arms(void)
{
    world();
    settle_at(0, 30, 20);
    int city = settle_at(1, 12, 20), guard = put(U_WARRIOR, 1, 12, 20);
    g.players[1].techs = 1 << K_BRONZE;
    put(U_SWORDSMAN, 0, 14, 20);
    units_see(&g);
    one_ai_turn();
    CHECK_MSG(g.units[guard].type == U_SPEARMAN, "%s in %d", UNITS[g.units[guard].type].name, city);
}

// With gold for one of them, the guard beside the enemy goes before soldiers who have nothing to fear.
static void arms_go_where_they_matter(void)
{
    world();
    settle_at(0, 40, 40);
    settle_at(1, 8, 40); settle_at(1, 20, 20);
    int idle = put(U_SPEARMAN, 1, 8, 40), guard = put(U_SPEARMAN, 1, 20, 20);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    g.players[1].techs = 1 << K_BRONZE | 1 << K_IRON | 1 << K_MASONRY | 1 << K_FEUDALISM;
    g.players[1].gold = 60;
    for (int i = 0; i < 4; i++) unit_order(&g, put(U_SWORDSMAN, 0, 24, 18 + i), ORDER_FORTIFY);
    put(U_SCOUT, 1, 22, 20);
    units_see(&g);
    one_ai_turn();
    CHECK_MSG(g.units[guard].type == U_PIKEMAN && g.units[idle].type == U_SPEARMAN, "guard %s, idle %s", UNITS[g.units[guard].type].name, UNITS[g.units[idle].type].name);
}

// While the army is still too small for the walls, riders sit on the fields.
static void riders_raid_a_city_that_is_too_strong(void)
{
    world();
    settle_at(1, 12, 20);
    int city = settle_at(0, 24, 20);
    crowd(city, 6);
    g.cities[city].buildings |= 1 << B_WALLS;
    unit_order(&g, put(U_MUSKETEER, 0, 24, 20), ORDER_FORTIFY);
    put(U_SPEARMAN, 1, 12, 20);
    int rider = put(U_HORSEMAN, 1, 18, 20);
    unit_reveal(&g, 1, (Point){24, 20}, 6);
    int raids = 0;
    for (int turn = 0; turn < 4; turn++) {
        for (int y = 14; y <= 26; y++) for (int x = 18; x <= 30; x++) g.tiles[y][x].visible |= 2;
        ai_start(&g, 1);
        while (ai_step(&g)) {}
        const Unit *u = &g.units[rider];
        raids += u->active && g.tiles[u->at.y][u->at.x].worked && g.tiles[u->at.y][u->at.x].city == city;
        units_refresh(&g);
    }
    CHECK_MSG(raids >= 2, "on their fields %d turns of 4", raids);
}

// Two who came through alone do not wait to be cut down.
static void a_few_in_front_of_many_go_back(void)
{
    world();
    settle_at(1, 10, 20);
    int city = settle_at(0, 26, 20);
    g.cities[city].buildings |= 1 << B_WALLS;
    unit_order(&g, put(U_MUSKETEER, 0, 26, 20), ORDER_FORTIFY);
    for (int i = 0; i < 7; i++) put(U_MUSKETEER, 0, 23 + i / 4, 17 + i % 4);
    put(U_SPEARMAN, 1, 10, 20);
    int ours[2];
    for (int i = 0; i < 2; i++) ours[i] = put(U_SWORDSMAN, 1, 21, 19 + i);
    put(U_SCOUT, 1, 24, 22);                        // sees who is in the city
    g.players[1].target_city = city;
    g.players[1].marching = 5;
    unit_reveal(&g, 1, (Point){26, 20}, 6);
    units_see(&g);
    one_ai_turn();
    for (int i = 0; i < 2; i++) CHECK_MSG(g.units[ours[i]].at.x < 21, "at %d,%d", g.units[ours[i]].at.x, g.units[ours[i]].at.y);
}

// What a rival fears stays with that rival, when a person's scout has walked by itself.
static void fears_are_not_passed_on(void)
{
    world();
    settle_at(0, 12, 20);
    int scout = put(U_SCOUT, 0, 14, 20);
    ai.threatened = 0; ai.worry[0] = 50; ai.foe_planes = 3;
    ai_scout(&g, scout);
    CHECK(ai.threatened == -1 && !ai.worry[0] && !ai.foe_planes);
}

// Gold that is put aside for better arms is not spent on a building.
static void gold_for_arms_is_kept(void)
{
    for (int saving = 0; saving < 2; saving++) {
        world();
        int city = settle_at(1, 12, 20);
        put(U_SPEARMAN, 1, 12, 20);
        g.players[1].gold = 400;
        g.cities[city].item = ITEM_BUILDING(B_MONUMENT);
        ai.player = 1; ai.threatened = -1;
        memset(ai.danger, 0, sizeof ai.danger); memset(ai.worry, 0, sizeof ai.worry);
        ai.saving = saving ? 400 : 0;
        ai_run_city(&g, city);
        ai_buy(&g);
        CHECK_MSG((g.players[1].gold == 400) == saving, "saving %d, gold %d", saving, g.players[1].gold);
    }
    ai.saving = 0;
}

// A city that is about to need water gets an aqueduct, however much a bank would bring.
static void cities_make_what_pays_back(void)
{
    world();
    int city = settle_at(1, 20, 20);
    City *c = &g.cities[city];
    ai.player = 1; ai.threatened = -1; ai.wary = -1;
    memset(ai.danger, 0, sizeof ai.danger); memset(ai.worry, 0, sizeof ai.worry);
    g.players[1].nature = OAKHOLDERS;
    g.players[1].techs = 1ull << K_POTTERY | 1ull << K_BANKING | 1ull << K_MATHEMATICS;
    *c = (City){.owner = 1, .center = c->center, .low = c->low, .high = c->high, .tiles = c->tiles, .population = DRY_POPULATION, .food = 20, .production = 5, .trade = 50, .links = LINKS_MAX};
    for (int i = 0; i < 3; i++) put(U_WORKER, 1, 25 + i, 25);
    CHECK_MSG(ai_pick_item(&g, city, false) == ITEM_BUILDING(B_AQUEDUCT), "%s for a full city", item_name(&g, 0, ai_pick_item(&g, city, false)));
    c->population = 5;
    CHECK_MSG(ai_pick_item(&g, city, false) == ITEM_BUILDING(B_GRANARY), "%s for one that grows", item_name(&g, 0, ai_pick_item(&g, city, false)));
    c->population = 9;                                  // it will be full before long, but sooner with one
    c->food = 12;
    c->links = 0;
    c->trade = 10;
    CHECK_MSG(ai_pick_item(&g, city, false) == ITEM_BUILDING(B_GRANARY), "%s for one with little room left", item_name(&g, 0, ai_pick_item(&g, city, false)));
    c->population = 5;
    c->links = LINKS_MAX;
    c->trade = 50;
    c->food = 0;
    CHECK_MSG(ai_pick_item(&g, city, false) == ITEM_BUILDING(B_BANK), "%s for one that does not", item_name(&g, 0, ai_pick_item(&g, city, false)));
}

// A city finishes one thing a turn at most, so where tanks take no longer than riflemen, it makes tanks.
static int guard_from(int production)
{
    world();
    int city = settle_at(1, 20, 20);
    ai.player = 1; ai.threatened = -1; ai.wary = -1;
    memset(ai.danger, 0, sizeof ai.danger); memset(ai.worry, 0, sizeof ai.worry); memset(ai.guards, 0, sizeof ai.guards);
    memset(ai.held_more, 0, sizeof ai.held_more); memset(ai.met_more, 0, sizeof ai.met_more);
    ai.danger[20][20] = 50, ai.outarmed = false;
    g.players[1].nature = OAKHOLDERS;
    g.players[1].techs = ~0u & ~(1u << K_SAILING);
    g.cities[city].production = production;
    int item = ai_pick_item(&g, city, true);
    ai.danger[20][20] = 0;
    return item;
}

static void large_cities_make_better_soldiers(void)
{
    int small = guard_from(20), large = guard_from(UNITS[U_TANK].cost);
    CHECK_MSG(small == ITEM_UNIT(U_RIFLEMAN), "%s from a small city", item_name(&g, 1, small));
    CHECK_MSG(large == ITEM_UNIT(U_TANK), "%s from a large one", item_name(&g, 1, large));
}

// The first city in the list does not get all the gold: it goes where it saves the most.
static void gold_goes_where_it_saves_most(void)
{
    world();
    int first = settle_at(1, 12, 20), second = settle_at(1, 30, 20);
    ai.player = 1; ai.threatened = -1; ai.saving = 0;
    memset(ai.danger, 0, sizeof ai.danger); memset(ai.worry, 0, sizeof ai.worry);
    g.cities[first].item = ITEM_BUILDING(B_MONUMENT);
    g.cities[second].item = ITEM_UNIT(U_SETTLER);
    g.players[1].gold = 120;
    ai_buy(&g);
    CHECK(g.players[1].gold < 120 && city_buy_cost(&g, first) && !city_buy_cost(&g, second));
}

// Farms for the hungry; and where there is plenty, a mine that people would leave their grass for.
static void workers_give_a_city_what_it_lacks(void)
{
    for (int hungry = 0; hungry < 2; hungry++) {
        world();
        int city = settle_at(0, 20, 20), farms = 0, mines = 0;
        crowd(0, hungry ? 4 : 10);                    // a small one would rather grow, even when it is fed
        g.tiles[18][18] = g.tiles[18][19] = (Tile){.terrain = T_HILLS, .city = NO_CITY};
        city_assign_workers(&g);
        CHECK(!g.tiles[18][18].worked);
        g.cities[city].food = hungry ? 0 : 6;
        g.tiles[17][18].improved = 1;                 // where the worker stands
        int w = put(U_WORKER, 0, 18, 17);
        ai_worker(&g, w);
        for (int i = 0; i < 3; i++) if (!g.units[w].order) { g.units[w].moves = 2; ai_worker(&g, w); }
        int terrain = g.tiles[g.units[w].at.y][g.units[w].at.x].terrain;
        farms += terrain == T_GRASS, mines += terrain == T_HILLS;
        CHECK_MSG(g.units[w].order == ORDER_IMPROVE && (hungry ? farms : mines), "hungry %d: terrain %d", hungry, terrain);
    }
}

// The others have farms to make: a road brings no food.
static void one_team_builds_the_road(void)
{
    world();
    settle_at(0, 20, 20);
    settle_at(0, 27, 20);
    crowd(0, 6);
    crowd(1, 6);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 21; x < MAP_SIZE; x++) g.tiles[y][x].improved = 1;       // what is left lies the other way
    city_assign_workers(&g);
    for (int y = 18; y <= 22; y++) g.tiles[y][18].worked = 1, g.tiles[y][18].city = 0;
    int teams[3], roads = 0, farms = 0;
    for (int i = 0; i < 3; i++) teams[i] = put(U_WORKER, 0, 20, 19 + i);
    for (int turn = 0; turn < 3; turn++)
        for (int i = 0; i < 3; i++) {
            Unit *u = &g.units[teams[i]];
            if (!u->order) u->moves = 2;
            ai_worker(&g, teams[i]);
        }
    for (int i = 0; i < 3; i++) roads += g.units[teams[i]].order == ORDER_ROAD, farms += g.units[teams[i]].order == ORDER_IMPROVE;
    CHECK_MSG(roads == 1 && farms == 2, "%d on the road and %d on farms", roads, farms);
}

// On Hard, where nobody blunders.
static void rivals_spread_early(void)
{
    int cities = 0, rivals = 0;
    for (int seed = 1; seed <= 8; seed++) {
        game_setup_with(&g, &(GameSetup){.seed = seed, .players = 4, .difficulty = 2, .people = {ANYONE, ANYONE, ANYONE, ANYONE}});
        g.players[0].human = false;
        while (g.turn < 30) game_end_turn(&g);
        for (int p = 0; p < 4; p++) cities += player_cities(&g, p), rivals++;
    }
    CHECK_MSG(cities >= rivals * 5, "%d cities for %d rivals on turn 30", cities, rivals);
}

static void rivals_leave_cities_for_people_to_found(void)
{
    for (int size = 0; size <= MAP_LARGE; size += MAP_LARGE) {
        game_setup_with(&g, &(GameSetup){.seed = 3, .players = 4, .difficulty = 2, .size = size, .people = {ANYONE, ANYONE, ANYONE, ANYONE}});
        g.players[0].human = false;
        while (g.turn < 90 && !g.win_kind) game_end_turn(&g);
        // Those on their way when the last places are near may still get there.
        CHECK_MSG(g.city_count < MAX_CITIES - CITIES_LEFT / 2, "%d cities on turn %d", g.city_count, g.turn);
    }
}

static void settlers_like_hills_among_the_grass(void)
{
    world();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 21; x < MAP_SIZE; x++) if ((x + y) % 3 == 0) g.tiles[y][x].terrain = T_HILLS;
    settle_at(1, 20, 20);
    settle_at(0, 40, 40);
    unit_reveal(&g, 1, (Point){20, 20}, 12);
    unit_add(&g, U_SETTLER, 1, (Point){20, 18});
    int before = g.city_count;
    for (int i = 0; i < 15 && g.city_count == before; i++) game_end_turn(&g);
    CHECK(g.city_count > before);
    CHECK_MSG(g.cities[before].center.x > 20, "it went to %d, %d", g.cities[before].center.x, g.cities[before].center.y);
}

// Three rivals beside each other: 1 is at war with 2 and tired of it, and 3 has no war.
static void three_rivals(int gold)
{
    world();
    g.player_count = 4;
    g.turn = 90;
    for (int p = 1; p < 4; p++) {
        g.players[p] = (Player_State){.alive = 1, .researching = NO_TECH, .target_city = NO_CITY, .gold = 20, .nature = OAKHOLDERS};
        settle_at(p, p * 12, 20);
        unit_reveal(&g, p, (Point){24, 20}, 24);
        for (int i = 0; i < 4; i++) put(U_SWORDSMAN, p, p * 12 + i % 2, 20 + i / 2);
    }
    for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) g.players[a].relation[b] = a && b ? PEACE : UNMET, g.players[a].since[b] = 40;
    g.players[1].relation[2] = g.players[2].relation[1] = WAR;
    g.players[1].gold = gold;
    units_see(&g);
}

// The other wants to fight on, until it is paid to stop.
static void a_tired_rival_buys_peace(void)
{
    for (int rich = 0; rich < 2; rich++) {
        three_rivals(0);
        g.players[1].nature = TIDEWARDENS, g.players[2].nature = FROSTMERE;
        g.players[1].since[2] = g.players[2].since[1] = 30;
        for (int i = 0; i < 6; i++) put(U_SWORDSMAN, 2, 22 + i, 23);
        int price = ai_peace_price(&g, 2, 1);
        CHECK_MSG(ai_accepts_peace(&g, 1, 2) && price > 0 && price != PEACE_NEVER, "price %d", price);
        g.players[1].gold = rich ? price + 50 : price;
        one_ai_turn();
        CHECK_MSG(at_war(&g, 1, 2) == !rich, "rich %d", rich);
        if (rich) CHECK_MSG(g.players[2].gold == 20 + price, "the other has %d", g.players[2].gold);
    }
}

// With gold to spare it gives a neighbor a present, and asks that one to join its war.
static void a_rich_rival_finds_help_in_its_war(void)
{
    for (int rich = 0; rich < 2; rich++) {
        three_rivals(rich ? 2000 : 30);
        g.players[1].nature = FROSTMERE;
        g.players[1].since[2] = g.players[2].since[1] = 1;
        ties_warm(&g, 3, 1, 4);
        one_ai_turn();
        CHECK_MSG(at_war(&g, 1, 2) && at_war(&g, 3, 2) == rich, "rich %d", rich);
        CHECK(!at_war(&g, 1, 3));
        CHECK(rich == (g.players[3].gold > 20));
        bool told = !rich;
        for (int i = 0; i < g.event_count; i++) told |= g.events[i].kind == EVENT_WAR && g.events[i].who == 3 && g.events[i].what == CAUSE_PAID;
        CHECK(told);
    }
}

// Now is the time for the Ashfolk once they ride, but no longer when everyone else has better riders too.
static void a_people_knows_its_best_years(void)
{
    world();
    g.players[1].people = ASHFOLK + 1;
    CHECK(!ai_own_soldier(&g, 1) && !ai_in_its_prime(&g, 1));
    g.players[1].techs = 1 << K_RIDING;
    CHECK(ai_own_soldier(&g, 1) && ai_in_its_prime(&g, 1));
    g.players[1].techs |= 1 << K_CHIVALRY;
    CHECK(!ai_own_soldier(&g, 1) && !ai_in_its_prime(&g, 1));
    g.players[1] = (Player_State){.alive = 1, .people = FROSTMERE + 1, .techs = 1 << K_BRONZE};
    CHECK(ai_own_soldier(&g, 1) && !ai_in_its_prime(&g, 1));             // its guards hold, and that is no reason to attack
    g.players[1].people = REEDFOLK + 1;
    CHECK(!ai_own_soldier(&g, 1));
    // They learn what it takes sooner than others.
    g.players[1] = (Player_State){.alive = 1, .people = ASHFOLK + 1, .nature = OAKHOLDERS, .techs = 1 << K_POTTERY | 1 << K_BRONZE | 1 << K_WRITING};
    int own = ai_pick_tech(&g, 1);
    g.players[1].people = 0;
    CHECK_MSG(own == K_RIDING && ai_pick_tech(&g, 1) != K_RIDING, "%s", TECHNOLOGIES[own].name);
}

// An army waits on the shore, and its people fear a stronger neighbor: boats, not still more soldiers.
static void soldiers_on_the_shore_get_boats(void)
{
    world();
    g.turn = 60;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 21; x < 28; x++) g.tiles[y][x].terrain = T_OCEAN;
    for (int i = 0; i < MAP_SIZE; i++) g.tiles[i][0].terrain = g.tiles[i][MAP_SIZE - 1].terrain = g.tiles[0][i].terrain = g.tiles[MAP_SIZE - 1][i].terrain = T_OCEAN;
    map_mark_sea(&g);
    int city = settle_at(1, 20, 20), theirs = settle_at(0, 30, 20);
    crowd(city, 2);
    g.cities[city].buildings = 0xFFFF & ~(1 << B_LAUNCH);
    g.players[1].nature = OAKHOLDERS;
    g.players[1].techs = 1u << K_BRONZE | 1u << K_IRON | 1u << K_SAILING;
    for (int i = 0; i < 3; i++) put(U_WORKER, 1, 16 + i, 24);
    for (int i = 0; i < 8; i++) put(U_SWORDSMAN, 1, 20 - i % 4, 20 + i / 4);
    for (int i = 0; i < 20; i++) put(U_SWORDSMAN, 0, 40 + i % 5, 30 + i / 5);
    unit_reveal(&g, 1, g.cities[theirs].center, 2);
    units_see(&g);
    one_ai_turn();
    CHECK(ai.outarmed && ai.overseas);
    CHECK_MSG(g.cities[city].item == ITEM_UNIT(U_GALLEY), "%s", item_name(&g, 1, g.cities[city].item));
}

int main(void)
{
    RUN(a_tired_rival_buys_peace); RUN(a_rich_rival_finds_help_in_its_war); RUN(a_people_knows_its_best_years); RUN(soldiers_on_the_shore_get_boats);
    RUN(fears_are_not_passed_on); RUN(gold_for_arms_is_kept); RUN(cities_make_what_pays_back); RUN(gold_goes_where_it_saves_most); RUN(large_cities_make_better_soldiers); RUN(workers_give_a_city_what_it_lacks); RUN(one_team_builds_the_road); RUN(rivals_spread_early); RUN(rivals_leave_cities_for_people_to_found); RUN(settlers_like_hills_among_the_grass); RUN(rivals_answer_what_they_see); RUN(guards_in_danger_get_better_arms); RUN(arms_go_where_they_matter);
    RUN(engines_go_where_the_walls_are); RUN(a_fleet_is_answered_with_warships);
    RUN(riders_raid_a_city_that_is_too_strong); RUN(a_few_in_front_of_many_go_back);
    RUN(an_army_does_not_get_stuck_behind_itself);
    RUN(rivals_bring_engines_and_spend_their_gold);
    RUN(an_army_at_the_border_makes_a_rival_wary);
    RUN(rivals_improve_their_land);
    RUN(joining_a_city_brings_its_people);
    RUN(settlers_with_little_room_settle_closer);
    RUN(settlers_with_no_room_go_home);
    RUN(only_a_few_go_looking_for_an_enemy);
    RUN(people_get_a_grace_period);
    RUN(rivals_play_sound_games); RUN(island_games_are_sound_too); RUN(so_are_continents_and_large_worlds); RUN(rivals_defend_and_take_open_cities); RUN(automatic_workers_keep_going);
    RUN(busy_workers_leave_when_enemies_come); RUN(an_enemy_out_of_sight_scares_nobody); RUN(workers_in_a_city_stay_inside); RUN(those_in_danger_do_not_all_hide_in_one_place); RUN(automatic_workers_stay_automatic); RUN(settlers_turn_back_from_an_enemy);
    RUN(workers_do_not_all_go_to_the_same_place); RUN(settlers_do_not_share_a_site); RUN(rivals_choose_what_to_build); RUN(guards_stay_when_more_enemies_are_near); RUN(same_seed_same_game); RUN(the_road_list_is_the_road); RUN(the_edge_of_the_known_world);
    return FINISH();
}
