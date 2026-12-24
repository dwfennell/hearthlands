#include "city.h"

#include <string.h>
#include "map.h"
#include "players.h"
#include "rules.h"
#include "units.h"

// The box around a city's built tiles, and some more on each side.
#define EACH_NEAR(c, more, x, y) \
    for (int y = at_least((c)->low.y - (more)); y <= at_most((c)->high.y + (more)); y++) \
        for (int x = at_least((c)->low.x - (more)); x <= at_most((c)->high.x + (more)); x++)
#define EACH_TILE(x, y) for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++)

static int at_least(int v) { return v < 0 ? 0 : v; }
static int at_most(int v) { return v >= MAP_SIZE ? MAP_SIZE - 1 : v; }

static const Point SIDES[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
static const Yield TERRAIN_YIELD[] = YIELD_TABLE, CENTER_YIELD = YIELD_CENTER, RIVER_YIELD = YIELD_RIVER;
static const Yield IMPROVED_YIELD[] = IMPROVE_TABLE;
// Set while workers are being handed out: how to walk the tiles each city may work.
static int16_t first_tile[MAX_CITIES], next_tile[MAP_SIZE * MAP_SIZE];
static uint8_t touching[MAX_CITIES];

bool city_has(const City *c, BuildingType b) { return c->buildings >> b & 1; }

int city_store_size(int population) { return STORE_BASE + population * STORE_PERCENT / 100; }

static bool in_city(const Game *g, int city, int x, int y)
{
    return map_inside(x, y) && g->tiles[y][x].density && g->tiles[y][x].city == city;
}

Yield tile_yield(const Tile *t)
{
    Yield y = TERRAIN_YIELD[t->terrain];
    if (t->river) {
        y.food += RIVER_YIELD.food;
        y.production += RIVER_YIELD.production;
        y.trade += RIVER_YIELD.trade;
    }
    if (t->improved) {
        y.food += IMPROVED_YIELD[t->terrain].food;
        y.production += IMPROVED_YIELD[t->terrain].production;
        y.trade += IMPROVED_YIELD[t->terrain].trade;
    }
    if (t->road) y.trade += ROAD_TRADE;
    return y;
}

// If the list is full the map is still right; only the animation is missed.
Yield improve_yield(const Tile *t) { return IMPROVED_YIELD[t->terrain]; }

void change_add(Game *g, ChangeKind kind, Point at, int city)
{
    if (g->change_count < MAX_CHANGES) g->changes[g->change_count++] = (Change){kind, at, city};
}

// --- Working the land ---

// For every open tile a citizen could work: the nearest city, older first.
static void find_owners(const Game *g, uint8_t owner[MAP_SIZE][MAP_SIZE])
{
    static uint8_t distance[MAP_SIZE][MAP_SIZE];
    memset(owner, NO_CITY, MAP_SIZE * MAP_SIZE);
    memset(distance, 0xFF, sizeof distance);
    EACH_TILE(x, y) {
        if (!g->tiles[y][x].density) continue;
        int city = g->tiles[y][x].city;
        for (int v = -FIELD_RANGE; v <= FIELD_RANGE; v++)
            for (int u = -FIELD_RANGE; u <= FIELD_RANGE; u++) {
                int tx = x + u, ty = y + v, d = u * u + v * v;
                if (!map_buildable(g, tx, ty) || g->tiles[ty][tx].density) continue;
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
    static Choice choices[MAP_SIZE * MAP_SIZE];
    City *c = &g->cities[city];
    int count = 0;
    for (int n = first_tile[city]; n >= 0; n = next_tile[n]) {
        int x = n % MAP_SIZE, y = n / MAP_SIZE;
        // Nobody farms under an enemy's nose.
        int soldier = g->player_count > 1 ? unit_soldier_at(g, (Point){x, y}) : -1;
        if (soldier >= 0 && at_war(g, c->owner, g->units[soldier].owner)) continue;
        int dx = x - c->center.x, dy = y - c->center.y;
        choices[count++] = (Choice){{x, y}, tile_yield(&g->tiles[y][x]), dx * dx + dy * dy};
    }

    int food = CENTER_YIELD.food - c->population, production = CENTER_YIELD.production;
    int trade = CENTER_YIELD.trade + TOUCHING_TRADE * touching[city];
    for (int citizen = 0; citizen < c->population && count > 0; citizen++) {
        int best = 0, best_score = -1;
        for (int i = 0; i < count; i++) {
            Yield y = choices[i].yield;
            int total = y.food + y.production + y.trade;
            int score = food < SURPLUS_WANTED ? y.food * 16 + total : total * 16 + y.food;
            if (score < best_score || (score == best_score && choices[i].distance >= choices[best].distance)) continue;
            best = i;
            best_score = score;
        }
        Tile *t = &g->tiles[choices[best].at.y][choices[best].at.x];
        t->worked = 1;
        t->city = city;
        food += choices[best].yield.food;
        production += choices[best].yield.production;
        trade += choices[best].yield.trade;
        choices[best] = choices[--count];
    }
    c->food = food;
    c->production = production;
    c->trade = trade;
}

void workers_prepare(Game *g)
{
    static uint8_t owner[MAP_SIZE][MAP_SIZE];
    EACH_TILE(x, y) {
        Tile *t = &g->tiles[y][x];
        if (t->density) continue;
        t->worked = 0;
        t->city = NO_CITY;
    }
    find_owners(g, owner);
    find_touching(g);
    memset(first_tile, 0xFF, sizeof first_tile);
    for (int n = MAP_SIZE * MAP_SIZE - 1; n >= 0; n--) {
        int city = owner[n / MAP_SIZE][n % MAP_SIZE];
        if (city == NO_CITY) continue;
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

static void build_up(Game *g, int city, Point at)
{
    Tile *t = &g->tiles[at.y][at.x];
    if (!t->density) {
        t->claimed = ++g->claims;
        t->city = city;
        t->worked = t->ruins = t->improved = t->work = 0;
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
}

// Nobody builds over settlers, diggers or strangers. Your own soldiers make room.
static bool in_the_way(const Game *g, int player, Point at)
{
    int soldier = unit_soldier_at(g, at);
    return unit_civilian_at(g, at) >= 0 || (soldier >= 0 && g->units[soldier].owner != player);
}

static bool pick_claim(Game *g, int city, Point *out)
{
    static const int8_t TERRAIN_SCORE[] = SCORE_TABLE;
    int best = -100;
    const City *c = &g->cities[city];
    EACH_NEAR(c, 1, x, y) {
        const Tile *t = &g->tiles[y][x];
        if (t->density || !map_buildable(g, x, y)) continue;
        int neighbors = 0;
        bool road = false;
        for (int d = 0; d < 4; d++) {
            int u = x + SIDES[d].x, v = y + SIDES[d].y;
            neighbors += in_city(g, city, u, v);
            road |= map_inside(u, v) && g->tiles[v][u].road;
        }
        if (!neighbors || in_the_way(g, c->owner, (Point){x, y})) continue;
        int score = TERRAIN_SCORE[t->terrain] + (t->river ? SCORE_RIVER : 0) + (road ? SCORE_ROAD : 0) +
                    neighbors + rng_next(&g->rng) % SCORE_JITTER;
        if (score > best) { best = score; *out = (Point){x, y}; }
    }
    return best > -100;
}

// The oldest tile that is closed in enough to build upward. A tile turns dense
// only among houses, so a city thins out toward its edge.
static bool pick_denser(const Game *g, int city, Point *out)
{
    int oldest = -1;
    EACH_NEAR(&g->cities[city], 0, x, y) {
        const Tile *t = &g->tiles[y][x];
        if (!in_city(g, city, x, y) || t->density >= DENSITY_MAX) continue;
        int closed = 0;
        for (int d = 0; d < 4; d++) {
            int u = x + SIDES[d].x, v = y + SIDES[d].y;
            closed += !map_buildable(g, u, v) || g->tiles[v][u].density >= t->density;
        }
        if (closed < ENCLOSED_SIDES || (oldest >= 0 && t->claimed > oldest)) continue;
        oldest = t->claimed;
        *out = (Point){x, y};
    }
    return oldest >= 0;
}

static bool grow(Game *g, int city)
{
    Point at;
    bool up_first = g->cities[city].growths % 3 == 2;
    bool found = up_first ? pick_denser(g, city, &at) || pick_claim(g, city, &at)
                          : pick_claim(g, city, &at) || pick_denser(g, city, &at);
    if (found) build_up(g, city, at);
    return found;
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

int city_content_limit(const City *c)
{
    int links = c->links < LINKS_MAX ? c->links : LINKS_MAX;
    return CONTENT_BASE + (c->trade > 0 ? c->trade : 0) + CONTENT_LINK * links + (city_has(c, B_TEMPLE) ? CONTENT_TEMPLE : 0) +
           (city_has(c, B_WALLS) ? CONTENT_LANDMARK : 0) + (city_has(c, B_MONUMENT) ? CONTENT_LANDMARK : 0);
}

CityLimit city_limit(const City *c)
{
    if (c->population >= DRY_POPULATION && !city_has(c, B_AQUEDUCT)) return LIMIT_WATER;
    return c->population >= city_content_limit(c) ? LIMIT_CONTENT : LIMIT_NONE;
}

void city_take_turn(Game *g, int city)
{
    City *c = &g->cities[city];
    int store = c->food_store + c->food, need = city_store_size(c->population);
    if (store < 0) {
        city_shrink(g, city, true);
        store = 0;
    } else if (store >= need) {
        bool grew = city_limit(c) == LIMIT_NONE && grow(g, city);
        store = grew ? store - need + (city_has(c, B_GRANARY) ? need * GRANARY_KEEPS / 100 : 0) : need;     // else stay full
        int most = city_store_size(c->population);
        if (store > most) store = most;
    }
    c->food_store = store;
}

int city_turns_to_grow(const City *c)
{
    int missing = city_store_size(c->population) - c->food_store;
    if (c->food <= 0) return -1;
    return missing <= 0 ? 0 : (missing + c->food - 1) / c->food;
}

// --- Making things ---

int item_cost(int item)
{
    if (ITEM_IS_UNIT(item)) return UNITS[item - 1].cost;
    return ITEM_IS_BUILDING(item) ? BUILDINGS[item - 32].cost : 0;
}

const char *item_name(int item)
{
    if (ITEM_IS_UNIT(item)) return UNITS[item - 1].name;
    return ITEM_IS_BUILDING(item) ? BUILDINGS[item - 32].name : item == ITEM_WEALTH ? "Wealth" : "Nothing";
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

bool city_can_make(const Game *g, int city, int item)
{
    const City *c = &g->cities[city];
    if (ITEM_IS_UNIT(item)) {
        const UnitInfo *u = &UNITS[item - 1];
        // Old kinds drop off the list once something better replaces them.
        bool outdated = u->becomes != item - 1 && tech_known(g, c->owner, UNITS[u->becomes].tech);
        Point dock;
        return tech_known(g, c->owner, u->tech) && !outdated && (!unit_is_boat(item - 1) || city_dock(g, city, false, &dock)) && (item == c->item || units_room(g, c->owner));
    }
    if (item == ITEM_WEALTH) return true;
    if (!ITEM_IS_BUILDING(item)) return false;
    return !city_has(c, item - 32) && tech_known(g, c->owner, BUILDINGS[item - 32].tech);
}

int city_production(const Game *g, const City *c)
{
    int percent = income_percent(g, c->owner) + (city_has(c, B_WORKSHOP) ? WORKSHOP_PERCENT : 0) + player_bonus(g, c->owner, BONUS_PRODUCTION);
    int made = c->production * percent / 100;
    return made < 1 ? 1 : made;
}

int city_turns_to_make(const Game *g, int city, int item)
{
    const City *c = &g->cities[city];
    int missing = item_cost(item) - c->build_store, made = city_production(g, c);
    return missing <= 0 ? 1 : (missing + made - 1) / made;
}

void city_set_item(Game *g, int city, int item)
{
    if (item == ITEM_NONE || city_can_make(g, city, item)) g->cities[city].item = item;
}

int city_buy_cost(const Game *g, int city)
{
    const City *c = &g->cities[city];
    int missing = item_cost(c->item) - c->build_store;
    if (c->item == ITEM_NONE || c->item == ITEM_WEALTH || c->item == ITEM_BUILDING(B_EXHIBITION) || missing <= 0) return 0;
    return BUY_FEE + missing * BUY_GOLD;
}

bool city_buy(Game *g, int city)
{
    City *c = &g->cities[city];
    int cost = city_buy_cost(g, city);
    if (!cost || g->players[c->owner].gold < cost) return false;
    g->players[c->owner].gold -= cost;
    c->build_store = item_cost(c->item);
    return true;
}

// A free tile for a new unit: the center, or a street close to it.
static bool place_unit(const Game *g, const City *c, bool civilian, Point *out)
{
    int best = 1000;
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
    return best < 1000;
}

void city_produce(Game *g, int city)
{
    City *c = &g->cities[city];
    if (c->damage) c->damage = c->damage > 2 ? c->damage - 2 : 0;
    int cost = item_cost(c->item);
    if (c->item != ITEM_NONE && !city_can_make(g, city, c->item)) {
        // Something better has replaced it: carry on with that.
        int better = ITEM_IS_UNIT(c->item) ? ITEM_UNIT(UNITS[c->item - 1].becomes) : ITEM_NONE;
        c->item = better != ITEM_NONE && city_can_make(g, city, better) ? better : ITEM_NONE;
        cost = item_cost(c->item);
    }
    if (c->item == ITEM_WEALTH) {
        Player_State *p = &g->players[c->owner];
        p->gold += (city_production(g, c) * WEALTH_PERCENT + 99) / 100;
        return;
    }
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
        if (wait || !(unit_is_boat(type) ? city_dock(g, city, true, &at) : place_unit(g, c, unit_is_civilian(type), &at))) { c->build_store = cost; return; }
        int unit = unit_add(g, type, c->owner, at);
        if (unit < 0) {
            c->build_store = cost;
            event_add(g, (Event){.kind = EVENT_FULL, .who = c->owner, .other = NOBODY, .what = city, .at = c->center});
            return;
        }
        g->units[unit].veteran = type > U_SCOUT && city_has(c, B_BARRACKS);
        if (type == U_SETTLER) for (int i = 0; i < SETTLER_PEOPLE; i++) city_shrink(g, city, false);
    } else {
        c->buildings |= 1 << (made - 32);
        c->item = ITEM_NONE;
    }
    c->build_store -= cost;
    if (c->build_store > cost / 2) c->build_store = cost / 2;
    event_add(g, (Event){.kind = EVENT_BUILT, .who = c->owner, .other = city, .what = made, .at = c->center});
    c->item = ITEM_NONE;
}
