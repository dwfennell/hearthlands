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
    war_declare(&g, 0, 1, CAUSE_NONE);
    CHECK(!at_war(&g, 0, 1));                   // the truce still holds
    g.players[0].since[1] = TRUCE_TURNS;
    war_declare(&g, 0, 1, CAUSE_NONE);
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

static Tile *tile(int x, int y) { return &g.tiles[y][x]; }

// What the city lost to whoever took it, beside its people.
static void taking_a_city_brings_gold_and_breaks_its_walls(void)
{
    world();
    int city = settle_at(1, 20, 20);
    settle_at(1, 40, 40);
    g.cities[city].buildings |= 1 << B_WALLS;
    g.cities[city].damage = HEALTH - 1;
    g.players[0].gold = 10, g.players[1].gold = 90;
    for (int i = 0; i < 40 && g.cities[city].owner == 1; i++) {
        int a = put(U_TANK, 0, 0, 0);
        g.units[a].at = (Point){21, 20};
        units_see(&g);
        combat_attack(&g, a, (Point){20, 20});
        g.units[a].active = g.cities[city].owner == 0;
    }
    CHECK(g.cities[city].owner == 0 && !city_has(&g.cities[city], B_WALLS));
    CHECK_MSG(g.players[0].gold == 40 && g.players[1].gold == 60, "%d and %d", g.players[0].gold, g.players[1].gold);
}

static void every_defense_bonus_counts(void)
{
    world();
    int u = put(U_SPEARMAN, 1, 20, 20), base = UNITS[U_SPEARMAN].defense;
    const Point at = {20, 20};
    #define STRENGTH() combat_defense_full(&g, U_WARRIOR, at, u)
    #define BONUS(percent) CHECK_MSG(STRENGTH() == plain + base * (percent), "%d, plain %d", STRENGTH(), plain)
    int plain = STRENGTH();
    CHECK(plain >= base * 100);
    g.units[u].order = ORDER_FORTIFY; BONUS(FORTIFY_PERCENT); g.units[u].order = ORDER_NONE;
    g.units[u].squad = 1; BONUS(SQUAD_PERCENT); g.units[u].squad = 0;
    tile(20, 20)->river = 1; BONUS(RIVER_PERCENT); tile(20, 20)->river = 0;
    tile(20, 20)->terrain = T_HILLS; BONUS(COVER_PERCENT); tile(20, 20)->terrain = T_GRASS;
    tile(20, 20)->fort = 1; BONUS(FORT_PERCENT); tile(20, 20)->fort = 0;
    int mine = settle_at(1, 30, 30), theirs = settle_at(0, 40, 40);
    tile(20, 20)->density = 1;
    tile(20, 20)->city = mine; BONUS(HOUSES_PERCENT);
    tile(20, 20)->city = theirs; BONUS(0);                  // not behind the houses of others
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

static void winning_makes_veterans(void)
{
    world();
    int a = put(U_KNIGHT, 0, 20, 20);
    int fresh = combat_attack_strength(&g, a, (Point){21, 20});
    CHECK(unit_rank(&g.units[a]) == RANK_RECRUIT);
    for (int n = 0; n < ELITE_WINS; n++) {
        Point at = {g.units[a].at.x + 1, 20};
        g.units[put(U_WARRIOR, 1, at.x, at.y)].damage = 9;
        g.units[a].moves = 4;
        g.units[a].damage = 0;
        g.event_count = 0;
        CHECK(combat_attack(&g, a, at) == FIGHT_WON && unit_wins(&g.units[a]) == n + 1);
        bool told = false;
        for (int i = 0; i < g.event_count; i++) told |= g.events[i].kind == EVENT_RANK && g.events[i].who == 0;
        CHECK(told == (n + 1 == VETERAN_WINS || n + 1 == ELITE_WINS));
        if (n + 1 == VETERAN_WINS) CHECK(unit_rank(&g.units[a]) == RANK_VETERAN);
    }
    g.units[a].damage = 0;
    CHECK(unit_rank(&g.units[a]) == RANK_ELITE && combat_attack_strength(&g, a, (Point){30, 20}) == fresh * (100 + ELITE_PERCENT) / 100);
}

static void defenders_and_archers_learn_too(void)
{
    world();
    int a = put(U_WARRIOR, 1, 20, 20), d = put(U_PIKEMAN, 0, 21, 20);
    g.units[a].damage = 9;
    g.players[1].human = 1;
    CHECK(combat_attack(&g, a, (Point){21, 20}) == FIGHT_LOST && unit_wins(&g.units[d]) == 1);
    int shot = put(U_ARCHER, 0, 30, 20), mark = put(U_WARRIOR, 1, 32, 20);
    combat_attack(&g, shot, (Point){32, 20});
    CHECK(g.units[mark].active && unit_wins(&g.units[shot]) == 0);       // a hit is not a win
    g.units[mark].damage = 9;
    g.units[shot].moves = 2;
    combat_attack(&g, shot, (Point){32, 20});
    CHECK(!g.units[mark].active && unit_wins(&g.units[shot]) == 1);
}

static void a_barracks_is_a_head_start(void)
{
    world();
    int a = put(U_WARRIOR, 0, 20, 20);
    g.units[a].veteran = 1;
    CHECK(unit_rank(&g.units[a]) == RANK_VETERAN && unit_wins(&g.units[a]) == VETERAN_WINS);
    for (int i = VETERAN_WINS; i < ELITE_WINS; i++) unit_won(&g, a);
    CHECK(unit_rank(&g.units[a]) == RANK_ELITE);
}

static void warriors_can_become_swordsmen(void)
{
    world();
    settle_at(0, 20, 20);
    int a = put(U_WARRIOR, 0, 20, 20);
    g.units[a].wins = 3;
    g.players[0].gold = 500;
    CHECK(unit_upgrade_state(&g, a, U_SWORDSMAN) == UPGRADE_TECH && !unit_upgrade_to(&g, a, U_SWORDSMAN));
    g.players[0].techs |= 1u << K_IRON;
    CHECK(unit_upgrade_state(&g, a, U_KNIGHT) == UPGRADE_NEVER && unit_upgrade_state(&g, a, U_SPEARMAN) == UPGRADE_TECH);
    g.units[a].moves = 0;
    CHECK(unit_upgrade_state(&g, a, U_SWORDSMAN) == UPGRADE_TIRED && !unit_upgrade_to(&g, a, U_SWORDSMAN));
    g.units[a].moves = 1;                       // a walk home first is fine
    CHECK(unit_upgrade_state(&g, a, U_SWORDSMAN) == UPGRADE_READY);
    g.units[a].at.x = 30;
    CHECK(unit_upgrade_state(&g, a, U_SWORDSMAN) == UPGRADE_AWAY);
    g.units[a].at.x = 20;
    int price = unit_upgrade_price(&g, &(Unit){.type = U_WARRIOR}, U_SWORDSMAN);
    CHECK(unit_upgrade_to(&g, a, U_SWORDSMAN) && g.units[a].type == U_SWORDSMAN && g.players[0].gold == 500 - price && unit_wins(&g.units[a]) == 3);
    CHECK(!g.units[a].moves);                   // but it takes the rest of the turn
}

static void townsfolk_have_the_arms_their_people_know(void)
{
    world();
    int city = settle_at(1, 20, 20), last = combat_defense_strength(&g, U_SWORDSMAN, (Point){20, 20});
    static const uint8_t ARMS[] = {K_BRONZE, K_FEUDALISM, K_GUNPOWDER, K_RIFLING};
    for (int i = 0; i < 4; i++) {
        g.players[1].techs |= 1u << ARMS[i];
        int now = combat_defense_strength(&g, U_SWORDSMAN, g.cities[city].center);
        CHECK(now > last);
        last = now;
    }
    int soldier = put(U_RIFLEMAN, 1, 20, 20);
    CHECK(combat_defense_strength(&g, U_SWORDSMAN, g.cities[city].center) > last);     // a real soldier is still better
    CHECK(g.units[soldier].active);
}

static void artillery_breaks_cities(void)
{
    world();
    settle_at(1, 20, 20);
    int cannon = put(U_CANNON, 0, 18, 20), gun = put(U_ARTILLERY, 0, 22, 20);
    Point at = {20, 20};
    CHECK(unit_is_soldier(U_ARTILLERY) && !unit_is_boat(U_ARTILLERY) && unit_upgrade_type(U_CANNON, 0) == U_ARTILLERY);
    CHECK(combat_attack_strength(&g, gun, at) * 100 == UNITS[U_ARTILLERY].attack * (100 + SIEGE_PERCENT) * 100);
    CHECK(combat_odds(&g, gun, at) > combat_odds(&g, cannon, at));
}

static void three_of_a_kind_form_a_squad(void)
{
    world();
    settle_at(1, 40, 40);
    int a = put(U_SWORDSMAN, 0, 20, 20), b = put(U_SWORDSMAN, 0, 21, 20), c = put(U_SWORDSMAN, 0, 23, 20);
    g.units[a].wins = 2; g.units[b].wins = 4; g.units[b].damage = 6;
    CHECK(!unit_can_join(&g, a));                       // nobody knows how yet
    g.players[0].techs |= 1u << SQUAD_TECH;
    CHECK(!unit_can_join(&g, a));                       // the third is too far away
    g.units[c].at.x = 19;
    g.units[c].type = U_SPEARMAN;
    CHECK(!unit_can_join(&g, a));                       // or of another kind
    g.units[c].type = U_SWORDSMAN;
    g.units[c].owner = 1;
    CHECK(!unit_can_join(&g, a));                       // or somebody else's
    g.units[c].owner = 0;
    g.units[c].moves = 0;
    CHECK(!unit_can_join(&g, a));                       // or tired
    g.units[c].moves = 1;
    int before = combat_attack_strength(&g, a, (Point){22, 20}), strength = player_strength(&g, 0);
    CHECK(unit_join(&g, a) && g.units[a].active && !g.units[b].active && !g.units[c].active);
    CHECK(g.units[a].squad && unit_men(&g.units[a]) == 3 && unit_wins(&g.units[a]) == 2 && g.units[a].damage == 2 && !g.units[a].moves);
    CHECK(player_strength(&g, 0) >= strength - 2);      // as much of an army as before
    g.units[a].damage = 0;
    CHECK(combat_attack_strength(&g, a, (Point){22, 20}) > before && !unit_can_join(&g, a));
}

static int upkeep_of_three(bool joined)
{
    world();
    settle_at(1, 40, 40);
    g.players[0].techs |= 1u << SQUAD_TECH;
    int a = put(U_SWORDSMAN, 0, 20, 20);
    put(U_SWORDSMAN, 0, 21, 20); put(U_SWORDSMAN, 0, 19, 20);
    if (joined) CHECK(unit_join(&g, a));
    player_count_income(&g, 0);
    return g.players[0].gold_rate;
}

static void a_squad_costs_as_much_as_three(void) { CHECK(upkeep_of_three(true) == upkeep_of_three(false)); }

// Against three soldiers one after another, attacking or defending: about even, or nobody would think about it.
static void a_squad_is_worth_about_three(void)
{
    int won = 0;
    for (int n = 0; n < 2000; n++) {
        bool defends = n & 1;
        world();
        settle_at(1, 40, 40);
        g.rng = 77 + n * 7919;
        int squad = put(U_SWORDSMAN, defends, 20, 20);
        g.units[squad].squad = 1;
        for (int i = 0; i < 3 && g.units[squad].active; i++) {
            Point at = g.units[squad].at;
            int one = put(U_SWORDSMAN, !defends, at.x + 1, at.y);
            g.units[squad].moves = 2;
            combat_attack(&g, defends ? one : squad, defends ? at : g.units[one].at);
        }
        won += g.units[squad].active;
    }
    CHECK_MSG(won > 700 && won < 1300, "won %d of 2000", won);
}

int main(void)
{
    RUN(winning_makes_veterans); RUN(defenders_and_archers_learn_too); RUN(a_barracks_is_a_head_start); RUN(warriors_can_become_swordsmen);
    RUN(odds_match_what_happens); RUN(winner_steps_forward_and_loser_dies); RUN(cover_and_spears_help);
    RUN(no_fighting_at_peace); RUN(archers_shoot_from_two_away_unhurt); RUN(a_city_falls_when_its_center_does);
    RUN(taking_a_city_brings_gold_and_breaks_its_walls); RUN(every_defense_bonus_counts);
    RUN(shooting_never_takes_a_city); RUN(enemies_burn_outer_houses); RUN(workers_change_sides); RUN(losing_the_last_city_ends_a_player);
    RUN(townsfolk_have_the_arms_their_people_know); RUN(artillery_breaks_cities);
    RUN(three_of_a_kind_form_a_squad); RUN(a_squad_costs_as_much_as_three); RUN(a_squad_is_worth_about_three);
    return FINISH();
}
