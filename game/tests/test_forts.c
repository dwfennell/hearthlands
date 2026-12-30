#include "world.h"
#include "../src/view/land.h"
#include "../src/view/menu.h"
#include "../src/view/player.h"
#include "../src/view/tree.h"

static const Point HERE = {21, 20};
static Tile *here(void) { return &g.tiles[HERE.y][HERE.x]; }
static void learn(int player, int tech) { g.players[player].techs |= 1u << tech; }
static void dig_for(int turns) { for (int i = 0; i < turns; i++) units_refresh(&g); }

static void a_fort_needs_masonry(void)
{
    world();
    int w = put(U_WORKER, 0, 21, 20);
    CHECK(!unit_can_fort(&g, w));
    unit_order(&g, w, ORDER_FORT);
    CHECK(g.units[w].order == ORDER_NONE);
    learn(0, K_MASONRY);
    CHECK(unit_can_fort(&g, w));
    CHECK(!unit_can_fort(&g, put(U_WARRIOR, 0, 25, 25)));
    unit_order(&g, w, ORDER_FORT);
    dig_for(FORT_TURNS - 1);
    CHECK(!here()->fort);
    dig_for(1);
    CHECK(here()->fort && !here()->castle && !here()->work && g.units[w].order == ORDER_NONE);
    CHECK(!unit_can_fort(&g, w));
}

static void a_fort_becomes_a_castle(void)
{
    world();
    int w = put(U_WORKER, 0, 21, 20);
    learn(0, K_MASONRY);
    here()->fort = 1;
    CHECK(!unit_can_fort(&g, w));
    learn(0, K_FEUDALISM);
    CHECK(unit_can_fort(&g, w));
    unit_order(&g, w, ORDER_FORT);
    dig_for(FORT_TURNS);
    CHECK(here()->fort && here()->castle && !unit_can_fort(&g, w));
    g.units[w].at = (Point){25, 25};                // on bare land, straight to a castle
    unit_order(&g, w, ORDER_FORT);
    dig_for(FORT_TURNS);
    CHECK(g.tiles[25][25].fort && g.tiles[25][25].castle);
}

static void a_fort_takes_the_place_of_a_farm(void)
{
    world();
    int w = put(U_WORKER, 0, 21, 20);
    learn(0, K_MASONRY);
    here()->improved = 1;
    unit_order(&g, w, ORDER_FORT);
    dig_for(FORT_TURNS);
    CHECK(here()->fort && !here()->improved && !unit_can_improve(&g, w) && unit_can_road(&g, w));
}

static void whoever_holds_it_is_harder_to_beat(void)
{
    for (int side = 0; side < 2; side++) {
        world();
        int a = put(U_SWORDSMAN, side, 20, 20);
        put(U_SPEARMAN, !side, 21, 20);
        int open = combat_odds(&g, a, HERE), strength = combat_defense_strength(&g, U_SWORDSMAN, HERE);
        here()->fort = 1;
        int fort = combat_odds(&g, a, HERE);
        CHECK(fort < open && combat_defense_strength(&g, U_SWORDSMAN, HERE) == strength * (100 + FORT_PERCENT) / 100);
        here()->castle = 1;
        CHECK(combat_odds(&g, a, HERE) < fort);
    }
}

static void siege_weapons_break_forts(void)
{
    world();
    int a = put(U_CATAPULT, 0, 19, 20), b = put(U_ARCHER, 0, 19, 21);
    int siege = combat_attack_strength(&g, a, HERE), arrows = combat_attack_strength(&g, b, HERE);
    here()->fort = 1;
    CHECK(combat_attack_strength(&g, a, HERE) > siege && combat_attack_strength(&g, b, HERE) == arrows);
}

static void soldiers_rest_there_as_in_town(void)
{
    world();
    int a = put(U_WARRIOR, 0, 21, 20), b = put(U_WARRIOR, 0, 30, 30);
    here()->fort = 1;
    g.units[a].damage = g.units[b].damage = 8;
    units_refresh(&g);
    CHECK(g.units[a].damage == 8 - HEAL_CITY && g.units[b].damage == 8 - HEAL_FIELD);
}

static void houses_go_around_it(void)
{
    world();
    int c = settle_at(0, 20, 20);
    here()->fort = 1;
    CHECK(!city_can_build_at(&g, c, HERE));
    crowd(c, 14);
    CHECK(!here()->density && here()->fort);
    int s = put(U_SETTLER, 0, 30, 30);
    g.tiles[30][30].fort = g.tiles[30][30].castle = 1;
    unit_found(&g, s);
    CHECK(g.tiles[30][30].density && !g.tiles[30][30].fort && !g.tiles[30][30].castle);
}

static int line_of(const Menu *m, int value)
{
    for (int i = 0; i < m->count; i++) if (m->lines[i].value == value) return i;
    return -1;
}

static void the_orders_offer_it(void)
{
    static Menu m;
    world();
    int w = put(U_WORKER, 0, 21, 20);
    menu_orders(&m, &g, w);
    CHECK(line_of(&m, DO_FORT) < 0);
    learn(0, K_MASONRY);
    menu_orders(&m, &g, w);
    int at = line_of(&m, DO_FORT);
    CHECK(at > line_of(&m, DO_IMPROVE) && m.lines[at].on && strstr(m.lines[at].text, "Build a fort"));       // never the first choice
    here()->fort = 1;
    menu_orders(&m, &g, w);
    CHECK(line_of(&m, DO_FORT) < 0 && line_of(&m, DO_IMPROVE) < 0);
    learn(0, K_FEUDALISM);
    menu_orders(&m, &g, w);
    at = line_of(&m, DO_FORT);
    CHECK(at >= 0 && strstr(m.lines[at].text, "castle"));
    for (int i = 0; i < m.count; i++) CHECK_MSG(strlen(m.lines[i].text) <= MENU_WIDTH, "%s", m.lines[i].text);
}

static void the_screens_name_it(void)
{
    TileCard c;
    TreeText words;
    char line[MENU_WIDTH + 2];
    static Player p;
    world();
    here()->fort = here()->road = 1;
    here()->seen = 1;
    CHECK(land_card(&g, HERE, &c) && !strcmp(c.built, "Fort, road") && c.cover == FORT_PERCENT);
    here()->castle = 1;
    CHECK(land_card(&g, HERE, &c) && !strcmp(c.built, "Castle, road") && c.cover == CASTLE_PERCENT);
    tree_describe(&words, &g, K_MASONRY);
    CHECK(strstr(words.lines[2], "Forts: ") && strstr(words.lines[1], "Walls"));
    tree_describe(&words, &g, K_FEUDALISM);
    CHECK(strstr(words.lines[2], "Castles: "));
    player_start(&p, &g);
    p.selected = put(U_WORKER, 0, 21, 20);
    p.focus.cursor = HERE;
    player_info(&p, &g, line, sizeof line);
    CHECK_MSG(!strstr(line, "farm"), "%s", line);
    here()->worked = 1;
    here()->city = settle_at(0, 18, 20);
    here()->worked = 1;
    CHECK(!land_needs_work(&g, HERE));
}

// Rivals.
static void border(void)
{
    world();
    settle_at(1, 20, 20);
    settle_at(0, 29, 20);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    learn(1, K_MASONRY);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].seen = 3;
}

static int forts(void)
{
    int n = 0;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) n += g.tiles[y][x].fort;
    return n;
}

static void think(void) { ai_start(&g, 1); while (ai_step(&g)) {} }

static void rivals_fortify_their_border(void)
{
    border();
    put(U_WORKER, 1, 21, 21);
    for (int y = 16; y < 26; y++) for (int x = 14; x < 26; x++) if (!g.tiles[y][x].density) g.tiles[y][x].road = g.tiles[y][x].improved = 1;     // nothing else to do
    for (int i = 0; i < 20 && !forts(); i++) { units_refresh(&g); think(); }
    CHECK(forts() == 1);
    Point at = {0, 0};
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (g.tiles[y][x].fort) at = (Point){x, y};
    CHECK_MSG(at.x > 20 && at.x < 26, "%d, %d", at.x, at.y);        // on the side that faces the neighbor
    for (int i = 0; i < 12; i++) { units_refresh(&g); think(); }
    CHECK(forts() == 1);
}

static void idle_soldiers_hold_a_fort(void)
{
    border();
    put(U_SPEARMAN, 1, 20, 20);
    put(U_SPEARMAN, 1, 21, 20);
    int extra = put(U_WARRIOR, 1, 20, 21);
    g.tiles[20][23].fort = 1;
    for (int i = 0; i < 4; i++) { units_refresh(&g); think(); }
    int holder = unit_soldier_at(&g, (Point){23, 20});
    CHECK(holder >= 0 && g.units[holder].order == ORDER_FORTIFY);
    CHECK(unit_soldier_at(&g, (Point){20, 20}) >= 0);
    (void)extra;
}

static void your_own_workers_leave_forts_to_you(void)
{
    border();
    learn(0, K_MASONRY);
    int w = put(U_WORKER, 0, 28, 20);
    for (int y = 14; y < 27; y++) for (int x = 22; x < 36; x++) if (!g.tiles[y][x].density) g.tiles[y][x].road = g.tiles[y][x].improved = 1;
    unit_order(&g, w, ORDER_AUTO);
    for (int i = 0; i < 12; i++) { units_refresh(&g); think(); ai_worker(&g, w); }
    CHECK(!forts());
}

int main(void)
{
    RUN(a_fort_needs_masonry); RUN(a_fort_becomes_a_castle); RUN(a_fort_takes_the_place_of_a_farm);
    RUN(whoever_holds_it_is_harder_to_beat); RUN(siege_weapons_break_forts); RUN(soldiers_rest_there_as_in_town);
    RUN(houses_go_around_it); RUN(the_orders_offer_it); RUN(the_screens_name_it);
    RUN(rivals_fortify_their_border); RUN(idle_soldiers_hold_a_fort); RUN(your_own_workers_leave_forts_to_you);
    return FINISH();
}
