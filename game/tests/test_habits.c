// What tells one people from another when rivals play them: their land, their armies and how they treat others.
#include "world.h"
#include "../src/rules/ai_parts.h"
#include "../src/view/player.h"

// What the workers of these people have made of a meadow with a city in it.
static void till(int people, bool human, int *farms, int *posts)
{
    world();
    g.players[0].human = human, g.players[0].nature = people;
    int city = settle_at(0, 20, 20), team = put(U_WORKER, 0, 20, 20);
    crowd(city, 16);
    g.cities[city].buildings |= 1 << B_TEMPLE | 1 << B_WALLS | 1 << B_MONUMENT;       // with room for more
    g.cities[city].food = 4;
    *farms = *posts = 0;
    for (int i = 0; i < 60; i++) {
        g.units[team].moves = 2;
        ai_worker(&g, team);
        Unit *u = &g.units[team];
        if (u->order != ORDER_IMPROVE && u->order != ORDER_POST) continue;
        Tile *t = &g.tiles[u->at.y][u->at.x];
        t->improved = 1, t->post = u->order == ORDER_POST;
        *farms += !t->post, *posts += t->post;
        u->order = ORDER_NONE;
    }
}

static void each_people_uses_its_land_in_its_own_way(void)
{
    int farms[2], posts[2];
    till(REEDFOLK, false, &farms[0], &posts[0]);
    till(LAMPWRIGHTS, false, &farms[1], &posts[1]);             // traders by their second trait
    CHECK_MSG(farms[0] > posts[0] && posts[1] > farms[1], "growers %d farms and %d posts, traders %d and %d", farms[0], posts[0], farms[1], posts[1]);
    till(REEDFOLK, true, &farms[0], &posts[0]);
    till(LAMPWRIGHTS, true, &farms[1], &posts[1]);
    CHECK_MSG(farms[0] == farms[1] && posts[0] == posts[1], "the workers of people have no such habits: %d and %d", farms[0], farms[1]);
}

// Strangers far off are enough for them, and the fields can wait.
static void the_steadfast_build_forts_first(void)
{
    for (int kind = 0; kind < 2; kind++) {
        world();
        g.turn = 40;
        g.players[1].nature = kind ? BRASSHAVEN : DUSKMARCH;        // steadfast by their second trait
        g.players[1].techs = 1u << FORT_TECH;
        g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
        settle_at(0, 20, 38);
        int city = settle_at(1, 20, 18), forts = 0;
        put(U_WORKER, 1, 20, 18);
        crowd(city, 6);
        unit_reveal(&g, 1, (Point){20, 28}, 20);
        for (int i = 0; i < 30; i++) game_end_turn(&g);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) forts += g.tiles[y][x].fort;
        CHECK_MSG(kind ? forts : !forts, "people %d: %d forts", kind, forts);
    }
}

// Those who are fierce by their second trait too. All but what they make is the same for the three.
static void fierce_peoples_come_on_horses(void)
{
    static const int WHO[] = {FARSTEPPE, DUSKMARCH, SUNFIELDERS};
    for (int i = 0; i < 3; i++) {
        world();
        g.turn = 40;
        Player_State *p = &g.players[1];
        p->nature = WHO[i], p->gold = 400;
        p->techs = 1u << K_BRONZE | 1u << K_RIDING | 1u << K_IRON;
        int city = settle_at(1, 20, 18);
        settle_at(0, 20, 30);
        crowd(city, 2);                          // too few for settlers
        unit_reveal(&g, 1, (Point){20, 24}, 16);
        for (int n = 0; n < 2; n++) put(U_SPEARMAN, 1, 20, 18);
        for (int n = 0; n < 3; n++) put(U_WORKER, 1, 20, 18);
        for (int n = 0; n < 4; n++) put(U_ARCHER, 1, 21, 18 + n % 2);
        for (int b = 0; b < B_LAUNCH; b++) city_add(&g.cities[city], b);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (!g.tiles[y][x].density) g.tiles[y][x].improved = 1;
        int item = ITEM_NONE;
        for (ai_start(&g, 1); ai_step(&g);) if (g.cities[city].item != ITEM_NONE) item = g.cities[city].item;
        CHECK_MSG((item == ITEM_UNIT(U_HORSEMAN)) == (i < 2), "people %d: %s", i, item_name(&g, 1, item));
    }
}

// Gold that they have no use for goes to a neighbor, and a person hears of it. But never to an enemy.
static void merchants_send_presents(void)
{
    enum { MERCHANTS, OTHERS, POOR, AT_WAR, HATED, KINDS };
    for (int kind = MERCHANTS; kind < KINDS; kind++) {
        world();
        g.turn = 60;
        settle_at(0, 20, 38);
        settle_at(1, 20, 10);
        g.players[1].nature = kind == OTHERS ? FROSTMERE : TIDEWARDENS;
        g.players[1].gold = kind == POOR ? 100 : 1000;
        g.players[0].gold = 50;
        if (kind != AT_WAR) g.players[0].relation[1] = g.players[1].relation[0] = PEACE, g.players[0].since[1] = g.players[1].since[0] = 30;
        for (int i = 0; i < 16; i++) ties_warm(&g, 1, 0, ties_feeling(&g, 1, 0) < (kind == HATED ? -6 : 0) ? 1 : -1);
        for (int i = 0; i < 16 && ties_feeling(&g, 0, 1) > 0; i++) ties_warm(&g, 0, 1, -1);
        int felt = ties_feeling(&g, 0, 1);
        static Player p;
        player_start(&p, &g);
        g.event_count = 0;
        known_forget(); ai_workers_start();
        for (ai_start(&g, 1); ai_step(&g);) {}
        int got = g.players[0].gold - 50;
        CHECK_MSG((got > 0) == (kind == MERCHANTS), "case %d: %d gold", kind, got);
        if (kind != MERCHANTS) continue;
        bool told = false;
        for (int i = 0; i < g.event_count; i++) told |= g.events[i].kind == EVENT_PRESENT && g.events[i].who == 1 && g.events[i].other == 0 && g.events[i].extra * 10 == got;
        CHECK(told && ties_feeling(&g, 0, 1) > felt);
    }
}

static void pioneers_think_of_new_cities_more_often(void)
{
    static const int WHO[] = {SUNFIELDERS, TIDEWARDENS, HIGHTERRACE};
    int sent[3] = {0};
    for (int i = 0; i < 3; i++) {
        world();
        g.difficulty = 1;
        g.players[1].nature = WHO[i];
        int city = settle_at(1, 20, 20);
        crowd(city, 5);
        unit_reveal(&g, 1, (Point){20, 20}, 16);
        put(U_SPEARMAN, 1, 20, 20), put(U_WORKER, 1, 21, 20), put(U_WORKER, 1, 21, 21);
        for (g.turn = 1; g.turn < 1000; g.turn++) {
            g.cities[city].item = ITEM_NONE;
            ai_start(&g, 1);
            ai_look(&g), ai_look_at_lands(&g), ai_assign_guards(&g);
            for (int y = 0; y < map_size; y += SITE_ROWS) ai_weigh_sites(&g, y);
            sent[i] += ai_pick_item(&g, city, true) == ITEM_UNIT(U_SETTLER);
        }
    }
    CHECK_MSG(sent[0] * 3 > sent[2] * 4 && sent[1] * 3 > sent[2] * 4, "%d and %d, others %d", sent[0], sent[1], sent[2]);
}

int main(void)
{
    RUN(pioneers_think_of_new_cities_more_often);
    RUN(merchants_send_presents);
    RUN(fierce_peoples_come_on_horses);
    RUN(the_steadfast_build_forts_first);
    RUN(each_people_uses_its_land_in_its_own_way);
    return FINISH();
}
