#include "city.h"

#include <stdlib.h>
#include <string.h>
#include "air.h"
#include "government.h"
#include "map.h"
#include "players.h"
#include "rules.h"
#include "space.h"
#include "units.h"

// The box around a city's built tiles, and some more on each side.
#define EACH_NEAR(c, more, x, y) \
    for (int y = at_least((c)->low.y - (more)); y <= at_most((c)->high.y + (more)); y++) \
        for (int x = at_least((c)->low.x - (more)); x <= at_most((c)->high.x + (more)); x++)
#define EACH_TILE(x, y) for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++)

static int at_least(int v) { return v < 0 ? 0 : v; }
static int at_most(int v) { return v >= map_size ? map_size - 1 : v; }

static const Point SIDES[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
static const Yield TERRAIN_YIELD[] = YIELD_TABLE, CENTER_YIELD = YIELD_CENTER, RIVER_YIELD = YIELD_RIVER;
static const Yield IMPROVED_YIELD[] = IMPROVE_TABLE, GOOD_YIELD[] = GOOD_TABLE;
// Set while workers are being handed out: how to walk the tiles each city may work.
static int16_t first_tile[MAX_CITIES], next_tile[MAP_MAX * MAP_MAX];
static uint8_t touching[MAX_CITIES];
static bool helped[MAX_CITIES];

#define FIRST_BUILDINGS 16
_Static_assert(BUILDING_TYPES <= FIRST_BUILDINGS * 2, "a building with no place in the save");
bool city_has(const City *c, BuildingType b) { return (c->late_buildings << FIRST_BUILDINGS | c->buildings) >> b & 1; }

void city_add(City *c, BuildingType b)
{
    if (b < FIRST_BUILDINGS) c->buildings |= 1 << b;
    else c->late_buildings |= 1 << (b - FIRST_BUILDINGS);
}

void city_lose(City *c, BuildingType b)
{
    if (b < FIRST_BUILDINGS) c->buildings &= ~(1 << b);
    else c->late_buildings &= ~(1 << (b - FIRST_BUILDINGS));
}

int city_store_size(const Game *g, const City *c)
{
    int percent = 100 - (city_has(c, B_HOSPITAL) ? HOSPITAL_GROWTH : 0) - player_trait(g, c->owner, FERTILE);
    return (STORE_BASE + c->population * STORE_PERCENT / 100) * percent / 100;
}

static bool in_city(const Game *g, int city, int x, int y)
{
    return map_inside(x, y) && g->tiles[y][x].density && g->tiles[y][x].city == city;
}

Yield improve_yield(const Game *g, int player, const Tile *t, bool post)
{
    if (post) return (Yield){.trade = POST_TRADE + (t->river ? POST_RIVER_TRADE : 0) + (tech_known(g, player, K_PRINTING) ? PRINTING_MORE : 0)};
    Yield y = IMPROVED_YIELD[t->terrain];
    if (y.food && tech_known(g, player, K_AGRICULTURE)) y.food += AGRICULTURE_MORE;
    if (y.production && tech_known(g, player, K_ENGINEERING)) y.production += ENGINEERING_MORE;
    return y;
}

Yield tile_yield(const Game *g, int player, const Tile *t)
{
    Yield y = TERRAIN_YIELD[t->terrain];
    if (t->river) {
        y.food += RIVER_YIELD.food;
        y.production += RIVER_YIELD.production;
        y.trade += RIVER_YIELD.trade;
    }
    if (t->improved) {
        Yield adds = improve_yield(g, player, t, t->post);
        y.food += adds.food;
        y.production += adds.production;
        y.trade += adds.trade;
    }
    int good = good_seen(g, player, t);
    if (good) {
        y.food += GOOD_YIELD[good].food;
        y.production += GOOD_YIELD[good].production;
        y.trade += GOOD_YIELD[good].trade;
    }
    return y;
}

bool city_middle(const City *c, int x, int y)
{
    return abs(x - c->center.x) <= 1 && abs(y - c->center.y) <= 1;
}

int city_crafts(const Game *g, int city)
{
    const City *c = &g->cities[city];
    int people = c->population;
    EACH_NEAR(c, FIELD_RANGE, x, y) {
        const Tile *t = &g->tiles[y][x];
        people -= t->worked && !t->density && t->city == city;
    }
    return people;
}

int city_links_used(const City *c) { return c->links < LINKS_MAX ? c->links : LINKS_MAX; }

void change_add(Game *g, ChangeKind kind, Point at, int city)
{
    if (g->change_count < MAX_CHANGES) g->changes[g->change_count++] = (Change){kind, at, city};
}

// --- Working the land ---

#define MIDDLE_LAST 10000           // among equals, land that will soon be houses

// Houses of the same city on all four sides.
static bool indoors(const Game *g, int x, int y)
{
    const Tile *t = &g->tiles[y][x];
    for (int d = 0; d < 4; d++) {
        int u = x + SIDES[d].x, v = y + SIDES[d].y;
        if (!map_inside(u, v) || !g->tiles[v][u].density || g->tiles[v][u].city != t->city) return false;
    }
    return true;
}

// For every open tile in reach of a city: the nearest, older first. Mountains too, though nobody works them.
static void find_owners(const Game *g, uint8_t owner[MAP_MAX][MAP_MAX])
{
    static uint8_t distance[MAP_MAX][MAP_MAX];
    memset(owner, NO_CITY, MAP_MAX * MAP_MAX);
    memset(distance, 0xFF, sizeof distance);
    EACH_TILE(x, y) {
        if (!g->tiles[y][x].density) continue;
        int city = g->tiles[y][x].city;
        if (indoors(g, x, y)) continue;             // the houses around it are nearer to everywhere
        for (int v = -FIELD_RANGE; v <= FIELD_RANGE; v++)
            for (int u = -FIELD_RANGE; u <= FIELD_RANGE; u++) {
                int tx = x + u, ty = y + v, d = u * u + v * v;
                if (!map_inside(tx, ty) || g->tiles[ty][tx].terrain == T_OCEAN || g->tiles[ty][tx].density) continue;
                if (d > distance[ty][tx] || (d == distance[ty][tx] && city >= owner[ty][tx])) continue;
                distance[ty][tx] = d;
                owner[ty][tx] = city;
            }
    }
}

// Counts, for every city, the other cities it touches.
static void find_touching(const Game *g)
{
    static uint64_t beside[MAX_CITIES];
    memset(beside, 0, sizeof beside);
    EACH_TILE(x, y) {
        const Tile *t = &g->tiles[y][x];
        if (!t->density) continue;
        for (int d = 0; d < 4; d += 2) {            // each pair of tiles once
            int u = x + SIDES[d].x, v = y + SIDES[d].y;
            if (!map_inside(u, v) || !g->tiles[v][u].density || g->tiles[v][u].city == t->city) continue;
            beside[t->city] |= 1ull << g->tiles[v][u].city;
            beside[g->tiles[v][u].city] |= 1ull << t->city;
        }
    }
    for (int i = 0; i < g->city_count; i++) touching[i] = __builtin_popcountll(beside[i]);
}

void workers_city(Game *g, int city)
{
    typedef struct { Point at; Yield yield; int16_t distance; } Choice;
    static Choice choices[MAP_MAX * MAP_MAX];
    City *c = &g->cities[city];
    int count = 0;
    for (int n = first_tile[city]; n >= 0; n = next_tile[n]) {
        int x = n % MAP_MAX, y = n / MAP_MAX;
        // Nobody farms under an enemy's nose.
        int soldier = g->player_count > 1 ? unit_soldier_at(g, (Point){x, y}) : -1;
        if (soldier >= 0 && at_war(g, c->owner, g->units[soldier].owner)) continue;
        int dx = x - c->center.x, dy = y - c->center.y;
        choices[count++] = (Choice){{x, y}, tile_yield(g, c->owner, &g->tiles[y][x]), dx * dx + dy * dy + (city_middle(c, x, y) ? MIDDLE_LAST : 0)};
    }

    int food = CENTER_YIELD.food - c->population, production = CENTER_YIELD.production + (helped[city] ? HELP_PRODUCTION : 0);
    int trade = CENTER_YIELD.trade + TOUCHING_TRADE * touching[city] + LINK_TRADE * city_links_used(c) + (city_has(c, B_TEMPLE) ? TEMPLE_TRADE : 0);
    Point dock;
    if (wonder_holder(g, W_GARDENS) == c->owner) food += GARDEN_FOOD;
    if (wonder_holder(g, W_LIGHTHOUSE) == c->owner && city_dock(g, city, false, &dock)) trade += HARBOR_TRADE;
    int crafts = 0;
    for (int citizen = 0; citizen < c->population; citizen++) {
        int best = -1, best_score = -1;
        bool hungry = food < SURPLUS_WANTED;
        for (int i = 0; i < count; i++) {
            Yield y = choices[i].yield;
            int all = y.food + y.production + y.trade, score = hungry ? y.food * 16 + all : all * 16 + y.food;
            if (score < best_score || (score == best_score && choices[i].distance >= choices[best].distance)) continue;
            best = i;
            best_score = score;
        }
        if (best < 0) { crafts = c->population - citizen; break; }
        Tile *t = &g->tiles[choices[best].at.y][choices[best].at.x];
        t->worked = 1;
        food += choices[best].yield.food;
        production += choices[best].yield.production;
        trade += choices[best].yield.trade;
        choices[best] = choices[--count];
    }
    production += crafts * CRAFT_PRODUCTION;
    trade += crafts * CRAFT_TRADE;
    if (wonder_here(g, city, W_COLOSSUS)) trade *= COLOSSUS_TIMES;
    c->food = food;
    c->production = production;
    c->trade = trade;
    city_plan(g, city);
}

void city_helpers(const Game *g, bool out[MAX_CITIES])
{
    memset(out, 0, MAX_CITIES * sizeof *out);
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        const Tile *t = &g->tiles[u->at.y][u->at.x];
        if (u->active && u->type == U_WORKER && t->density && g->cities[t->city].owner == u->owner) out[t->city] = true;
    }
}

static unsigned times;
unsigned workers_times(void) { return times; }

void workers_prepare(Game *g)
{
    times++;
    static uint8_t owner[MAP_MAX][MAP_MAX];
    find_owners(g, owner);
    EACH_TILE(x, y) {
        Tile *t = &g->tiles[y][x];
        if (t->density) continue;
        t->worked = 0;
        t->city = owner[y][x];
    }
    find_touching(g);
    city_helpers(g, helped);
    memset(first_tile, 0xFF, sizeof first_tile);
    for (int n = map_size * MAP_MAX - 1; n >= 0; n--) {
        int city = owner[n / MAP_MAX][n % MAP_MAX];
        if (city == NO_CITY || !map_buildable(g, n % MAP_MAX, n / MAP_MAX)) continue;
        next_tile[n] = first_tile[city];
        first_tile[city] = n;
    }
}

void city_assign_workers(Game *g)
{
    workers_prepare(g);
    for (int i = 0; i < g->city_count; i++) workers_city(g, i);
}

// --- Growing and shrinking ---

// Farms go on any open ground, a trading post on any land; the rest need the same kind.
static bool suits(bool post, int from, int to)
{
    if (post) return land_takes_post(to);
    return from == to || (from == T_GRASS && to == T_PLAINS) || (from == T_PLAINS && to == T_GRASS);
}

// The nearest house decides, as in find_owners.
int city_reaching(const Game *g, int x, int y)
{
    if (!map_buildable(g, x, y) || g->tiles[y][x].density) return NO_CITY;
    int best = NO_CITY, nearest = 0xFF;
    for (int v = -FIELD_RANGE; v <= FIELD_RANGE; v++)
        for (int u = -FIELD_RANGE; u <= FIELD_RANGE; u++) {
            if (!map_inside(x + u, y + v) || !g->tiles[y + v][x + u].density) continue;
            int owner = g->tiles[y + v][x + u].city, d = u * u + v * v;
            if (d < nearest || (d == nearest && owner < best)) nearest = d, best = owner;
        }
    return best;
}

// Houses have covered an improved tile. It moves to the most fertile land that
// suits it, not too far away.
static void move_improvement(Game *g, int city, Point from)
{
    const City *c = &g->cities[city];
    Tile *old = &g->tiles[from.y][from.x], *to = NULL;
    int best = 0;
    Point at = from;
    EACH_NEAR(c, FIELD_RANGE, x, y) {
        Tile *t = &g->tiles[y][x];
        if (t->density || t->improved || t->fort || !suits(old->post, old->terrain, t->terrain) || !map_buildable(g, x, y)) continue;
        if (city_middle(c, x, y) || city_reaching(g, x, y) != city) continue;
        Yield land = tile_yield(g, c->owner, t);
        int dx = x - from.x, dy = y - from.y;
        int score = 1000 + (land.food * 4 + land.production + land.trade) * FERTILE_PULL - (dx * dx + dy * dy);
        if (score > best) best = score, to = t, at = (Point){x, y};
    }
    bool post = old->post;
    old->improved = old->post = 0;
    if (to) {
        to->improved = 1;
        to->post = post;
        to->work = 0;
        change_add(g, CHANGE_FARM, at, city);
    } else if (g->players[c->owner].human) event_add(g, (Event){.kind = EVENT_COVERED, .who = c->owner, .other = NOBODY, .what = city, .foe = old->terrain, .extra = post, .at = from});
}

static void build_up(Game *g, int city, Point at)
{
    Tile *t = &g->tiles[at.y][at.x];
    int farmers = t->improved && !t->density ? (t->worked && t->city != NO_CITY ? t->city : city) : NO_CITY;
    if (!t->density) {
        t->claimed = ++g->claims;
        t->city = city;
        t->worked = t->ruins = t->work = 0;
        City *c = &g->cities[city];
        c->tiles++;
        if (at.x < c->low.x) c->low.x = at.x;
        if (at.y < c->low.y) c->low.y = at.y;
        if (at.x > c->high.x) c->high.x = at.x;
        if (at.y > c->high.y) c->high.y = at.y;
        unit_reveal(g, c->owner, at, SIGHT);
    }
    t->density++;
    g->cities[city].population++;
    g->cities[city].growths++;
    change_add(g, CHANGE_BUILD, at, city);
    if (farmers != NO_CITY) move_improvement(g, farmers, at);
}

// Nobody builds over settlers, diggers or strangers. Your own soldiers make room.
static bool in_the_way(const Game *g, int player, Point at)
{
    int soldier = unit_soldier_at(g, at);
    return unit_civilian_at(g, at) >= 0 || (soldier >= 0 && g->units[soldier].owner != player);
}

// Houses go around these.
static bool built_over(const Tile *t) { return t->fort || t->hut || t->camp; }

// Better left to the farmers, unless the player picks it.
static bool good_land(const Game *g, int player, const Tile *t) { return !t->density && (t->river || t->improved || good_seen(g, player, t)); }

static bool pick_claim(Game *g, int city, bool any, Point *out)
{
    static const int8_t TERRAIN_SCORE[] = SCORE_TABLE;
    int best = -100;
    const City *c = &g->cities[city];
    EACH_NEAR(c, 1, x, y) {
        const Tile *t = &g->tiles[y][x];
        if (t->density || built_over(t) || (!any && good_land(g, c->owner, t)) || !map_buildable(g, x, y)) continue;
        int neighbors = 0;
        bool road = false;
        for (int d = 0; d < 4; d++) {
            int u = x + SIDES[d].x, v = y + SIDES[d].y;
            neighbors += in_city(g, city, u, v);
            road |= map_inside(u, v) && g->tiles[v][u].road;
        }
        if (!neighbors || in_the_way(g, c->owner, (Point){x, y})) continue;
        int score = TERRAIN_SCORE[t->terrain] + (road ? SCORE_ROAD : 0) +
                    neighbors + rng_next(&g->rng) % SCORE_JITTER;
        if (score > best) { best = score; *out = (Point){x, y}; }
    }
    return best > -100;
}

// How many sides of a house are built as tall, or can never be built.
static int closed_sides(const Game *g, int x, int y)
{
    int closed = 0;
    for (int d = 0; d < 4; d++) {
        int u = x + SIDES[d].x, v = y + SIDES[d].y;
        closed += !map_buildable(g, u, v) || built_over(&g->tiles[v][u]) || g->tiles[v][u].density >= g->tiles[y][x].density;
    }
    return closed;
}

// The oldest tile that is closed in enough to build upward.
static bool pick_denser(const Game *g, int city, int sides, Point *out)
{
    int oldest = -1;
    EACH_NEAR(&g->cities[city], 0, x, y) {
        const Tile *t = &g->tiles[y][x];
        if (!in_city(g, city, x, y) || t->density >= DENSITY_MAX || closed_sides(g, x, y) < sides) continue;
        if (oldest >= 0 && t->claimed > oldest) continue;
        oldest = t->claimed;
        *out = (Point){x, y};
    }
    return oldest >= 0;
}

static bool pick_spot(Game *g, int city, Point *out)
{
    const City *c = &g->cities[city];
    bool up_first = c->tall ? c->growths % TALL_OUT != TALL_OUT - 1 : c->growths % WIDE_UP == WIDE_UP - 1;
    int sides = c->tall ? UP_SIDES : WIDE_SIDES;
    return (up_first && pick_denser(g, city, sides, out)) || pick_claim(g, city, false, out) ||
           pick_denser(g, city, UP_SIDES, out) || pick_claim(g, city, true, out);
}

// --- The marker ---

static const Point NOWHERE = {-1, -1};

Point city_spot(const City *c) { return (Point){c->spot_x, c->spot_y}; }

bool city_can_build_at(const Game *g, int city, Point at)
{
    if (!map_buildable(g, at.x, at.y)) return false;
    const Tile *t = &g->tiles[at.y][at.x];
    if (t->density) return t->city == city && t->density < DENSITY_MAX && closed_sides(g, at.x, at.y) >= UP_SIDES;
    if (built_over(t)) return false;
    for (int d = 0; d < 4; d++) if (in_city(g, city, at.x + SIDES[d].x, at.y + SIDES[d].y)) return true;
    return false;
}

static void move_marker(City *c, Point at, bool steered)
{
    c->spot_x = at.x;
    c->spot_y = at.y;
    c->steered = steered;
}

void city_plan(Game *g, int city)
{
    City *c = &g->cities[city];
    Point at = NOWHERE, was = city_spot(c);         // nowhere, if the city is full
    bool open = city_can_build_at(g, city, was);
    if (open && (c->steered || !good_land(g, c->owner, &g->tiles[was.y][was.x]))) return;
    bool found = pick_spot(g, city, &at);
    if (open && (!found || good_land(g, c->owner, &g->tiles[at.y][at.x]))) return;   // no better than before
    move_marker(c, at, false);
}

void city_steer(Game *g, int city, Point at)
{
    if (!city_can_build_at(g, city, at)) return;
    g->cities[city].tall = g->tiles[at.y][at.x].density > 0;
    move_marker(&g->cities[city], at, true);
}

void city_set_tall(Game *g, int city, bool tall)
{
    City *c = &g->cities[city];
    if (c->tall == tall) return;
    c->tall = tall;
    move_marker(c, NOWHERE, false);
    city_plan(g, city);
}

static bool grow(Game *g, int city)
{
    City *c = &g->cities[city];
    city_plan(g, city);
    Point at = city_spot(c), other;
    bool open = city_can_build_at(g, city, at), waits = open && !g->tiles[at.y][at.x].density && in_the_way(g, c->owner, at);
    if (!open) return false;
    if (waits && pick_spot(g, city, &other)) {      // someone stands there: build elsewhere for now
        build_up(g, city, other);
        if (!c->steered) move_marker(c, NOWHERE, false);
    } else if (waits) return false;
    else {
        build_up(g, city, at);
        move_marker(c, NOWHERE, false);
    }
    city_plan(g, city);
    return true;
}

bool city_join(Game *g, int city, int unit)
{
    Unit *u = &g->units[unit];
    if (!u->active || u->type != U_SETTLER || u->owner != g->cities[city].owner || unit_aboard(g, unit) || !in_city(g, city, u->at.x, u->at.y)) return false;
    if (!grow(g, city)) return false;
    for (int i = 1; i < SETTLER_PEOPLE; i++) grow(g, city);
    u->active = false;
    return true;
}

void city_shrink_at(Game *g, int city, Point at, bool ruins)
{
    Tile *t = &g->tiles[at.y][at.x];
    City *c = &g->cities[city];
    if (c->population <= 1 || !in_city(g, city, at.x, at.y)) return;
    if (t->density == 1 && at.x == c->center.x && at.y == c->center.y) return;
    c->population--;
    change_add(g, CHANGE_SHRINK, at, city);
    if (--t->density) return;
    t->ruins = ruins;
    t->city = NO_CITY;
    t->claimed = ruins ? g->turn : 0;
    t->rail = 0;                                    // the road is still there
    c->tiles--;
}

void city_shrink(Game *g, int city, bool ruins)
{
    const City *c = &g->cities[city];
    Point at = c->center;
    int newest = -1;
    EACH_NEAR(c, 0, x, y) {
        const Tile *t = &g->tiles[y][x];
        bool last_center = t->density == 1 && x == c->center.x && y == c->center.y;
        if (!in_city(g, city, x, y) || last_center || t->claimed <= newest) continue;
        newest = t->claimed;
        at = (Point){x, y};
    }
    city_shrink_at(g, city, at, ruins);
}

int city_content_limit(const Game *g, const City *c)
{
    return CONTENT_BASE + CONTENT_LINK * city_links_used(c) + (city_has(c, B_TEMPLE) ? CONTENT_TEMPLE : 0) +
           (city_has(c, B_WALLS) ? CONTENT_LANDMARK : 0) + (city_has(c, B_MONUMENT) ? CONTENT_LANDMARK : 0) +
           (wonder_here(g, c - g->cities, W_CATHEDRAL) ? CATHEDRAL_ROOM : 0);
}

int city_room(const Game *g, const City *c)
{
    int content = city_content_limit(g, c);
    return content > DRY_POPULATION && !city_has(c, B_AQUEDUCT) ? DRY_POPULATION : content;
}

CityLimit city_limit(const Game *g, const City *c)
{
    if (c->population >= DRY_POPULATION && !city_has(c, B_AQUEDUCT)) return LIMIT_WATER;
    return c->population >= city_content_limit(g, c) ? LIMIT_CONTENT : LIMIT_NONE;
}

void city_take_turn(Game *g, int city)
{
    City *c = &g->cities[city];
    int store = c->food_store + c->food, need = city_store_size(g, c);
    if (store < 0) {
        city_shrink(g, city, true);
        store = 0;
    } else if (store >= need) {
        bool grew = city_limit(g, c) == LIMIT_NONE && grow(g, city);
        store = grew ? store - need + (city_has(c, B_GRANARY) ? need * (GRANARY_KEEPS + building_more(g, c->owner, B_GRANARY)) / 100 : 0) : need;     // else stay full
        int most = city_store_size(g, c);
        if (store > most) store = most;
    }
    c->food_store = store;
}

int city_turns_to_grow(const Game *g, const City *c)
{
    int missing = city_store_size(g, c) - c->food_store;
    if (c->food <= 0) return -1;
    return missing <= 0 ? 0 : (missing + c->food - 1) / c->food;
}

// --- Making things ---

int city_item_cost(const Game *g, int city, int item)
{
    if (ITEM_IS_UNIT(item)) {
        int cost = unit_info(g, g->cities[city].owner, item - 1)->cost, good = unit_needs(item - 1);
        if (item == ITEM_UNIT(U_SETTLER) || item == ITEM_UNIT(U_WORKER)) return cost * (100 - player_trait(g, g->cities[city].owner, PIONEERING)) / 100;
        if (unit_is_soldier(item - 1)) cost = cost * (100 - player_trait(g, g->cities[city].owner, DISCIPLINED)) / 100;
        return good && player_holds(g, g->cities[city].owner, good) ? cost * (100 - GOODS_SAVE) / 100 : cost;
    }
    if (ITEM_IS_WONDER(item)) return WONDERS_OF_THE_WORLD[WONDER_OF(item)].cost;
    if (ITEM_IS_PART(item)) return SHIP[item - ITEM_PART(0)].cost * (100 - (wonder_holder(g, W_TELESCOPE) == g->cities[city].owner ? TELESCOPE_PERCENT : 0)) / 100;
    if (!ITEM_IS_BUILDING(item)) return 0;
    int cost = building_info(g, g->cities[city].owner, BUILDING_OF(item))->cost;
    return item == ITEM_BUILDING(B_FACTORY) && player_holds(g, g->cities[city].owner, GOOD_COAL) ? cost * (100 - GOODS_SAVE) / 100 : cost;
}

const char *item_name(const Game *g, int player, int item)
{
    if (ITEM_IS_UNIT(item)) return unit_info(g, player, item - 1)->name;
    if (ITEM_IS_WONDER(item)) return WONDERS_OF_THE_WORLD[WONDER_OF(item)].name;
    if (ITEM_IS_PART(item)) return SHIP[item - ITEM_PART(0)].name;
    return ITEM_IS_BUILDING(item) ? building_info(g, player, BUILDING_OF(item))->name : item == ITEM_WEALTH ? "Wealth" : "Nothing";
}

bool city_dock(const Game *g, int city, bool must_be_free, Point *out)
{
    const City *c = &g->cities[city];
    int best = 1000;
    EACH_NEAR(c, 1, x, y) {
        Point at = {x, y};
        int dx = x - c->center.x, dy = y - c->center.y, d = dx * dx + dy * dy;
        if (!g->tiles[y][x].sea || d >= best || (must_be_free && unit_soldier_at(g, at) >= 0)) continue;
        bool beside = false;
        for (int v = y - 1; v <= y + 1; v++)
            for (int u = x - 1; u <= x + 1; u++)
                beside |= map_inside(u, v) && g->tiles[v][u].density && g->tiles[v][u].city == city;
        if (!beside) continue;
        best = d;
        *out = at;
    }
    return best < 1000;
}

const char *city_lacks(const Game *g, int city, int item)
{
    const City *c = &g->cities[city];
    if (ITEM_IS_PART(item) && space_city(g, c->owner) < 0) return "a Launch Site";
    if (item == c->item) return NULL;                       // what has begun can be finished
    if (item == ITEM_BUILDING(B_LAB) && !city_has(c, B_UNIVERSITY)) return "a University";
    if (item == ITEM_BUILDING(B_EXCHANGE) && !city_has(c, B_BANK)) return "a Bank";
    if (item == ITEM_BUILDING(B_POWER) && !player_holds(g, c->owner, GOOD_COAL) && !player_holds(g, c->owner, GOOD_OIL)) return "coal or oil";
    return NULL;
}

bool city_can_make(const Game *g, int city, int item)
{
    const City *c = &g->cities[city];
    if (item == ITEM_UNIT(U_GREAT)) return false;
    if (ITEM_IS_UNIT(item)) {
        const UnitInfo *u = unit_info(g, c->owner, item - 1);
        // Old kinds drop off the list once something better replaces them.
        bool outdated = u->becomes != item - 1 && tech_known(g, c->owner, UNITS[u->becomes].tech);
        Point dock;
        return tech_known(g, c->owner, u->tech) && !outdated && (!unit_is_boat(item - 1) || city_dock(g, city, false, &dock)) && (item == c->item || units_room(g, c->owner));
    }
    if (item == ITEM_WEALTH) return true;
    if (ITEM_IS_WONDER(item)) return wonder_city(g, WONDER_OF(item)) < 0 && !wonder_in(g, city) && tech_known(g, c->owner, WONDERS_OF_THE_WORLD[WONDER_OF(item)].tech);
    if (ITEM_IS_PART(item)) return tech_known(g, c->owner, SHIP[item - ITEM_PART(0)].tech) && !space_has(g, c->owner, item - ITEM_PART(0)) && !city_lacks(g, city, item) && !space_made_elsewhere(g, city, item);
    if (item == ITEM_BUILDING(B_LAUNCH) && (space_city(g, c->owner) >= 0 || space_made_elsewhere(g, city, item))) return false;      // one is enough
    if (!ITEM_IS_BUILDING(item)) return false;
    return !city_has(c, BUILDING_OF(item)) && tech_known(g, c->owner, building_info(g, c->owner, BUILDING_OF(item))->tech) && !city_lacks(g, city, item);
}

int city_production(const Game *g, const City *c)
{
    int percent = 100 + (city_has(c, B_WORKSHOP) ? WORKSHOP_PERCENT : 0) + (city_has(c, B_FACTORY) ? FACTORY_PERCENT : 0) +
                  (city_has(c, B_POWER) ? POWER_PERCENT : 0) + player_trait(g, c->owner, INDUSTRIOUS) +
                  government_percent(g, c->owner, EFFECT_PRODUCTION) +
                  (wonder_holder(g, W_FOUNDRY) == c->owner ? FOUNDRY_PERCENT : 0) + (wonder_holder(g, W_DAM) == c->owner ? DAM_PERCENT : 0);
    int made = c->production * percent / 100;
    return made < 1 ? 1 : made;
}

int city_turns_to_make(const Game *g, int city, int item)
{
    const City *c = &g->cities[city];
    int missing = city_item_cost(g, city, item) - c->build_store, made = city_production(g, c);
    int turns = government_unrest_turns(g, c->owner) + (missing <= 0 ? 1 : (missing + made - 1) / made);
    return turns > 999 ? 999 : turns;                       // as good as never, and it fits on the screen
}

void city_set_item(Game *g, int city, int item)
{
    if (item == ITEM_NONE || city_can_make(g, city, item)) g->cities[city].item = item;
}

int city_buy_cost(const Game *g, int city)
{
    const City *c = &g->cities[city];
    int missing = city_item_cost(g, city, c->item) - c->build_store;
    if (c->item == ITEM_NONE || c->item == ITEM_WEALTH || ITEM_IS_PART(c->item) || missing <= 0) return 0;
    return BUY_FEE + missing * (ITEM_IS_WONDER(c->item) ? BUY_WONDER : BUY_GOLD);
}

bool city_buy(Game *g, int city)
{
    City *c = &g->cities[city];
    int cost = city_buy_cost(g, city);
    if (!cost || g->players[c->owner].gold < cost) return false;
    g->players[c->owner].gold -= cost;
    c->build_store = city_item_cost(g, city, c->item);
    return true;
}

// A free tile for a new unit: the center, or a street close to it.
static bool place_unit(const Game *g, const City *c, bool civilian, Point *out)
{
    int best = 1000;
    bool listed = units_indexed(g);
    if (!listed) units_index(g);
    EACH_NEAR(c, 1, x, y) {
        Point at = {x, y};
        const Tile *t = &g->tiles[y][x];
        if (!map_buildable(g, x, y) || (t->density && g->cities[t->city].owner != c->owner)) continue;
        int soldier = unit_soldier_at(g, at), other = unit_civilian_at(g, at);
        if (civilian ? other >= 0 || (soldier >= 0 && g->units[soldier].owner != c->owner)
                     : soldier >= 0 || (other >= 0 && g->units[other].owner != c->owner)) continue;
        int dx = x - c->center.x, dy = y - c->center.y, d = dx * dx + dy * dy + (t->density ? 0 : 20);
        if (d < best) { best = d; *out = at; }
    }
    if (!listed) units_index_end();
    return best < 1000;
}

bool city_send_out(Game *g, int city, int type)
{
    Point at;
    if (!place_unit(g, &g->cities[city], unit_is_civilian(type), &at)) return false;
    int unit = unit_add(g, type, g->cities[city].owner, at);
    if (unit >= 0 && type == U_CARAVAN) g->units[unit].home = 1 + city;
    return unit >= 0;
}

void city_produce(Game *g, int city)
{
    City *c = &g->cities[city];
    if (c->damage) c->damage = c->damage > 2 ? c->damage - 2 : 0;
    int cost = city_item_cost(g, city, c->item);
    if (ITEM_IS_WONDER(c->item) && !city_can_make(g, city, c->item)) {      // someone was faster
        event_add(g, (Event){.kind = EVENT_BEATEN, .who = c->owner, .other = NOBODY, .what = c->item, .extra = c->build_store > 255 ? 255 : c->build_store, .foe = city, .at = c->center});
        g->players[c->owner].gold += c->build_store;
        c->build_store = 0;
        c->item = ITEM_NONE;
        return;
    }
    if (c->item != ITEM_NONE && !city_can_make(g, city, c->item)) {
        // Something better has replaced it: carry on with that.
        int better = ITEM_IS_UNIT(c->item) ? ITEM_UNIT(UNITS[c->item - 1].becomes) : ITEM_NONE;
        c->item = better != ITEM_NONE && city_can_make(g, city, better) ? better : ITEM_NONE;
        cost = city_item_cost(g, city, c->item);
    }
    if (government_unrest(g, c->owner)) return;
    if (c->item == ITEM_WEALTH) {
        Player_State *p = &g->players[c->owner];
        p->gold += (city_production(g, c) * WEALTH_PERCENT + 99) / 100;
        return;
    }
    bool fresh = c->build_store < cost;                     // or it was ready before, and had to wait
    c->build_store += city_production(g, c);
    if (c->item == ITEM_NONE) {
        if (c->build_store > 20) c->build_store = 20;       // a little is kept for later
        return;
    }
    if (c->build_store < cost) return;
    int made = c->item;
    if (ITEM_IS_UNIT(made)) {
        int type = made - 1;
        Point at;
        bool wait = type == U_SETTLER && c->population < SETTLER_CITY_MIN;
        if (wait && fresh) event_add(g, (Event){.kind = EVENT_FEW, .who = c->owner, .other = NOBODY, .what = city, .at = c->center});
        if (unit_is_plane(type)) at = c->center, wait = air_count(g, at) >= CITY_PLANES;
        if (wait || !(unit_is_plane(type) || (unit_is_boat(type) ? city_dock(g, city, true, &at) : place_unit(g, c, unit_is_civilian(type), &at)))) { c->build_store = cost; return; }
        int unit = unit_add(g, type, c->owner, at);
        if (unit < 0) {
            c->build_store = cost;
            event_add(g, (Event){.kind = EVENT_FULL, .who = c->owner, .other = NOBODY, .what = city, .at = c->center});
            return;
        }
        if (type == U_CARAVAN) g->units[unit].home = 1 + city;
        g->units[unit].veteran = type > U_SCOUT && (city_has(c, B_BARRACKS) || wonder_holder(g, W_ACADEMY) == c->owner);
        if (type > U_SCOUT && city_has(c, B_BARRACKS)) g->units[unit].wins = building_more(g, c->owner, B_BARRACKS);
        if (type == U_SETTLER) for (int i = 0; i < SETTLER_PEOPLE; i++) city_shrink(g, city, false);
    } else if (ITEM_IS_WONDER(made)) wonder_place(g, WONDER_OF(made), city);
    else if (!ITEM_IS_PART(made)) city_add(c, BUILDING_OF(made));
    if (made == ITEM_BUILDING(B_LAUNCH)) space_built(g, c->owner, city);
    c->build_store -= cost;
    // What is left over goes into the next thing: a turn's work, or half of what this one cost. Without an end to it,
    // a city could pile up work for a wonder while it makes warriors.
    int made_a_turn = city_production(g, c), most = made_a_turn > cost / 2 ? made_a_turn : cost / 2;
    if (c->build_store > most) c->build_store = most;
    event_add(g, (Event){.kind = EVENT_BUILT, .who = c->owner, .other = city, .what = made, .at = c->center});
    if (ITEM_IS_PART(made)) space_add(g, c->owner, made - ITEM_PART(0));
    c->item = ITEM_NONE;
}
