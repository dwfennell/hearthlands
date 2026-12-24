// What the map and the panels say about land, workers, roads and technology.
#include "world.h"
#include "../src/view/land.h"
#include "../src/view/names.h"
#include "../src/view/player.h"
#include "../src/view/tree.h"

static Player p;
static char info[80];

static bool press(Input in)
{
    bool end = player_update(&p, &g, in, 1 / 60.0f);
    for (int i = 0; i < 10; i++) end |= player_update(&p, &g, (Input){0}, 1 / 60.0f);
    return end;
}

static bool hint_has(const char *text) { return strstr(player_hint(&p, &g), text) != NULL; }
static bool info_has(const char *text) { player_info(&p, &g, info, sizeof info); return strstr(info, text) != NULL; }

// A town of 5 with a worker standing in it, and another town to the east.
static int town(void)
{
    world();
    int c = settle_at(0, 20, 20), w = put(U_WORKER, 0, 20, 20);
    crowd(c, 5);
    for (int i = 0; i < 2; i++) unit_reveal(&g, 0, (Point){20 + i * 6, 20}, 8);
    g.players[0].researching = K_WRITING;
    g.players[0].techs = 1 << K_POTTERY;
    player_start(&p, &g);
    return w;
}

static int count(LandView v, int mark)
{
    int n = 0;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) n += land_mark(&g, v, x, y) == mark;
    return n;
}

static Point first(LandView v, int mark)
{
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (land_mark(&g, v, x, y) == mark) return (Point){x, y};
    return (Point){-1, -1};
}

static void a_city_shows_the_land_it_works(void)
{
    town();
    p.selected = -1;
    LandView v = player_land(&p, &g);
    CHECK(v.mode == LAND_CITY && v.city == 0 && count(v, MARK_WORKED) == 5 && !count(v, MARK_TO_DO));
    p.focus.cursor = (Point){40, 40};
    CHECK(player_land(&p, &g).mode == LAND_PLAIN);
}

static void a_worker_shows_where_to_build(void)
{
    int w = town();
    p.selected = w;
    LandView v = player_land(&p, &g);
    CHECK(v.mode == LAND_WORK && count(v, MARK_TO_DO) == 5);
    Point at = first(v, MARK_TO_DO);
    g.tiles[at.y][at.x].improved = 1;
    CHECK(count(v, MARK_TO_DO) == 4);
    p.selected = put(U_WARRIOR, 0, 30, 30);
    CHECK(player_land(&p, &g).mode == LAND_PLAIN);
}

static void a_worker_among_houses_is_told_why(void)
{
    p.selected = town();
    CHECK(hint_has("marked land") && info_has("houses"));
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_ORDERS && strstr(p.menu.info[0], "houses"));
    for (int i = 0; i < p.menu.count; i++) CHECK(p.menu.lines[i].value != DO_IMPROVE || !p.menu.lines[i].on);
}

static void a_worker_on_worked_land_can_build(void)
{
    int w = town();
    Point at = first((LandView){.mode = LAND_WORK}, MARK_TO_DO);
    g.units[w].at = at;
    p.selected = w;
    p.focus.cursor = at;
    CHECK(hint_has("A:build a farm") && info_has("+1 food"));
    press((Input){.a = true});
    CHECK(p.menu.lines[p.menu.at].value == DO_IMPROVE && strstr(p.menu.lines[p.menu.at].text, "+1 food"));
    press((Input){.a = true});
    CHECK(g.units[w].order == ORDER_IMPROVE);
    g.units[w] = (Unit){.at = {40, 40}, .moves = 2, .active = true, .type = U_WORKER};
    p.selected = w;
    CHECK(hint_has("Nobody works here"));
}

static void a_worker_offers_a_road_to_the_next_town(void)
{
    int w = town(), b = settle_at(0, 26, 20), at = -1;
    p.selected = w;
    press((Input){.a = true});
    for (int i = 0; i < p.menu.count; i++) if (p.menu.lines[i].value == DO_ROUTE) at = i;
    CHECK(at >= 0 && strstr(p.menu.lines[at].text, city_name(&g, b)));
    p.menu.at = at;
    press((Input){.a = true});
    CHECK(g.units[w].order == ORDER_ROUTE && p.selected < 0);
    for (int i = 0; i < 10; i++) game_end_turn(&g);
    CHECK(g.cities[b].links == 1);
}

static void the_card_describes_the_land(void)
{
    town();
    Point at = {30, 24};
    TileCard c;
    g.tiles[24][30] = (Tile){.terrain = T_FOREST, .improved = 1, .river = 1, .road = 1, .city = NO_CITY, .seen = 1};
    CHECK(land_card(&g, at, &c) && !strcmp(c.name, "Forest, river") && !strcmp(c.built, "Lumber camp, road"));
    CHECK(c.gives.food == 2 && c.gives.production == 3 && c.gives.trade == 2 && c.cover == COVER_PERCENT);
    g.tiles[24][30] = (Tile){.terrain = T_MOUNTAIN, .city = NO_CITY, .seen = 1};
    CHECK(land_card(&g, at, &c) && !strcmp(c.name, "Mountains") && !c.built[0]);
    CHECK(!c.gives.food && !c.gives.production && !c.gives.trade && !c.cover);
    g.tiles[24][30].seen = 0;
    CHECK(!land_card(&g, at, &c));
    CHECK(land_card(&g, (Point){20, 20}, &c) && !strcmp(c.built, "Houses"));
    CHECK(!c.gives.food && !c.gives.production && !c.gives.trade && c.cover == HOUSES_PERCENT);     // nobody farms there
}

static void the_card_shows_only_over_the_map(void)
{
    int w = town();
    TileCard c;
    p.selected = -1;
    CHECK(player_card(&p, &g, &c));
    p.selected = w;                                 // under a unit too
    CHECK(player_card(&p, &g, &c) && !strcmp(c.name, "Grassland"));
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_ORDERS && !player_card(&p, &g, &c));
}

static void the_line_below_adds_to_the_card(void)
{
    town();
    p.selected = -1;
    CHECK(info_has(" 5: "));
    g.cities[0].item = ITEM_UNIT(U_WARRIOR);
    CHECK(info_has("Warriors, ") && info_has(" turn"));
    g.cities[0].item = ITEM_WEALTH;
    CHECK(!info_has(" turn"));                      // it never ends
    p.focus.cursor = first((LandView){.mode = LAND_WORK}, MARK_TO_DO);
    CHECK(info_has("works this land"));
    p.focus.cursor = (Point){27, 26};
    CHECK(info_has("Nobody works this land"));
    p.focus.cursor = (Point){2, 2};
    CHECK(info_has("Unexplored"));
}

static void research_is_never_a_mystery(void)
{
    town();
    char words[40];
    g.players[0].science_rate = 5;
    CHECK(research_words(&g, words, sizeof words) && strstr(words, "Writing: ") && strstr(words, " turns"));
    g.players[0].science = tech_cost(&g, K_WRITING) / 2;
    CHECK(tech_progress(&g, 0) >= 49 && tech_progress(&g, 0) <= 50);
    g.players[0].researching = NO_TECH;
    CHECK(research_words(&g, words, sizeof words) && strstr(words, "L:pick research") && tech_progress(&g, 0) == 0);
    g.players[0].techs = (1u << TECHS) - 1;
    CHECK(!research_words(&g, words, sizeof words));
}

// --- The tree of technologies ---

static void the_tree_is_drawn_soundly(void)
{
    for (int t = 0; t < TECHS; t++) {
        TreePlace a = tree_place(t);
        CHECK(a.column < TREE_COLUMNS && a.row < TREE_ROWS);
        for (int o = 0; o < TECHS; o++) {
            TreePlace b = tree_place(o);
            CHECK_MSG(o == t || a.column != b.column || a.row != b.row, "%s and %s", TECHNOLOGIES[t].name, TECHNOLOGIES[o].name);
        }
        for (int n = 0; n < 2; n++) {
            int need = TECHNOLOGIES[t].needs[n];
            if (need == NO_TECH) continue;
            TreePlace from = tree_place(need);
            CHECK_MSG(from.column < a.column, "%s before %s", TECHNOLOGIES[need].name, TECHNOLOGIES[t].name);
            for (int o = 0; o < TECHS; o++) {           // the line runs along the row of what is needed
                TreePlace b = tree_place(o);
                CHECK_MSG(b.row != from.row || b.column <= from.column || b.column >= a.column, "%s covers the line from %s to %s",
                          TECHNOLOGIES[o].name, TECHNOLOGIES[need].name, TECHNOLOGIES[t].name);
            }
        }
    }
}

static void the_stick_reaches_every_technology(void)
{
    static const Point STEPS[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int start = 0; start < TECHS; start++) {
        uint32_t reached = 1u << start;
        for (int round = 0; round < TECHS; round++)
            for (int t = 0; t < TECHS; t++)
                for (int s = 0; s < 4; s++) if (reached >> t & 1) reached |= 1u << tree_move(t, STEPS[s]);
        CHECK(reached == (1u << TECHS) - 1);
    }
}

static bool described(int tech, const char *text)
{
    TreeText words;
    tree_describe(&words, &g, tech);
    for (int i = 0; i < TREE_LINES; i++) if (strstr(words.lines[i], text)) return true;
    return false;
}

static void technologies_say_what_they_do(void)
{
    town();
    CHECK(described(K_BRONZE, "Spearmen: attack 5 defense 8") && described(K_BRONZE, "Barracks: Soldiers fight 25% better"));
    CHECK(described(K_WRITING, "Library: +50% science") && described(K_WRITING, "Leads to Philosophy, Mathematics"));
    CHECK(described(K_MATHEMATICS, "Catapult") && described(K_MATHEMATICS, "Aqueduct") && described(K_MATHEMATICS, "Needs Writing, Masonry"));
    CHECK(described(K_SAILING, "Carries 4") && described(K_POTTERY, "Known"));
    for (int t = 0; t < TECHS; t++) {
        TreeText words;
        tree_describe(&words, &g, t);
        for (int i = 0; i < TREE_LINES; i++) CHECK_MSG(strlen(words.lines[i]) <= MENU_WIDTH, "%s: %s", TECHNOLOGIES[t].name, words.lines[i]);
    }
}

static void picking_a_far_idea_starts_with_what_it_needs(void)
{
    town();
    CHECK(tree_start(&g, 0, K_WRITING) == K_WRITING && tree_start(&g, 0, K_POTTERY) < 0);
    CHECK(tree_start(&g, 0, K_PHILOSOPHY) == K_WRITING);
    int t = tree_start(&g, 0, K_INDUSTRY);
    CHECK(t >= 0 && tech_available(&g, 0, t));
    p.selected = -1;
    press((Input){.l = true});
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_RESEARCH && p.menu.at == K_WRITING);      // where they are now
    press((Input){.dir = {0, 1}});
    CHECK(p.menu.at != K_WRITING);
    p.menu.at = K_BRONZE;
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_MAP && g.players[0].researching == K_BRONZE);
}

static void turns_left_are_counted(void)
{
    town();
    int cost = tech_cost(&g, K_WRITING);
    g.players[0].science = 0;
    g.players[0].science_rate = 5;
    CHECK(tech_turns(&g, 0, K_WRITING) == (cost + 4) / 5);
    g.players[0].science = cost;
    CHECK(tech_turns(&g, 0, K_WRITING) == 1);
    g.players[0].science = g.players[0].science_rate = 0;
    CHECK(tech_turns(&g, 0, K_WRITING) == -1);
}

int main(void)
{
    RUN(a_city_shows_the_land_it_works); RUN(a_worker_shows_where_to_build); RUN(a_worker_among_houses_is_told_why);
    RUN(a_worker_on_worked_land_can_build); RUN(a_worker_offers_a_road_to_the_next_town); RUN(the_card_describes_the_land);
    RUN(the_card_shows_only_over_the_map); RUN(the_line_below_adds_to_the_card); RUN(research_is_never_a_mystery);
    RUN(the_tree_is_drawn_soundly); RUN(the_stick_reaches_every_technology); RUN(technologies_say_what_they_do);
    RUN(picking_a_far_idea_starts_with_what_it_needs); RUN(turns_left_are_counted);
    return FINISH();
}
