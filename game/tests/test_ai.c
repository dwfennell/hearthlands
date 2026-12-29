#include "world.h"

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
        if (unit_aboard(&g, i)) {
            int boat = unit_soldier_at(&g, a->at);
            CHECK_MSG(boat >= 0 && g.units[boat].owner == a->owner && unit_cargo_count(&g, boat) <= unit_capacity(g.units[boat].type), "seed %d turn %d: %s in the water", seed, g.turn, UNITS[a->type].name);
        }
        CHECK((unit_is_boat(a->type) ? afloat : afloat || map_buildable(&g, a->at.x, a->at.y)) && a->damage < HEALTH && (a->owner == WILD || g.players[a->owner].alive));
        for (int j = 0; j < i; j++) {
            const Unit *b = &g.units[j];
            if (!b->active || unit_aboard(&g, i) || unit_aboard(&g, j) || b->at.x != a->at.x || b->at.y != a->at.y) continue;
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

int main(void)
{
    RUN(joining_a_city_brings_its_people);
    RUN(settlers_with_little_room_settle_closer);
    RUN(settlers_with_no_room_go_home);
    RUN(only_a_few_go_looking_for_an_enemy);
    RUN(people_get_a_grace_period);
    RUN(rivals_play_sound_games); RUN(island_games_are_sound_too); RUN(rivals_defend_and_take_open_cities); RUN(automatic_workers_keep_going); RUN(same_seed_same_game);
    return FINISH();
}
