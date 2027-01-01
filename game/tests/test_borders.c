// What closed borders do to those who have to live with them.
#include "world.h"
#include "../src/rules/ai_parts.h"

static void hold_the_pass(void)
{
    for (int y = 23; y <= 25; y++) for (int x = 22; x <= 26; x++) if (!g.tiles[y][x].density) g.tiles[y][x].city = 2;
}

// 0 in the west and 1 in the east, at war, with the land of 2 in the only pass, closed to 0.
static void a_shut_pass(bool open_beside)
{
    world();
    g.player_count = 3;
    g.players[2] = g.players[1];
    for (int p = 0; p < 3; p++) g.players[p].human = false;
    for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) if (a != b) g.players[a].relation[b] = PEACE, g.players[a].since[b] = 0;
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 22; x <= 26; x++) if ((y < 23 || y > 25) && !(open_beside && y < 3)) g.tiles[y][x].terrain = T_MOUNTAIN;
    settle_at(0, 8, 24);
    settle_at(1, 40, 24);
    settle_at(2, 24, 24);
    hold_the_pass();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 7;
    tech_learn(&g, 2, BORDER_TECH);
    for (g.seed = 1; border_closed(&g, 2, 0) == false; g.seed++) {}
    for (int i = 0; i < 8; i++) put(U_KNIGHT, 0, 6 + i % 4, 22 + i / 4), put(U_KNIGHT, 1, 38 + i % 4, 22 + i / 4);
}

static void look(int player) { ai_start(&g, player); while (ai_phase() < AI_CITIES) ai_step(&g); }

static void an_army_needs_an_open_way(void)
{
    a_shut_pass(true);
    look(0);
    CHECK_MSG(g.players[0].target_city == 1, "target %d, relation %d, stance %d", g.players[0].target_city, g.players[0].relation[1], g.players[0].stance);
    a_shut_pass(false);
    look(0);
    CHECK_MSG(g.players[0].target_city == NO_CITY && g.players[0].stance == STANCE_DEFEND, "target %d", g.players[0].target_city);
    CHECK(ai_within_walking(&g, 2));                     // a war with those would open their land
    CHECK(!ai_within_walking(&g, 1));
}

static void guards_go_where_they_can(void)
{
    a_shut_pass(false);
    int far_city = settle_at(0, 30, 24);
    hold_the_pass();
    for (int i = 0; i < g.unit_count; i++) if (g.units[i].owner == 0) g.units[i].at.y = 2;     // out of the way
    put(U_SPEARMAN, 0, 8, 24);
    put(U_SPEARMAN, 0, 21, 24);
    put(U_KNIGHT, 1, 31, 25);
    look(0);
    CHECK_MSG(!ai.guards[far_city], "%d", ai.guards[far_city]);
}

static void scouts_pass_a_village_they_cannot_reach(void)
{
    a_shut_pass(true);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 27; x < MAP_SIZE; x++) g.tiles[y][x].seen = 0;
    g.tiles[24][22].hut = true;
    int scout = put(U_SCOUT, 0, 21, 21);
    Point last = {0};
    for (int i = 0; i < 6; i++) { last = g.units[scout].at; ai_scout(&g, scout); units_refresh(&g); }
    CHECK_MSG(g.units[scout].at.x != last.x || g.units[scout].at.y != last.y, "stands at %d,%d", last.x, last.y);
}

static void nobody_is_sent_over_the_water(void)
{
    world();
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (x != 23 && (x < 20 || x > 26)) {} else if (x == 23) g.tiles[y][x] = (Tile){.terrain = T_OCEAN, .sea = 1, .city = NO_CITY};
    settle_at(1, 21, 20);
    tech_learn(&g, 1, BORDER_TECH);
    for (g.seed = 1; !border_closed(&g, 1, 0); g.seed++) {}
    for (int y = 16; y <= 24; y++) for (int x = 17; x < 23; x++) if (!g.tiles[y][x].density) g.tiles[y][x].city = 0;
    int walker = put(U_WARRIOR, 0, 22, 20);
    units_leave_shut_land(&g);
    CHECK_MSG(g.units[walker].at.x < 17 || g.units[walker].at.y < 16 || g.units[walker].at.y > 24, "at %d,%d", g.units[walker].at.x, g.units[walker].at.y);
    CHECK(g.units[walker].at.x < 23);
}

// With no room anywhere they stay, and it is not news every turn.
static void nowhere_to_go_is_not_news(void)
{
    world();
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (x < 20 || x > 22 || y < 20 || y > 22) g.tiles[y][x] = (Tile){.terrain = T_OCEAN, .sea = 1, .city = NO_CITY};
    settle_at(1, 21, 21);
    tech_learn(&g, 1, BORDER_TECH);
    for (g.seed = 1; !border_closed(&g, 1, 0); g.seed++) {}
    for (int y = 20; y <= 22; y++) for (int x = 20; x <= 22; x++) if (!g.tiles[y][x].density) g.tiles[y][x].city = 0;
    int walker = put(U_WARRIOR, 0, 20, 20);
    g.event_count = 0;
    units_leave_shut_land(&g);
    CHECK_MSG(g.units[walker].at.x == 20 && !g.event_count, "%d events", g.event_count);
}

static void nobody_settles_in_the_land_of_others(void)
{
    world();
    settle_at(1, 20, 20);
    for (int x = 23; x < 26; x++) CHECK(land_holder(&g, x, 20) == NOBODY);
    g.cities[0].owner = 1;
    g.tiles[20][24].city = 0;                       // as if they reached further
    int s = put(U_SETTLER, 0, 24, 20);
    CHECK(!unit_can_found(&g, s));
    g.cities[0].owner = 0;
    CHECK(unit_can_found(&g, s));                   // but in one's own, if there is room
}

int main(void)
{
    RUN(nobody_settles_in_the_land_of_others); RUN(an_army_needs_an_open_way); RUN(guards_go_where_they_can); RUN(scouts_pass_a_village_they_cannot_reach);
    RUN(nobody_is_sent_over_the_water); RUN(nowhere_to_go_is_not_news);
    return FINISH();
}
