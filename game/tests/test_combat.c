#include "world.h"

static void odds_match_what_happens(void)
{
    static const int PAIRS[][2] = {{U_WARRIOR, U_WARRIOR}, {U_SWORDSMAN, U_SPEARMAN}, {U_KNIGHT, U_WARRIOR}, {U_WARRIOR, U_PIKEMAN}};
    for (int i = 0; i < 4; i++) {
        int won = 0, odds = 0;
        for (int n = 0; n < 2000; n++) {
            world();
            g.rng = n * 77 + 1;
            int a = put(PAIRS[i][0], 0, 20, 20);
            put(PAIRS[i][1], 1, 21, 20);
            odds = combat_odds(&g, a, (Point){21, 20});
            won += combat_attack(&g, a, (Point){21, 20}) == FIGHT_WON;
        }
        CHECK_MSG(abs(won / 20 - odds) <= 4, "pair %d: said %d%%, won %d%%", i, odds, won / 20);
    }
}

static void winner_steps_forward_and_loser_dies(void)
{
    world();
    int a = put(U_KNIGHT, 0, 20, 20), b = put(U_WARRIOR, 1, 21, 20);
    g.units[b].damage = 9;
    CHECK(combat_attack(&g, a, (Point){21, 20}) == FIGHT_WON);
    CHECK(!g.units[b].active && g.units[a].at.x == 21 && !g.units[a].moves);
    CHECK(combat_attack(&g, a, (Point){22, 20}) == FIGHT_NONE);
}

static void cover_and_spears_help(void)
{
    world();
    int foot = put(U_WARRIOR, 0, 20, 20);
    put(U_SPEARMAN, 1, 21, 20);
    int open = combat_odds(&g, foot, (Point){21, 20});
    g.tiles[20][21].terrain = T_HILLS;
    CHECK(combat_odds(&g, foot, (Point){21, 20}) < open);
    g.tiles[20][21].terrain = T_GRASS;
    CHECK(combat_defense_strength(&g, U_HORSEMAN, (Point){21, 20}) > combat_defense_strength(&g, U_WARRIOR, (Point){21, 20}));
}

static void no_fighting_at_peace(void)
{
    world();
    int a = put(U_KNIGHT, 0, 20, 20);
    put(U_WARRIOR, 1, 21, 20);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    CHECK(!combat_can_attack(&g, a, (Point){21, 20}) && !unit_move(&g, a, 1, 0));
    g.players[0].since[1] = 3;
    war_declare(&g, 0, 1);
    CHECK(!at_war(&g, 0, 1));                   // the truce still holds
    g.players[0].since[1] = TRUCE_TURNS;
    war_declare(&g, 0, 1);
    CHECK(at_war(&g, 0, 1) && at_war(&g, 1, 0) && combat_can_attack(&g, a, (Point){21, 20}));
}

static void archers_shoot_from_two_away_unhurt(void)
{
    world();
    int a = put(U_ARCHER, 0, 20, 20), b = put(U_WARRIOR, 1, 22, 20);
    CHECK(combat_attack(&g, a, (Point){22, 20}) == FIGHT_SHOT);
    CHECK(g.units[b].damage > 0 && !g.units[a].damage && g.units[a].at.x == 20);
}

static void a_city_falls_when_its_center_does(void)
{
    world();
    int city = settle_at(1, 20, 20);
    crowd(city, 12);
    settle_at(1, 40, 40);
    int guard = put(U_WARRIOR, 1, 20, 20);
    int people = g.cities[city].population;
    units_see(&g);
    for (int i = 0; i < 40 && g.cities[city].owner == 1; i++) {
        int a = put(U_CAVALRY, 0, 0, 0);
        g.units[a].at = (Point){21, 20};
        units_see(&g);
        combat_attack(&g, a, (Point){20, 20});
        g.units[a].active = g.cities[city].owner == 0;
    }
    CHECK(g.cities[city].owner == 0 && g.units[guard].owner == 0);      // its slot was reused
    CHECK(g.cities[city].population < people && g.cities[city].population >= people / 2);
    CHECK(g.tiles[20][20].density && g.players[1].alive);
}

static void shooting_never_takes_a_city(void)
{
    world();
    int city = settle_at(1, 20, 20), a = put(U_CANNON, 0, 22, 20);
    for (int i = 0; i < 20; i++) { g.units[a].moves = 2; units_see(&g); combat_attack(&g, a, (Point){20, 20}); }
    CHECK(g.cities[city].owner == 1 && g.cities[city].damage == HEALTH - 1);
}

static void enemies_burn_outer_houses(void)
{
    world();
    int city = settle_at(1, 20, 20);
    crowd(city, 10);
    Point outer = {0, 0};
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)
        if (g.tiles[y][x].density && (x != 20 || y != 20)) outer = (Point){x, y};
    int a = put(U_WARRIOR, 0, outer.x, outer.y), gold = g.players[0].gold, before = g.cities[city].population;
    combat_burn(&g);
    CHECK(g.cities[city].population == before - 1 && g.players[0].gold == gold + PLUNDER_GOLD && g.change_count);
    g.units[a].at = g.cities[city].center;
    combat_burn(&g);
    CHECK(g.cities[city].population == before - 1);
}

static void workers_change_sides(void)
{
    world();
    int a = put(U_WARRIOR, 0, 20, 20), w = put(U_WORKER, 1, 21, 20);
    CHECK(unit_move(&g, a, 1, 0));
    CHECK(g.units[w].active && g.units[w].owner == 0 && g.units[a].at.x == 21);
}

static void losing_the_last_city_ends_a_player(void)
{
    world();
    int city = settle_at(1, 20, 20), a = put(U_CAVALRY, 0, 21, 20);
    put(U_WARRIOR, 1, 30, 30);
    g.cities[city].damage = HEALTH - 1;
    units_see(&g);
    combat_attack(&g, a, (Point){20, 20});
    CHECK(g.cities[city].owner == 0 && !g.players[1].alive);
    players_check_win(&g);
    CHECK(g.win_kind == WIN_CONQUEST && g.winner == 0);
}

int main(void)
{
    RUN(odds_match_what_happens); RUN(winner_steps_forward_and_loser_dies); RUN(cover_and_spears_help);
    RUN(no_fighting_at_peace); RUN(archers_shoot_from_two_away_unhurt); RUN(a_city_falls_when_its_center_does);
    RUN(shooting_never_takes_a_city); RUN(enemies_burn_outer_houses); RUN(workers_change_sides); RUN(losing_the_last_city_ends_a_player);
    return FINISH();
}
