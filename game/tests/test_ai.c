#include "world.h"
#include "../src/rules/air.h"

// Everything that must hold in any game, however long.
static void check_world(int seed)
{
    int people[MAX_CITIES] = {0}, tiles[MAX_CITIES] = {0};
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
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
        for (int p = 0; p < 4; p++) techs += __builtin_popcount(g.players[p].techs);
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
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].worked = 0;
    g.tiles[17][34] = g.tiles[29][34] = (Tile){.terrain = T_GRASS, .city = 0, .worked = 1};
    int a = put(U_WORKER, 0, 34, 23), b = put(U_WORKER, 0, 35, 23);
    ai_worker(&g, a);
    ai_worker(&g, b);
    CHECK((g.units[a].at.y - 23) * (g.units[b].at.y - 23) < 0);         // one up, one down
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

// Rivals trade on rivers once they are fed, and still farm.
static void rivals_choose_what_to_build(void)
{
    int posts = 0, on_rivers = 0, others = 0;
    for (int seed = 1; seed <= 4; seed++) {
        game_setup(&g, seed, 4, 1);
        for (int i = 0; i < 70 && !g.win_kind; i++) game_end_turn(&g);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
            const Tile *t = &g.tiles[y][x];
            if (t->post) { posts++; on_rivers += t->river; CHECK(t->improved && !t->fort && !t->density); } else others += t->improved;
        }
    }
    CHECK_MSG(posts > 20 && others > posts && on_rivers * 2 > posts, "%d posts, %d on rivers, %d others", posts, on_rivers, others);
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
    put(U_SCOUT, 1, 22, 20);                    // it only knows what it sees
    for (int turn = 0; turn < 15; turn++) {
        game_end_turn(&g);
        for (int i = 0; i < g.event_count; i++) told += g.events[i].kind == EVENT_WARY && g.events[i].who == 1 && g.events[i].other == 0;
    }
    near = soldiers_near(1, (Point){20, 20});
    camp_beside(14);
    for (int turn = 0; turn < 15; turn++) {
        game_end_turn(&g);
        for (int i = 0; i < g.event_count; i++) CHECK(g.events[i].kind != EVENT_WARY);
    }
    far = soldiers_near(1, (Point){20, 20});
    CHECK_MSG(told == 1, "told %d times", told);
    CHECK_MSG(near >= 3 && near > far, "%d soldiers with an army near, %d without", near, far);
}

// Over many games the peoples go about it in ways that can be told apart.
static void peoples_have_their_own_ways(void)
{
    int games[PEOPLES] = {0}, first[PEOPLES] = {0}, wars[PEOPLES] = {0};
    for (int seed = 1; seed <= 12; seed++) {
        game_setup_with(&g, &(GameSetup){.seed = seed, .players = 4, .difficulty = 1, .people = {ASHFOLK, TIDEWARDENS, OAKHOLDERS, FROSTMERE}});
        g.players[0].human = 0;
        bool fought[4] = {false};
        for (int p = 0; p < 4; p++) games[g.players[p].nature]++;
        while (g.turn < 90 && !g.win_kind) {
            game_end_turn(&g);
            for (int i = 0; i < g.event_count; i++) {
                const Event *e = &g.events[i];
                if (e->kind != EVENT_WAR || e->who > 3 || e->extra) continue;       // extra: only standing by an ally
                wars[g.players[e->who].nature]++;
                if (!fought[e->who]) first[g.players[e->who].nature] += 90 - g.turn;
                fought[e->who] = true;
            }
        }
    }
    CHECK_MSG(wars[ASHFOLK] > wars[TIDEWARDENS] && wars[ASHFOLK] > wars[FROSTMERE], "wars: Ashfolk %d, Tidewardens %d, Frostmere %d", wars[ASHFOLK], wars[TIDEWARDENS], wars[FROSTMERE]);
    CHECK_MSG(first[ASHFOLK] * 2 > first[TIDEWARDENS] * 3, "raids come early: %d, %d", first[ASHFOLK], first[TIDEWARDENS]);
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

int main(void)
{
    RUN(an_army_does_not_get_stuck_behind_itself);
    RUN(rivals_bring_engines_and_spend_their_gold);
    RUN(an_army_at_the_border_makes_a_rival_wary);
    RUN(peoples_have_their_own_ways);
    RUN(rivals_improve_their_land);
    RUN(joining_a_city_brings_its_people);
    RUN(settlers_with_little_room_settle_closer);
    RUN(settlers_with_no_room_go_home);
    RUN(only_a_few_go_looking_for_an_enemy);
    RUN(people_get_a_grace_period);
    RUN(rivals_play_sound_games); RUN(island_games_are_sound_too); RUN(rivals_defend_and_take_open_cities); RUN(automatic_workers_keep_going);
    RUN(workers_do_not_all_go_to_the_same_place); RUN(settlers_do_not_share_a_site); RUN(rivals_choose_what_to_build); RUN(guards_stay_when_more_enemies_are_near); RUN(same_seed_same_game); RUN(the_road_list_is_the_road); RUN(the_edge_of_the_known_world);
    return FINISH();
}
