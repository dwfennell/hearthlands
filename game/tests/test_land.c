// What the map and the panels say about land, workers, roads and technology.
#include <math.h>
#include "../src/view/city_card.h"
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
    CHECK(player_land(&p, &g).mode == LAND_PLAIN);          // under the cursor it is not picked yet
    p.screen = SCREEN_CITY;
    p.city = 0;
    LandView v = player_land(&p, &g);
    CHECK(v.mode == LAND_CITY && v.city == 0 && count(v, MARK_WORKED) == 5 && !count(v, MARK_TO_DO));
    p.screen = SCREEN_MAP;
    p.focus.cursor = (Point){40, 40};
    CHECK(player_land(&p, &g).mode == LAND_PLAIN);
}

// --- Farms move when houses cover them ---

static int farms(void)
{
    int n = 0;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) n += g.tiles[y][x].improved;
    return n;
}

// A young town whose only way to spread is east, over an improved tile; nothing else is land but what `open` adds.
static int cramped(Terrain under)
{
    world();
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].terrain = T_MOUNTAIN;
    g.tiles[20][20].terrain = T_GRASS;
    int c = settle_at(0, 20, 20);
    g.tiles[20][21] = (Tile){.terrain = under, .city = NO_CITY, .improved = 1};
    city_steer(&g, c, (Point){21, 20});                         // it would not go there by itself
    return c;
}

static bool farm_at(int x, int y) { return g.tiles[y][x].improved && !g.tiles[y][x].density; }

static void a_covered_farm_moves(void)
{
    int c = cramped(T_GRASS);
    g.tiles[20][22].terrain = T_GRASS;
    crowd(c, 2);
    CHECK(g.tiles[20][21].density == 1 && farm_at(22, 20) && farms() == 1);
    bool told = false;
    for (int i = 0; i < g.change_count; i++) told |= g.changes[i].kind == CHANGE_FARM && g.changes[i].at.x == 22;
    CHECK(told);
    for (int i = 0; i < g.event_count; i++) CHECK(g.events[i].kind != EVENT_COVERED);
}

static void it_looks_for_fertile_land(void)
{
    int c = cramped(T_GRASS);
    g.tiles[20][22].terrain = T_PLAINS;             // nearest, and poor
    g.tiles[21][22].terrain = T_GRASS;
    g.tiles[22][22].terrain = T_GRASS;
    g.tiles[22][22].river = 1;                      // a little further, and the best
    crowd(c, 2);
    CHECK(farm_at(22, 22) && farms() == 1);
}

static void it_keeps_to_land_that_suits_it(void)
{
    int c = cramped(T_HILLS);
    g.tiles[20][22].terrain = T_GRASS;
    g.tiles[22][21].terrain = T_HILLS;
    crowd(c, 2);
    CHECK(farm_at(21, 22) && !farm_at(22, 20) && farms() == 1);
}

static void it_leaves_the_middle_and_other_farms_alone(void)
{
    int c = cramped(T_GRASS);
    g.tiles[21][21].terrain = T_GRASS;              // beside the center
    g.tiles[21][21].river = 1;
    g.tiles[20][22].terrain = T_GRASS;
    g.tiles[20][22].improved = 1;                   // taken
    g.tiles[19][23].terrain = T_GRASS;
    crowd(c, 2);
    CHECK(g.tiles[20][21].density == 1 && !farm_at(21, 21) && farm_at(22, 20) && farm_at(23, 19));
}

static void with_nowhere_to_go_it_is_lost(void)
{
    int c = cramped(T_GRASS);
    crowd(c, 2);
    CHECK(farms() == 0 && g.event_count && g.events[g.event_count - 1].kind == EVENT_COVERED);
    player_start(&p, &g);
    player_news(&p, &g);
    bool told = false;
    for (int i = 0; i < p.news_count; i++) told |= strstr(p.news[i], "built over a farm") != NULL;
    CHECK(told);
}

// --- People without land ---

static void people_without_land_work_in_town(void)
{
    int c = cramped(T_GRASS);
    g.tiles[20][21].improved = 0;
    city_assign_workers(&g);
    int production = g.cities[c].production, trade = g.cities[c].trade, food = g.cities[c].food;
    CHECK(city_crafts(&g, c) == 0);
    g.cities[c].population = 4;                     // one tile to work, so three stay in town
    city_assign_workers(&g);
    CHECK(city_crafts(&g, c) == 3);
    CHECK(g.cities[c].production == production + 3 && g.cities[c].trade == trade + 3);
    CHECK(g.cities[c].food == food - 3);
    CityCard card;
    city_card(&g, c, &card);
    static Menu built;
    built.at = 1;
    menu_built(&built, &g, c);
    CHECK_MSG(strstr(built.note, "1 work the land, 3 work in town"), "%s", built.note);
    CHECK(!strncmp(card.size, "Size 4 of ", 10) && atoi(card.size + 10) == city_room(&g, &g.cities[c]));
    g.cities[c].population = 99;
    for (int i = 0; i < MAX_CITIES; i++) {              // turn and gold are on the right of the same line
        g.city_count = i + 1, g.cities[i] = g.cities[c];
        city_card(&g, i, &card);
        CHECK_MSG(strlen(card.name) + strlen(card.size) <= 27, "%s %s", card.name, card.size);
    }
}

// --- Up or wide, and the marker ---

static int city_of(int people, bool tall)
{
    world();
    int c = settle_at(0, 20, 20);
    city_set_tall(&g, c, tall);
    crowd(c, people);
    return c;
}

static void tall_cities_take_less_land(void)
{
    int wide = g.cities[city_of(18, false)].tiles, farmers = 18 - city_crafts(&g, 0);
    int tall = g.cities[city_of(18, true)].tiles;
    CHECK_MSG(wide >= 12 && tall <= 9, "%d and %d tiles", wide, tall);
    CHECK_MSG(18 - city_crafts(&g, 0) <= farmers, "%d and %d farmers", farmers, 18 - city_crafts(&g, 0));
}

static void it_grows_where_the_marker_is(void)
{
    for (int k = 0; k < 40; k++) {
        int c = city_of(1 + k % 14, k & 1);
        Point spot = city_spot(&g.cities[c]);
        CHECK(city_can_build_at(&g, c, spot));
        int before = g.tiles[spot.y][spot.x].density;
        crowd(c, g.cities[c].population + 1);
        CHECK(g.tiles[spot.y][spot.x].density == before + 1);
        CHECK(city_can_build_at(&g, c, city_spot(&g.cities[c])));
    }
}

static bool rich(int x, int y) { return g.tiles[y][x].river || g.tiles[y][x].good || g.tiles[y][x].improved; }

static void houses_keep_off_good_land(void)
{
    for (int k = 0; k < 20; k++) {
        world();
        int c = settle_at(0, 20, 20);
        for (int i = 14; i < 27; i++) g.tiles[21][i].river = 1;     // a river below, farms on the right, wheat above
        for (int i = 14; i < 27; i++) if (i != 21) g.tiles[i][21].improved = 1;
        g.tiles[19][20].good = GOOD_WHEAT;
        g.cities[c].spot_x = g.cities[c].spot_y = 0;
        crowd(c, 9 + k % 4);
        for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)
            CHECK_MSG(!g.tiles[y][x].density || (x == 20 && y == 20) || !rich(x, y), "houses at %d,%d", x, y);
        CHECK(g.cities[c].tiles >= 5);                              // and it still spreads
    }
}

static void it_builds_up_before_it_covers_good_land(void)
{
    int c = cramped(T_GRASS);
    g.cities[c].steered = 0;
    city_plan(&g, c);                                               // a farm went up on the marked tile: it thinks again
    crowd(c, DENSITY_MAX);
    CHECK(g.tiles[20][20].density == DENSITY_MAX && farm_at(21, 20));
    crowd(c, DENSITY_MAX + 1);                                      // nothing else is left
    CHECK(g.tiles[20][21].density == 1);
}

static void a_pick_on_good_land_stands(void)
{
    int c = cramped(T_GRASS);
    city_plan(&g, c);
    CHECK(g.cities[c].steered && city_spot(&g.cities[c]).x == 21);
    crowd(c, 2);
    CHECK(g.tiles[20][21].density == 1);
}

static void the_marker_can_be_moved(void)
{
    int c = city_of(6, false);
    Point out = {-1, -1}, up = out;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
        if (!city_can_build_at(&g, c, (Point){x, y})) continue;
        if (g.tiles[y][x].density) up = (Point){x, y}; else out = (Point){x, y};
    }
    CHECK(out.x >= 0 && up.x >= 0);
    city_steer(&g, c, up);
    crowd(c, 7);
    CHECK(g.tiles[up.y][up.x].density == 2 && !g.cities[c].steered);
    city_steer(&g, c, (Point){40, 40});                         // too far away: ignored
    CHECK(!g.cities[c].steered && city_spot(&g.cities[c]).x != 40);
}

static void someone_in_the_way_does_not_move_the_marker(void)
{
    int c = city_of(4, false);
    Point out = {-1, -1};
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)
        if (city_can_build_at(&g, c, (Point){x, y}) && !g.tiles[y][x].density) out = (Point){x, y};
    city_steer(&g, c, out);
    int w = put(U_WORKER, 0, out.x, out.y);
    crowd(c, 5);                                                // it grows somewhere else meanwhile
    CHECK(!g.tiles[out.y][out.x].density && g.cities[c].steered && city_spot(&g.cities[c]).x == out.x && city_spot(&g.cities[c]).y == out.y);
    g.units[w].active = false;
    crowd(c, 6);
    CHECK(g.tiles[out.y][out.x].density == 1);
}

static void the_choice_moves_the_marker(void)
{
    int c = city_of(9, false);
    city_set_tall(&g, c, true);
    int ups = 0;
    for (int i = 0; i < 6; i++) {
        Point spot = city_spot(&g.cities[c]);
        ups += g.tiles[spot.y][spot.x].density > 0;
        crowd(c, g.cities[c].population + 1);
    }
    CHECK_MSG(ups >= 4, "%d of 6 up", ups);
}

static void a_city_goes_on_the_way_last_picked(void)
{
    int c = city_of(9, false);
    Point up = {-1, -1}, out = up;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)
        if (city_can_build_at(&g, c, (Point){x, y})) *(g.tiles[y][x].density ? &up : &out) = (Point){x, y};
    CHECK(up.x >= 0 && out.x >= 0 && !g.cities[c].tall);
    city_steer(&g, c, up);
    CHECK(g.cities[c].tall);
    int before = g.cities[c].tiles;
    crowd(c, g.cities[c].population + 5);
    CHECK_MSG(g.cities[c].tall && g.cities[c].tiles <= before + 2, "%d to %d tiles", before, g.cities[c].tiles);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)
        if (!g.tiles[y][x].density && city_can_build_at(&g, c, (Point){x, y})) out = (Point){x, y};
    city_steer(&g, c, out);
    CHECK(!g.cities[c].tall);
    before = g.cities[c].tiles;
    crowd(c, g.cities[c].population + 6);
    CHECK_MSG(!g.cities[c].tall && g.cities[c].tiles >= before + 3, "%d to %d tiles", before, g.cities[c].tiles);
    city_steer(&g, c, (Point){40, 40});                     // nowhere near: changes nothing
    CHECK(!g.cities[c].tall);
}

static void sideways_turns_the_page_of_a_city(void)
{
    int w = town();
    g.units[w].active = false;
    p.selected = -1;
    press((Input){.a = true});
    CHECK(p.screen == SCREEN_CITY && !g.cities[0].tall);
    Point spot = city_spot(&g.cities[0]);
    int at = p.menu.at;
    for (int way = 0; way < 3; way++) {                         // back again with the stick, B or A, which makes nothing
        press((Input){.dir = {1, 0}});
        CHECK(p.screen == SCREEN_CITY && p.built && strstr(p.menu.lines[0].text, "Room in all"));
        press(way == 0 ? (Input){.dir = {-1, 0}} : way == 1 ? (Input){.b = true} : (Input){.a = true});
        CHECK(p.screen == SCREEN_CITY && !p.built && g.cities[0].item == ITEM_NONE);
    }
    CHECK(!g.cities[0].tall && city_spot(&g.cities[0]).x == spot.x && city_spot(&g.cities[0]).y == spot.y && p.menu.at == at);
    press((Input){.dir = {1, 1}});                              // a sloppy push down is still just down
    CHECK(p.menu.at != at);
}

static void the_c_buttons_move_the_marker(void)
{
    int w = town();
    g.units[w].active = false;
    crowd(0, 6);
    p.selected = -1;
    press((Input){.a = true});
    int moved = 0;
    static const Point WAYS[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int i = 0; i < 12; i++) {
        Point before = city_spot(&g.cities[0]);
        press((Input){.pan = WAYS[i % 4]});
        Point now = city_spot(&g.cities[0]);
        CHECK(city_can_build_at(&g, 0, now));
        int right = (now.x - now.y) - (before.x - before.y), down = (now.x + now.y) - (before.x + before.y);
        if (!right && !down) continue;
        moved++;
        CHECK(right * WAYS[i % 4].x + down * WAYS[i % 4].y > 0);
    }
    CHECK_MSG(moved >= 6 && g.cities[0].steered, "%d", moved);
    CHECK(p.screen == SCREEN_CITY);
}

static void the_city_screen_says_what_comes_next(void)
{
    CityCard card;
    int c = city_of(6, false);
    g.cities[c].food = 3;
    bool up = false, out = false;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
        if (!city_can_build_at(&g, c, (Point){x, y})) continue;
        city_steer(&g, c, (Point){x, y});
        city_card(&g, c, &card);
        CHECK(!card.stuck && strstr(card.growth, "Size 7 in "));
        if (g.tiles[y][x].density) up = true; else out = true;
    }
    CHECK(up && out);
    g.cities[c].food = -1;
    city_card(&g, c, &card);
    CHECK(card.stuck && strstr(card.growth, "Starving"));
}

static void the_city_screen_fits(void)
{
    static Menu m;
    CityCard card;
    game_setup_world(&g, 41, 4, 1, WORLD_LAND);
    g.players[0].human = 0;
    while (g.turn < 150 && !g.win_kind) {
        game_end_turn(&g);
        for (int c = 0; c < g.city_count; c++) {
            city_card(&g, c, &card);
            for (int page = 0; page < 2; page++) for (int i = m.at = 0; i == 0 || i < m.count; i++) {
                void (*show)(Menu *, const Game *, int) = page ? menu_built : menu_city;
                m.at = i;
                show(&m, &g, c);
                CHECK_MSG(strlen(m.lines[i].text) <= CITY_LIST_WIDTH, "%s", m.lines[i].text);
                int n = wrap_words(m.note, CITY_LIST_WIDTH);            // two lines at most
                CHECK_MSG(strlen(m.note + n) <= CITY_LIST_WIDTH + 1, "%s", m.note);
            }
            CHECK_MSG(strlen(card.making) <= CITY_BAR_WORDS && strlen(card.growth) <= CITY_BAR_WORDS && strlen(card.buttons) <= CITY_LINE, "%s|%s|%s", card.making, card.growth, card.buttons);
            CHECK(card.grown >= 0 && card.grown <= 100 && card.made >= 0 && card.made <= 100);
            // The rooms on the page add up to what the city can hold.
            int sum = 0;
            m.at = 0;
            menu_built(&m, &g, c);
            CHECK(atoi(m.lines[0].text + 18) == city_room(&g, &g.cities[c]));
            for (int i = 1; i < m.count; i++) if (m.lines[i].on && strlen(m.lines[i].text) == 21) sum += atoi(m.lines[i].text + 18);
            CHECK_MSG(sum == city_content_limit(&g, &g.cities[c]), "%d of %d", sum, city_content_limit(&g, &g.cities[c]));
        }
    }
}

static void long_words_wrap(void)
{
    CHECK(wrap_words("short", 10) == 5 && wrap_words("two words here", 10) == 9 && wrap_words("unbreakable", 5) == 5);
}

static void the_camera_makes_room_for_the_list(void)
{
    int w = town();
    g.units[w].active = false;
    p.selected = -1;
    Camera before = player_camera(&p);
    press((Input){.a = true});
    for (int i = 0; i < 60; i++) player_update(&p, &g, (Input){0}, 1 / 60.0f);
    Camera open = player_camera(&p);
    CHECK((open.x - open.y) - (before.x - before.y) > 4);       // looks to the right, so the city is on the left
    press((Input){.b = true});
    for (int i = 0; i < 60; i++) player_update(&p, &g, (Input){0}, 1 / 60.0f);
    Camera closed = player_camera(&p);
    CHECK(fabsf(closed.x - before.x) < 0.1f && fabsf(closed.y - before.y) < 0.1f);
}

static void rivals_go_up_and_wide(void)
{
    int tall = 0, all = 0;
    for (int seed = 0; seed < 4; seed++) {
        game_setup_world(&g, 300 + seed, 4, 1, WORLD_LAND);
        g.players[0].human = 0;
        while (g.turn < 90 && !g.win_kind) game_end_turn(&g);
        for (int i = 0; i < g.city_count; i++) tall += g.cities[i].tall, all++;
    }
    CHECK_MSG(tall && tall < all, "%d of %d", tall, all);
}

// --- Something to do for workers ---

static void a_farm_is_all_that_worked_land_wants(void)
{
    int w = town();
    p.selected = w;
    LandView v = player_land(&p, &g);
    Point at = first(v, MARK_TO_DO);
    Yield before = tile_yield(&g, 0, &g.tiles[at.y][at.x]);
    g.tiles[at.y][at.x].road = 1;                   // a road alone pays nothing
    CHECK(tile_yield(&g, 0, &g.tiles[at.y][at.x]).trade == before.trade && land_mark(&g, v, at.x, at.y) == MARK_TO_DO);
    g.tiles[at.y][at.x].road = 0;
    g.tiles[at.y][at.x].improved = 1;
    g.units[w].at = p.focus.cursor = at;
    CHECK(land_mark(&g, v, at.x, at.y) == MARK_NONE && !hint_has("road") && !info_has("trade"));
}

static void joined_cities_trade(void)
{
    int c = city_of(4, false);
    int alone = g.cities[c].trade;
    for (int links = 1; links <= LINKS_MAX + 2; links++) {
        g.cities[c].links = links;
        workers_prepare(&g);
        for (int i = 0; i < g.city_count; i++) workers_city(&g, i);
        CHECK(g.cities[c].trade == alone + LINK_TRADE * (links < LINKS_MAX ? links : LINKS_MAX));
    }
}

static void the_card_says_which_land_is_in_reach(void)
{
    town();
    TileCard c;
    int near = 0;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
        const Tile *t = &g.tiles[y][x];
        if (t->density || !land_card(&g, (Point){x, y}, &c)) continue;
        int away = 99;                              // from the nearest house, counting a diagonal as one
        for (int v = 0; v < MAP_SIZE; v++) for (int u = 0; u < MAP_SIZE; u++) if (g.tiles[v][u].density) {
            int d = abs(u - x) > abs(v - y) ? abs(u - x) : abs(v - y);
            if (d < away) away = d;
        }
        bool reach = away <= FIELD_RANGE && map_buildable(&g, x, y);
        CHECK(reach == (city_reaching(&g, x, y) == 0));
        CHECK((strstr(c.user, "In reach of") != NULL) == (reach && !t->worked));
        near += reach;
    }
    CHECK_MSG(near >= 20, "%d", near);
    g.cities[0].owner = 1;                          // what others can reach is their secret
    for (int y = 16; y < 25; y++) for (int x = 16; x < 25; x++) CHECK(!land_card(&g, (Point){x, y}, &c) || !strstr(c.user, "In reach"));
}

static void workers_in_town_help(void)
{
    int w = town();
    g.units[w].at = (Point){40, 40};
    city_assign_workers(&g);
    int alone = g.cities[0].production;
    g.units[w].at = (Point){20, 20};
    city_assign_workers(&g);
    CHECK(g.cities[0].production == alone + HELP_PRODUCTION);
    g.units[put(U_WORKER, 0, 20, 20)].at = (Point){20, 20};
    city_assign_workers(&g);
    CHECK(g.cities[0].production == alone + HELP_PRODUCTION);       // one team is enough
    g.units[w].owner = 1;
    g.units[w + 1].active = false;
    city_assign_workers(&g);
    CHECK(g.cities[0].production == alone);
}

static void the_menu_offers_to_help(void)
{
    int w = town(), at = -1;
    p.selected = w;
    press((Input){.a = true});
    for (int i = 0; i < p.menu.count; i++) if (p.menu.lines[i].value == DO_HELP) at = i;
    CHECK(at >= 0);
    p.menu.at = at;
    player_update(&p, &g, (Input){0}, 0.02f);
    CHECK(strstr(p.menu.note, "+2"));
    press((Input){.a = true});
    CHECK(g.units[w].order == ORDER_FORTIFY);
    p.selected = -1;
    p.focus.cursor = g.units[w].at;
    p.selected = w;
    CHECK(info_has("helping in town"));
}

static void idle_workers_go_and_help(void)
{
    world();
    int a = settle_at(0, 20, 20), b = settle_at(0, 25, 20);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].improved = g.tiles[y][x].road = 1;    // all done
    g.cities[a].food_store = g.cities[b].food_store = 0;
    int one = put(U_WORKER, 0, 22, 20), two = put(U_WORKER, 0, 22, 21);
    unit_order(&g, one, ORDER_AUTO);
    unit_order(&g, two, ORDER_AUTO);
    for (int i = 0; i < 5; i++) game_end_turn(&g);
    const Tile *s = &g.tiles[g.units[one].at.y][g.units[one].at.x], *t = &g.tiles[g.units[two].at.y][g.units[two].at.x];
    CHECK(s->density && t->density && s->city != t->city);
}

static void nobody_is_sent_to_farm_the_middle(void)
{
    int w = town();
    p.selected = w;
    LandView v = player_land(&p, &g);
    for (int y = 19; y <= 21; y++) for (int x = 19; x <= 21; x++) CHECK(land_mark(&g, v, x, y) == MARK_NONE);
    CHECK(count(v, MARK_TO_DO) == 5);
    for (int y = 19; y <= 21; y++) for (int x = 19; x <= 21; x++) if (!g.tiles[y][x].density) g.units[w].at = (Point){x, y};
    p.focus.cursor = g.units[w].at;
    CHECK(hint_has("Houses will go here"));
    press((Input){.a = true});
    CHECK(strstr(p.menu.info[0], "Houses will go here"));
}

static void a_worker_shows_where_to_build(void)
{
    int w = town();
    p.selected = w;
    LandView v = player_land(&p, &g);
    CHECK(v.mode == LAND_WORK && count(v, MARK_TO_DO) == 5);
    Point at = first(v, MARK_TO_DO);
    g.tiles[at.y][at.x].improved = g.tiles[at.y][at.x].road = 1;
    CHECK(count(v, MARK_TO_DO) == 4);
    p.selected = put(U_WARRIOR, 0, 30, 30);
    CHECK(player_land(&p, &g).mode == LAND_PLAIN);
}

static void settlers_show_what_a_city_would_live_from(void)
{
    town();
    p.selected = put(U_SETTLER, 0, 27, 20);
    p.focus.cursor = (Point){27, 20};
    LandView v = player_land(&p, &g);
    CHECK(v.mode == LAND_SETTLE && count(v, MARK_GIVES) == 24 && land_mark(&g, v, 27, 20) == MARK_NONE);
    // The rest of the land they have seen shows too, but not as land of that city.
    g.tiles[20][31].seen = 1, g.tiles[20][32].seen = 0;
    CHECK(land_mark(&g, v, 31, 20) == MARK_GIVES_FAR && land_mark(&g, v, 32, 20) == MARK_NONE);
    CHECK(land_dots(&g, v, (Point){29, 20}).food == tile_yield(&g, 0, &g.tiles[20][29]).food);
    press((Input){.dir = {1, 0}});                      // the dots go along to where they point
    v = player_land(&p, &g);
    Point to = player_aim(&p, &g).at;
    CHECK(to.x != 27 && v.around.x == to.x && v.around.y == to.y);
    g.tiles[to.y][to.x + 2].seen = 0;
    CHECK(land_mark(&g, v, to.x + 2, to.y) == MARK_NONE);       // nothing given away about land nobody has seen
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
    CHECK(hint_has("A:build a farm") && info_has("+2 food"));
    press((Input){.a = true});
    CHECK(p.menu.lines[p.menu.at].value == DO_IMPROVE && strstr(p.menu.note, "+2 food"));
    press((Input){.a = true});
    CHECK(g.units[w].order == ORDER_IMPROVE);
    g.units[w] = (Unit){.at = {40, 40}, .moves = 2, .active = true, .type = U_WORKER};
    p.selected = w;
    CHECK(hint_has("Nobody works here"));
}

static int order_line(int value)
{
    for (int i = 0; i < p.menu.count; i++) if (p.menu.lines[i].value == value) return i;
    return -1;
}

// The same land can feed people or bring trade, and that can be changed later.
static void land_takes_a_farm_or_a_trading_post(void)
{
    int w = town();
    Point at = g.units[w].at = (Point){23, 20};
    Tile *t = &g.tiles[at.y][at.x];
    Yield bare = tile_yield(&g, 0, t);
    p.selected = w;
    press((Input){.a = true});
    int farm = order_line(DO_IMPROVE), post = order_line(DO_POST);
    CHECK(farm == 0 && post == 1 && !strcmp(p.menu.lines[post].text, "Build a trading post"));
    p.menu.at = post;
    press((Input){.a = true});
    CHECK(g.units[w].order == ORDER_POST);
    for (int i = 0; i < IMPROVE_TURNS; i++) units_refresh(&g);
    Yield now = tile_yield(&g, 0, t);
    CHECK(t->improved && t->post && now.trade == bare.trade + POST_TRADE && now.food == bare.food && now.production == bare.production);
    TileCard c;
    CHECK(land_card(&g, at, &c) && !strcmp(c.built, "Trading post"));
    t->river = 1;
    CHECK(tile_yield(&g, 0, t).trade == now.trade + 1 + POST_RIVER_TRADE);
    t->river = 0;
    // And back again, but not by pressing A twice.
    t->worked = 1;
    p.selected = w;
    press((Input){.a = true});
    CHECK(p.menu.at < order_line(DO_IMPROVE) && !strstr(p.menu.info[0], "Nobody") && order_line(DO_POST) < 0 && !strcmp(p.menu.lines[order_line(DO_IMPROVE)].text, "To a farm"));
    while (p.menu.at < order_line(DO_IMPROVE)) { press((Input){.dir = {0, 1}}); press((Input){0}); }
    CHECK(strstr(p.menu.note, "not the trading post"));
    press((Input){.a = true});
    for (int i = 0; i < IMPROVE_TURNS; i++) units_refresh(&g);
    CHECK(t->improved && !t->post && tile_yield(&g, 0, t).food == bare.food + 2 && tile_yield(&g, 0, t).trade == bare.trade);
    // Not at sea, and a fort takes its place.
    t->post = 1;
    t->fort = 1;
    CHECK(!unit_can_post(&g, w) && !unit_can_improve(&g, w));
    CHECK(!land_takes_post(T_COAST) && !land_takes_post(T_MOUNTAIN) && land_takes_post(T_HILLS) && land_takes_post(T_FOREST));
}

// The jobs at hand come first, and what gives the worker away comes near the end.
static void a_workers_orders_begin_with_the_land(void)
{
    int w = town(), automatic = -1, wait = -1;
    settle_at(0, 26, 20);
    p.selected = w;
    press((Input){.a = true});
    for (int i = 0; i < p.menu.count; i++) {
        if (p.menu.lines[i].value == DO_AUTO) automatic = i;
        if (p.menu.lines[i].value == DO_SKIP) wait = i;
        CHECK(!strstr(p.menu.lines[i].text, "Road to"));
    }
    CHECK(automatic == p.menu.count - 2 && automatic == wait + 2 && p.menu.lines[p.menu.at].value != DO_AUTO);
}

static void the_card_names_the_city_that_works_it(void)
{
    town();
    TileCard c;
    int named = 0;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
        const Tile *t = &g.tiles[y][x];
        if (!land_card(&g, (Point){x, y}, &c)) continue;
        bool worked = t->worked && !t->density;
        CHECK(worked == (land_user(&g, (Point){x, y}) == 0) && worked == (strstr(c.user, "Worked by") != NULL));
        if (worked) { named++; CHECK(strstr(c.user, city_name(&g, 0)) != NULL); }
    }
    CHECK_MSG(named == 5, "%d", named);
}

static void the_card_describes_the_land(void)
{
    town();
    Point at = {30, 24};
    TileCard c;
    g.tiles[24][30] = (Tile){.terrain = T_FOREST, .improved = 1, .river = 1, .road = 1, .city = NO_CITY, .seen = 1};
    CHECK(land_card(&g, at, &c) && !strcmp(c.name, "Forest, river") && !strcmp(c.built, "Lumber camp, road"));
    CHECK(c.gives.food == 2 && c.gives.production == 4 && c.gives.trade == 1 && c.cover == COVER_PERCENT);
    g.tiles[24][30] = (Tile){.terrain = T_MOUNTAIN, .city = NO_CITY, .seen = 1};
    CHECK(land_card(&g, at, &c) && !strcmp(c.name, "Mountains") && !c.built[0]);
    CHECK(!c.gives.food && !c.gives.production && !c.gives.trade && !c.cover);
    g.tiles[24][30].seen = 0;
    CHECK(!land_card(&g, at, &c));
    CHECK(land_card(&g, (Point){20, 20}, &c) && strstr(c.built, ", size "));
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
    for (int t = 0; t < TECHS; t++) tech_learn(&g, 0, t);
    CHECK(!research_words(&g, words, sizeof words));
}

static void a_city_opens_in_its_place(void)
{
    town();
    g.cities[0].item = ITEM_NONE;
    g.cities[0].automatic = 0;
    focus_set(&p.focus, (Point){2, 30});
    p.selected = -1;
    player_news(&p, &g);
    for (int i = 0; i < 60 && p.screen != SCREEN_CITY; i++) player_update(&p, &g, (Input){0}, 1 / 60.0f);
    CHECK(p.screen == SCREEN_CITY);
    Camera first = player_camera(&p);
    for (int i = 0; i < 30; i++) player_update(&p, &g, (Input){0}, 1 / 60.0f);
    Camera last = player_camera(&p);
    CHECK_MSG(fabsf(first.x - last.x) + fabsf(first.y - last.y) < 0.01f, "slid by %f, %f", last.x - first.x, last.y - first.y);
}

static void a_new_split_shows_at_once(void)
{
    town();
    Player_State *me = &g.players[0];
    g.cities[0].trade = 20;
    player_count_income(&g, 0);
    int gold = me->gold, gold_rate = me->gold_rate, science_rate = me->science_rate, turns = tech_turns(&g, 0, K_WRITING);
    press((Input){.l = true});
    CHECK(p.screen == SCREEN_GAME);
    while (p.menu.lines[p.menu.at].value != GAME_FOCUS) press((Input){.dir = {0, 1}});
    press((Input){.a = true});
    press((Input){.a = true});
    CHECK(me->focus == FOCUS_SCIENCE && strstr(p.menu.lines[p.menu.at].text, "Science"));
    CHECK(me->science_rate > science_rate && me->gold_rate < gold_rate && me->gold == gold);
    CHECK(tech_turns(&g, 0, K_WRITING) < turns);
    char words[40];
    snprintf(words, sizeof words, "Gold %d (%+d)", me->gold, me->gold_rate);
    CHECK(strstr(p.menu.info[1], words));
    snprintf(words, sizeof words, "Writing (%d)", tech_turns(&g, 0, K_WRITING));
    CHECK_MSG(strstr(p.menu.lines[0].text, words), "%s", p.menu.lines[0].text);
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
            for (int o = 0; o < TECHS; o++) {           // the line runs along one of the two rows
                TreePlace b = tree_place(o);
                CHECK_MSG(b.row != (from.early ? a.row : from.row) || b.column <= from.column || b.column >= a.column, "%s covers the line from %s to %s",
                          TECHNOLOGIES[o].name, TECHNOLOGIES[need].name, TECHNOLOGIES[t].name);
            }
        }
    }
}

#define LEAST_APART 3               // pixels; closer than this, two lines look like one

static bool between(int a, int from, int to) { return from < to ? a >= from && a <= to : a >= to && a <= from; }

// Two level stretches, or two upright ones, that run beside each other too closely to tell apart.
static bool side_by_side(int at, int from, int to, int other, int other_from, int other_to)
{
    return abs(at - other) < LEAST_APART && (between(from, other_from, other_to) || between(to, other_from, other_to) || between(other_from, from, to));
}

static bool lines_mix(TreePath a, TreePath b)
{
    int level_a[2][3] = {{a.y0, a.x0, a.turn}, {a.y1, a.turn, a.x1}}, level_b[2][3] = {{b.y0, b.x0, b.turn}, {b.y1, b.turn, b.x1}};
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++)
            if (side_by_side(level_a[i][0], level_a[i][1], level_a[i][2], level_b[j][0], level_b[j][1], level_b[j][2])) return true;
    return a.y0 != a.y1 && b.y0 != b.y1 && side_by_side(a.turn, a.y0, a.y1, b.turn, b.y0, b.y1);
}

static int crossings(TreePath upright, TreePath level)
{
    if (upright.y0 == upright.y1) return 0;
    bool first = between(level.y0, upright.y0, upright.y1) && between(upright.turn, level.x0, level.turn);
    bool second = level.y0 != level.y1 && between(level.y1, upright.y0, upright.y1) && between(upright.turn, level.turn, level.x1);
    return first + second;
}

// Lines from different technologies may cross, but a shared stretch would show a need that isn't there.
static void the_lines_of_the_tree_can_be_told_apart(void)
{
    int from[TECHS * 2], to[TECHS * 2], lines = 0, crossed = 0;
    for (int t = 0; t < TECHS; t++)
        for (int n = 0; n < 2; n++) if (TECHNOLOGIES[t].needs[n] != NO_TECH) from[lines] = TECHNOLOGIES[t].needs[n], to[lines++] = t;
    for (int i = 0; i < lines; i++)
        for (int j = 0; j < i; j++) {
            if (from[i] == from[j]) continue;                   // one technology's own lines may run together
            TreePath a = tree_path(from[i], to[i]), b = tree_path(from[j], to[j]);
            CHECK_MSG(!lines_mix(a, b), "%s to %s runs into %s to %s", TECHNOLOGIES[from[i]].name, TECHNOLOGIES[to[i]].name,
                      TECHNOLOGIES[from[j]].name, TECHNOLOGIES[to[j]].name);
            crossed += crossings(a, b) + crossings(b, a);
        }
    CHECK_MSG(crossed <= 10, "%d crossings", crossed);
}

static void the_stick_reaches_every_technology(void)
{
    static const Point STEPS[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int start = 0; start < TECHS; start++) {
        uint64_t reached = 1ull << start;
        for (int round = 0; round < TECHS; round++)
            for (int t = 0; t < TECHS; t++)
                for (int s = 0; s < 4; s++) if (reached >> t & 1) reached |= 1ull << tree_move(t, STEPS[s]);
        CHECK(reached == (1ull << TECHS) - 1);
    }
}

static bool described(int tech, const char *text)
{
    TreeText words;
    tree_describe(&words, &g, tech);
    for (int i = 0; i < TREE_LINES; i++) if (strstr(words.lines[i], text)) return true;
    return false;
}

// What is done most often comes first. A lone unit in the open, in good health.
static void waiting_comes_first(void)
{
    static const struct { uint8_t type, first; } ORDERS[] = {
        {U_WARRIOR, DO_SKIP}, {U_HORSEMAN, DO_SKIP}, {U_CATAPULT, DO_SKIP}, {U_SCOUT, DO_AUTO}, {U_SETTLER, DO_FOUND}};
    for (unsigned i = 0; i < sizeof ORDERS / sizeof *ORDERS; i++) {
        static Menu m;
        world();
        int unit = put(ORDERS[i].type, 0, 20, 20);
        menu_orders(&m, &g, unit);
        CHECK_MSG(m.lines[0].value == ORDERS[i].first, "%s: %s", unit_info(&g, 0, ORDERS[i].type)->name, m.lines[0].text);
        g.units[unit].damage = 5;
        menu_orders(&m, &g, unit);
        if (ORDERS[i].first == DO_SKIP) CHECK(m.lines[0].value == DO_SKIP && m.lines[1].value == DO_HEAL && m.lines[2].value == DO_FORTIFY);
        CHECK(m.lines[m.count - 1].value == DO_DISBAND);
    }
}

// Pointing at someone else's unit tells what it is worth, in their city too, and when it could be captured.
static void other_units_are_told_in_full(void)
{
    world();
    int mine = put(U_WARRIOR, 0, 20, 20), city = settle_at(1, 24, 20), archer = put(U_ARCHER, 1, 24, 20);
    put(U_WORKER, 1, 21, 20);
    for (int y = 10; y < 30; y++) for (int x = 10; x < 30; x++) g.tiles[y][x].seen = g.tiles[y][x].visible = 0xF;
    g.players[0].researching = K_WRITING;
    player_start(&p, &g);
    p.selected = -1;
    focus_set(&p.focus, (Point){24, 20});
    const UnitInfo *u = unit_info(&g, 1, U_ARCHER);
    char words[80];
    snprintf(words, sizeof words, "%s %s in %s  { %d } %d ` %d | %d", player_name(&g, 1), u->name, city_name(&g, city), u->attack, u->defense, u->moves, HEALTH);
    CHECK_MSG(info_has(words), "%s, not %s", info, words);
    TileCard c;
    int own = settle_at(0, 14, 20);
    CHECK(land_card(&g, (Point){24, 20}, &c) && strstr(c.built, city_name(&g, city)) && strstr(c.user, player_name(&g, 1)));
    CHECK(land_card(&g, (Point){14, 20}, &c) && strstr(c.built, city_name(&g, own)) && strstr(c.user, "No soldiers"));
    put(U_ARCHER, 0, 14, 20);
    CHECK(land_card(&g, (Point){14, 20}, &c) && strstr(c.user, "Held by") && strstr(c.user, unit_info(&g, 0, U_ARCHER)->name));
    g.units[archer].active = false;
    CHECK_MSG(info_has(" city") && info_has(city_name(&g, city)), "%s", info);
    focus_set(&p.focus, (Point){21, 20});
    CHECK_MSG(info_has("can be captured"), "%s", info);
    g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
    CHECK_MSG(!info_has("captured"), "%s", info);
    p.selected = mine;
    p.plan = (Plan){.step = {{1, 0}}, .count = 1};
    CHECK_MSG(hint_has("At peace") && info_has(unit_info(&g, 1, U_WORKER)->name), "%s", info);
    g.players[0].relation[1] = g.players[1].relation[0] = WAR;
    CHECK_MSG(hint_has("A:capture") && info_has("Capture"), "%s", info);
}

static void technologies_say_what_they_do(void)
{
    town();
    CHECK(described(K_BRONZE, "Spearmen:    { 5  } 8  ` ") && described(K_BRONZE, "Barracks: Soldiers fight 25% better"));
    CHECK(described(K_WRITING, "Library: +50% science") && described(K_WRITING, "Leads to Philosophy, Mathematics"));
    CHECK(described(K_MATHEMATICS, "Catapult") && described(K_MATHEMATICS, "Aqueduct") && described(K_MATHEMATICS, "Needs Writing, Masonry"));
    CHECK(described(K_SAILING, "carries 4") && described(K_POTTERY, "Known"));
    for (int t = 0; t < TECHS * PEOPLES; t++) {            // their own units and buildings have other words
        g.players[0].nature = t / TECHS;
        TreeText words;
        tree_describe(&words, &g, t % TECHS);
        for (int i = 0; i < TREE_LINES; i++) CHECK_MSG(strlen(words.lines[i]) <= MENU_WIDTH, "%s: %s", TECHNOLOGIES[t % TECHS].name, words.lines[i]);
        int rows = 0;                           // beside the picture they take more lines
        for (int i = 0; i < TREE_LINES; i++)
            for (const char *rest = words.lines[i]; *rest; rows++) {
                int n = wrap_words(rest, TREE_WORDS - (rest == words.lines[i] ? 0 : 2));
                rest += n + (rest[n] == ' ');
            }
        CHECK_MSG(rows <= TREE_ROOM, "%s for the %s: %d rows", TECHNOLOGIES[t % TECHS].name, PEOPLE[t / TECHS].name, rows);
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
    press((Input){.dir = {0, -1}});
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

// The line under a city's name on the map.
static void a_city_says_what_it_makes(void)
{
    char words[32], want[32];
    world();
    int mine = settle_at(0, 20, 20), theirs = settle_at(1, 40, 40);
    g.players[0].techs = 1u << K_BRONZE | 1u << K_MASONRY | 1u << K_CURRENCY;
    city_set_item(&g, mine, ITEM_UNIT(U_SPEARMAN));
    snprintf(want, sizeof want, "%s (%d)", item_name(&g, 0, ITEM_UNIT(U_SPEARMAN)), city_turns_to_make(&g, mine, ITEM_UNIT(U_SPEARMAN)));
    CHECK(city_work(&g, mine, words, sizeof words));
    CHECK_MSG(!strcmp(words, want), "%s, not %s", words, want);
    city_set_item(&g, mine, ITEM_WEALTH);
    CHECK(city_work(&g, mine, words, sizeof words) && !strcmp(words, "Wealth"));      // which is never done
    city_set_item(&g, mine, ITEM_NONE);
    CHECK(city_work(&g, mine, words, sizeof words) && !strcmp(words, "Idle"));
    CHECK(!city_work(&g, theirs, words, sizeof words));                             // that is their secret
    g.players[0].hide_work = 1;
    CHECK(!city_work(&g, mine, words, sizeof words));
}

int main(void)
{
    RUN(a_city_says_what_it_makes);
    RUN(a_city_shows_the_land_it_works); RUN(a_worker_shows_where_to_build);
    RUN(a_covered_farm_moves); RUN(it_looks_for_fertile_land); RUN(it_keeps_to_land_that_suits_it);
    RUN(it_leaves_the_middle_and_other_farms_alone); RUN(with_nowhere_to_go_it_is_lost); RUN(people_without_land_work_in_town);
    RUN(tall_cities_take_less_land); RUN(houses_keep_off_good_land); RUN(it_builds_up_before_it_covers_good_land); RUN(a_pick_on_good_land_stands); RUN(it_grows_where_the_marker_is); RUN(the_marker_can_be_moved);
    RUN(someone_in_the_way_does_not_move_the_marker); RUN(the_choice_moves_the_marker); RUN(a_city_goes_on_the_way_last_picked); RUN(sideways_turns_the_page_of_a_city);
    RUN(the_c_buttons_move_the_marker); RUN(rivals_go_up_and_wide);
    RUN(the_city_screen_says_what_comes_next); RUN(the_city_screen_fits); RUN(long_words_wrap); RUN(the_camera_makes_room_for_the_list); RUN(a_farm_is_all_that_worked_land_wants); RUN(joined_cities_trade); RUN(the_card_says_which_land_is_in_reach);
    RUN(workers_in_town_help); RUN(the_menu_offers_to_help); RUN(idle_workers_go_and_help);
    RUN(nobody_is_sent_to_farm_the_middle); RUN(settlers_show_what_a_city_would_live_from); RUN(a_worker_among_houses_is_told_why);
    RUN(a_worker_on_worked_land_can_build); RUN(a_workers_orders_begin_with_the_land); RUN(land_takes_a_farm_or_a_trading_post); RUN(the_card_describes_the_land); RUN(the_card_names_the_city_that_works_it);
    RUN(the_card_shows_only_over_the_map); RUN(the_line_below_adds_to_the_card); RUN(research_is_never_a_mystery);
    RUN(a_new_split_shows_at_once); RUN(a_city_opens_in_its_place);
    RUN(the_tree_is_drawn_soundly); RUN(the_lines_of_the_tree_can_be_told_apart); RUN(the_stick_reaches_every_technology); RUN(technologies_say_what_they_do);
    RUN(picking_a_far_idea_starts_with_what_it_needs); RUN(turns_left_are_counted);
    RUN(waiting_comes_first); RUN(other_units_are_told_in_full);
    return FINISH();
}
