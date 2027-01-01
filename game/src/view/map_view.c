#include "map_view.h"

#include <libdragon.h>
#include <math.h>
#include <string.h>
#include "../rules/city.h"
#include "../n64/colors.h"
#include "../n64/drawlist.h"
#include "../palette.h"
#include "borders.h"
#include "../rules/map.h"
#include "../rules/players.h"
#include "../rules/rules.h"
#include "../rules/space.h"
#include "../rules/units.h"

#define TILE_W 32
#define TILE_H 16
#define OBJECT_H 32
#define CENTER_X 160
#define CENTER_Y 120
#define PATH_PIECES 16
#define MAX_ROWS 40                                 // on screen
#define MAX_CELLS (MAX_ROWS * 13)
// The most there can be: ground, shore or river, road and its way over a corner, border, fog, mark, good and object on every tile, and every unit.
#define MAX_DRAWS (MAX_CELLS * 9 + MAX_UNITS + 48)
#define VARIANTS 4

enum {
    SPR_OCEAN,                                      // 4 steps of the waves
    SPR_GRASS = SPR_OCEAN + 4, SPR_PLAINS = SPR_GRASS + 2, SPR_FIELD = SPR_PLAINS + 2,
    SPR_COAST = SPR_FIELD + 2, SPR_FOREST_FLOOR, SPR_HILL_FLOOR, SPR_MOUNTAIN_FLOOR,
    SPR_SHORE,                                      // 16, by sides with land
    SPR_RIVER = SPR_SHORE + PATH_PIECES,            // 16, by connected sides
    SPR_ROAD = SPR_RIVER + PATH_PIECES,             // 16, by connected sides
    SPR_FOG_EDGE = SPR_ROAD + PATH_PIECES,          // 16, by sides nobody has seen
    SPR_RAIL = SPR_FOG_EDGE + PATH_PIECES,          // 16, by connected sides
    SPR_ROAD_ACROSS = SPR_RAIL + PATH_PIECES, SPR_ROAD_DOWN, SPR_RAIL_ACROSS, SPR_RAIL_DOWN,       // from corner to corner
    SPR_BORDER,                                     // 4 players x 16, by sides
    SPR_CURSOR = SPR_BORDER + MAX_PLAYERS * PATH_PIECES, SPR_CURSOR_HOLDING,
    SPR_MARK_WORKED, SPR_MARK_TO_DO, SPR_SHADE, SPR_PLUS = SPR_SHADE + 2, SPR_RISE,
    SPR_WORKED,                                     // 16, by sides where the worked land ends
    SPR_GROUND_END = SPR_WORKED + PATH_PIECES,
    SPR_SCAFFOLD = SPR_GROUND_END, SPR_RUINS, SPR_FARM, SPR_FISHERY, SPR_FORT, SPR_CASTLE, SPR_POST,
    SPR_FOREST, SPR_HILLS = SPR_FOREST + VARIANTS, SPR_MOUNTAIN = SPR_HILLS + VARIANTS,
    SPR_MINE = SPR_MOUNTAIN + 3, SPR_LUMBER = SPR_MINE + 2,
    SPR_GOOD = SPR_LUMBER + 2,                      // in front of what is built there
    SPR_WONDER = SPR_GOOD + GOODS - 1,
    SPR_LAUNCH = SPR_WONDER + WONDERS,              // empty, and with a ship on it
    SPR_BUILDING = SPR_LAUNCH + 2,                  // 4 ages x 4 players x 3 densities x 4 variants
    SPR_CAMP = SPR_BUILDING + AGES * MAX_PLAYERS * 12, SPR_VILLAGE,
    SPR_UNIT,                                       // each type x 5: raiders have a color too, in front of buildings
    SPR_OWN = SPR_UNIT + UNIT_TYPES * SEATS,        // the kind each people makes in its own way, in 4 colors
    SPR_SMOKE = SPR_OWN + PEOPLES * MAX_PLAYERS,    // 4 steps
    SPR_CLASH = SPR_SMOKE + 4,
    SPR_COUNT,
};
_Static_assert(TILE_W == PICTURE_W, "what drawlist.c is made for");
_Static_assert(MAX_DRAWS < 32767, "draws are linked by 16-bit numbers");

typedef struct { int16_t x, y, next; uint16_t sprite : 15, dim : 1; } Draw;      // next: with the same sprite

// Teams share their pictures: only the 16 colors differ.
static void *pixels[SPR_COUNT];
static uint16_t *colors[SPR_COUNT][2];              // [1]: the same colors, darker: out of sight
static Draw draws[MAX_DRAWS];
static int draw_count;

static sprite_t *load(const char *name)
{
    char path[48];
    snprintf(path, sizeof path, "rom:/%s.ci4.sprite", name);
    return sprite_load(path);
}

static uint16_t *darker(const uint16_t *from)
{
    uint16_t *to = malloc_uncached_aligned(8, 16 * sizeof *to);
    for (int i = 0; i < 16; i++) {
        int r = from[i] >> 11 & 31, g = from[i] >> 6 & 31, b = from[i] >> 1 & 31;
        to[i] = (r * 9 / 16) << 11 | (g * 9 / 16) << 6 | (b * 11 / 16) << 1 | (from[i] & 1);
    }
    return to;
}

// Most pictures share their colors with others (see make_sprites.py), so there are few palettes.
#define MAX_PALETTES 80
static struct { uint16_t *colors, *dim; } palettes[MAX_PALETTES];
static int palette_count;

static void prepare(int spr, sprite_t *sprite, int team)
{
    assertf(!pixels[spr], "two pictures want place %d", spr);
    uint16_t *mine = colors_for(sprite_get_palette(sprite), team);       // a copy, because drawlist.c needs it aligned
    int n = 0;
    while (n < palette_count && memcmp(palettes[n].colors, mine, 16 * sizeof *mine)) n++;
    if (n == palette_count) {
        assertf(n < MAX_PALETTES, "too many palettes");
        palettes[palette_count++] = (typeof(*palettes)){mine, darker(mine)};
    } else free_uncached(mine);
    pixels[spr] = sprite_get_pixels(sprite).buffer;
    colors[spr][0] = palettes[n].colors;
    colors[spr][1] = palettes[n].dim;
}

static void load_set(int spr, const char *name, int from, int to)
{
    char full[32];
    for (int i = from; i < to; i++) {
        snprintf(full, sizeof full, "%s%d", name, i);
        prepare(spr + i, load(full), 0);
    }
}

static void load_teams(int spr, int step, int teams, const char *name)
{
    sprite_t *sprite = load(name);
    for (int team = 0; team < teams; team++)
        prepare(spr + team * step, sprite, team);
}

void map_view_init(void)
{
    static const char *DENSITY[] = {"huts", "houses", "dense"};
    static const char *UNIT[UNIT_TYPES] = {"settler", "worker", "scout", "warrior", "archer", "spearman", "horseman",
        "swordsman", "catapult", "pikeman", "knight", "musketeer", "cannon", "cavalry", "galley", "war_galley", "frigate", "great", "galleon", "ironclad", "caravan", "rifleman", "tank", "artillery",
        "fighter", "bomber", "transport", "destroyer", "battleship", "carrier"};
    static const struct { uint16_t sprite; const char *name; } ONE[] = {
        {SPR_COAST, "coast"}, {SPR_FOREST_FLOOR, "forest"}, {SPR_HILL_FLOOR, "hills"}, {SPR_MOUNTAIN_FLOOR, "mountain"},
        {SPR_ROAD_ACROSS, "road_across"}, {SPR_ROAD_DOWN, "road_down"}, {SPR_RAIL_ACROSS, "rail_across"}, {SPR_RAIL_DOWN, "rail_down"}, {SPR_CURSOR, "cursor"}, {SPR_CURSOR_HOLDING, "cursor_holding"}, {SPR_MARK_WORKED, "mark_worked"}, {SPR_MARK_TO_DO, "mark_to_do"}, {SPR_SHADE, "shade0"}, {SPR_SHADE + 1, "shade1"}, {SPR_PLUS, "plus"}, {SPR_RISE, "rise"},
        {SPR_SCAFFOLD, "scaffold"}, {SPR_RUINS, "ruins"}, {SPR_FARM, "farm"}, {SPR_FISHERY, "fishery"}, {SPR_POST, "post"}, {SPR_FORT, "fort"}, {SPR_CASTLE, "castle"}, {SPR_CAMP, "camp"}, {SPR_VILLAGE, "village"}, {SPR_CLASH, "clash"}};
    static const struct { uint16_t sprite; uint8_t from, to; const char *name; } SET[] = {
        {SPR_OCEAN, 0, 4, "ocean"}, {SPR_GRASS, 0, 2, "grass"}, {SPR_PLAINS, 0, 2, "plains"}, {SPR_FIELD, 0, 2, "field"},
        {SPR_SHORE, 1, 16, "shore"}, {SPR_RIVER, 0, 16, "river"}, {SPR_ROAD, 0, 16, "road"}, {SPR_RAIL, 0, 16, "rail"}, {SPR_FOG_EDGE, 1, 16, "fog_edge"}, {SPR_WORKED, 1, 16, "worked"},
        {SPR_FOREST, 0, 4, "obj_forest"}, {SPR_HILLS, 0, 4, "obj_hills"}, {SPR_MOUNTAIN, 0, 3, "obj_mountain"},
        {SPR_MINE, 0, 2, "mine"}, {SPR_LUMBER, 0, 2, "lumber"}, {SPR_GOOD, 0, GOODS - 1, "good"}, {SPR_WONDER, 0, WONDERS, "wonder"}, {SPR_LAUNCH, 0, 2, "launch"}, {SPR_SMOKE, 0, 4, "smoke"}};
    for (unsigned i = 0; i < sizeof ONE / sizeof *ONE; i++) prepare(ONE[i].sprite, load(ONE[i].name), 0);
    for (unsigned i = 0; i < sizeof SET / sizeof *SET; i++) load_set(SET[i].sprite, SET[i].name, SET[i].from, SET[i].to);
    static const char *LOOK[AGES] = {"ancient_", "", "brick_", "modern_"};
    for (int i = 0; i < AGES * 12; i++) {
        char name[20];
        int age = i / 12, size = i % 12 / 4;
        snprintf(name, sizeof name, "%s%s%d", age || size ? LOOK[age] : "", DENSITY[size], i % 4);       // huts are the same in the first two
        load_teams(SPR_BUILDING + age * MAX_PLAYERS * 12 + i % 12, 12, MAX_PLAYERS, name);
    }
    for (int i = 1; i < PATH_PIECES; i++) {
        char name[16];
        snprintf(name, sizeof name, "border%d", i);
        load_teams(SPR_BORDER + i, PATH_PIECES, MAX_PLAYERS, name);
    }
    for (int i = 0; i < UNIT_TYPES; i++) load_teams(SPR_UNIT + i * SEATS, 1, SEATS, UNIT[i]);
    for (int i = 0; i < PEOPLES; i++) {
        char name[8];
        snprintf(name, sizeof name, "own%d", i);
        load_teams(SPR_OWN + i * MAX_PLAYERS, 1, MAX_PLAYERS, name);
    }
}

static inline int unit_sprite(const Game *g, int type, int owner)
{
    const OwnUnit *own = own_unit(g, owner);
    return own && own->type == type ? SPR_OWN + (int)(own - OWN_UNIT) * MAX_PLAYERS + owner : SPR_UNIT + type * SEATS + owner;
}

// --- Drawing picture by picture ---
// Only for sprites that do not overlap each other, or that may in this order.

static int16_t first[SPR_COUNT][2];                 // 1 + the first draw of each sprite, bright and dim
static uint16_t used[SPR_COUNT];
static int used_count;

static inline void queue(int n)
{
    Draw *d = &draws[n];
    if (!first[d->sprite][0] && !first[d->sprite][1]) used[used_count++] = d->sprite;
    d->next = first[d->sprite][d->dim];
    first[d->sprite][d->dim] = n + 1;
}

static inline int note(int sprite, int x, int y, bool dim)
{
    assertf(draw_count < MAX_DRAWS, "too many sprites on screen");
    draws[draw_count] = (Draw){x, y, 0, sprite, dim};
    return draw_count++;
}

static inline void add(int sprite, int x, int y, bool dim) { queue(note(sprite, x, y, dim)); }

static void flush(void)
{
    for (int n = 1; n < used_count; n++) {          // in sprite order
        uint16_t spr = used[n];
        int at = n;
        for (; at > 0 && used[at - 1] > spr; at--) used[at] = used[at - 1];
        used[at] = spr;
    }
    for (int n = 0; n < used_count; n++) {
        int spr = used[n], height = spr < SPR_GROUND_END ? TILE_H : OBJECT_H;
        for (int dim = 0; dim < 2; dim++) {
            for (int i = first[spr][dim]; i; i = draws[i - 1].next) {
                const Draw *d = &draws[i - 1];
                drawlist_add(pixels[spr], colors[spr][dim], height, d->x, d->y);
            }
            first[spr][dim] = 0;
        }
    }
    used_count = 0;
}

static const Tile *tile_at(const Game *g, int x, int y)
{
    static const Tile OUTSIDE = {.terrain = T_OCEAN, .city = NO_CITY};      // never seen, so fog
    return map_inside(x, y) ? &g->tiles[y][x] : &OUTSIDE;
}

static uint8_t eye = 1;                 // the bit in a tile of whoever is looking

static bool river_joins(const Tile *t) { return t->river || t->terrain == T_OCEAN; }
static bool road_joins(const Tile *t) { return t->road || t->density; }
static bool is_river(const Tile *t) { return t->river; }

// Side order matches SIDES in make_sprites.py: +x, -x, +y, -y.
static int path_mask(const Game *g, int x, int y, bool (*joins)(const Tile *))
{
    return joins(tile_at(g, x + 1, y)) | joins(tile_at(g, x - 1, y)) << 1 |
           joins(tile_at(g, x, y + 1)) << 2 | joins(tile_at(g, x, y - 1)) << 3;
}

// A road goes on to the next road or house. Where it would end beside a river it reaches the
// water, but one that only runs along a river does not.
static int road_mask(const Game *g, int x, int y)
{
    int mask = path_mask(g, x, y, road_joins);
    if (mask & (mask - 1)) return mask;
    int water = path_mask(g, x, y, is_river) & ~mask, across = (mask & 5) << 1 | (mask & 10) >> 1;
    return mask | (water & across ? across : water & -water);
}

// Roads also join where tiles only meet at a corner. That shows unless they already do so
// over a tile beside both.
static bool road_over_corner(const Game *g, int x, int y, int down)
{
    const Tile *a = tile_at(g, x, y), *b = tile_at(g, x + 1, y + down);
    return road_joins(a) && road_joins(b) && !(a->density && b->density) && (b->seen & eye) && !road_joins(tile_at(g, x + 1, y)) && !road_joins(tile_at(g, x, y + down));
}

static bool tracks_over_corner(const Game *g, int x, int y, int down)
{
    const Tile *a = tile_at(g, x, y), *b = tile_at(g, x + 1, y + down);
    return (a->rail || a->density) && (b->rail || b->density);
}

// The land never changes shape, so where the water meets it is worked out once.
static uint8_t shores[MAP_MAX][MAP_MAX];

static bool is_land(const Tile *t) { return t->terrain != T_OCEAN; }

void map_view_new_map(const Game *g)
{
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) shores[y][x] = is_land(&g->tiles[y][x]) ? 0 : path_mask(g, x, y, is_land);
    borders_all(g);
}

// So that neighbors rarely look the same.
static inline int variant(int x, int y) { return (x * 7 + y * 13 + (x * y >> 2)) & 3; }

static inline int ground_sprite(const Tile *t, int x, int y, int waves)
{
    static const uint8_t FLOOR[] = {[T_COAST] = SPR_COAST, [T_FOREST] = SPR_FOREST_FLOOR, [T_HILLS] = SPR_HILL_FLOOR, [T_MOUNTAIN] = SPR_MOUNTAIN_FLOOR};
    switch (t->terrain) {
    case T_OCEAN: return SPR_OCEAN + ((x * 5 + y * 3 + waves) & 3);
    case T_GRASS: return (t->improved && !t->post ? SPR_FIELD : SPR_GRASS) + (variant(x, y) & 1);
    case T_PLAINS: return (t->improved && !t->post ? SPR_FIELD : SPR_PLAINS) + (variant(x, y) & 1);
    }
    return FLOOR[t->terrain];
}

static struct { Point at; uint16_t sprite; } wonders[WONDERS + MAX_PLAYERS];      // the ones that stand, and launch sites, for this picture
static int wonder_count;
static uint8_t looks[MAX_PLAYERS];                  // the age of each people's houses, for this picture

static inline int object_sprite(const Game *g, const Tile *t, int x, int y, const BuildAnims *anims)
{
    for (int i = 0; anims && i < anims->count; i++) {
        const BuildAnim *a = &anims->list[i];
        if (a->at.x == x && a->at.y == y && a->progress < 0.5f) return SPR_SCAFFOLD;
    }
    if (t->density) for (int i = 0; i < wonder_count; i++) if (wonders[i].at.x == x && wonders[i].at.y == y) return wonders[i].sprite;
    if (t->density) return SPR_BUILDING + (looks[g->cities[t->city].owner % MAX_PLAYERS] * MAX_PLAYERS + g->cities[t->city].owner) * 12 + (t->density - 1) * 4 + variant(x, y);
    if (t->fort) return t->castle ? SPR_CASTLE : SPR_FORT;
    if (t->camp) return SPR_CAMP;
    if (t->hut) return SPR_VILLAGE;
    if (t->ruins) return SPR_RUINS;
    if (t->post) return SPR_POST;
    if (t->improved) {
        static const uint8_t WORKS[] = {[T_COAST] = SPR_FISHERY, [T_GRASS] = SPR_FARM, [T_PLAINS] = SPR_FARM,
                                        [T_FOREST] = SPR_LUMBER, [T_HILLS] = SPR_MINE, [T_MOUNTAIN] = SPR_MINE};
        return WORKS[t->terrain] + (t->terrain >= T_FOREST ? variant(x, y) & 1 : 0);
    }
    if (t->river || t->road) return -1;
    if (t->terrain == T_FOREST) return SPR_FOREST + variant(x, y);
    if (t->terrain == T_HILLS) return SPR_HILLS + variant(x, y);
    if (t->terrain == T_MOUNTAIN) return SPR_MOUNTAIN + variant(x, y) % 3;
    return -1;
}

// Rows run back to front (row = x + y); columns run left to right (col = x - y).
#define EACH_COLUMN(row, x, y) \
    for (int col = col0 + ((row ^ col0) & 1), x, y; \
         x = (row + col) / 2, y = (row - col) / 2, col <= col1; col += 2)
#define SCREEN_X (origin_x + col * (TILE_W / 2))
#define SCREEN_Y (origin_y + row * (TILE_H / 2))

static void place(Camera cam, float x, float y, int *left, int *top)
{
    *left = CENTER_X - TILE_W / 2 + (int)lroundf((x - y - cam.x + cam.y) * (TILE_W / 2));
    *top = CENTER_Y - TILE_H / 2 + (int)lroundf((x + y - cam.x - cam.y) * (TILE_H / 2));
}

void map_view_place(Camera cam, float x, float y, int *left, int *top)
{
    place(cam, x, y, left, top);
    if (cam.close) *left = *left * 2 - CENTER_X, *top = *top * 2 - CENTER_Y;
}

// Everything here is placed as if nothing were bigger. Up close the pictures and these boxes
// grow away from the middle of the screen, and only the land around it is looked at.
static bool twice;

static void fill(int x0, int y0, int x1, int y1)
{
    if (twice) x0 = x0 * 2 - CENTER_X, x1 = x1 * 2 - CENTER_X, y0 = y0 * 2 - CENTER_Y, y1 = y1 * 2 - CENTER_Y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 320) x1 = 320;
    if (y1 > 240) y1 = 240;
    if (x0 < x1 && y0 < y1) rdpq_fill_rectangle(x0, y0, x1, y1);
}

typedef struct { int16_t x, y, unit, next; } Standing;
static Standing standing[MAX_UNITS];
static int16_t in_row[MAX_ROWS];                    // 1 + the first of the units in each row
static int standing_count;

// The units in the picture. Two on one tile stand side by side.
#define PLANE_THERE 0x80
static void find_units(const MapPicture *p, int row0, int row1)
{
    static uint8_t crowd[MAP_MAX][MAP_MAX];
    const Game *g = p->game;
    memset(crowd, 0, sizeof crowd);
    memset(in_row, 0, sizeof in_row);
    standing_count = 0;
    if (p->planning) return;                // they would hide the city's land
    for (int i = 0; i < g->unit_count; i++) if (g->units[i].active && !unit_aboard(g, i) && !unit_is_plane(g->units[i].type)) crowd[g->units[i].at.y][g->units[i].at.x]++;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        bool plane = unit_is_plane(u->type), chosen = i == p->selected;
        if (!u->active || (unit_aboard(g, i) && !(plane && chosen)) || (u->owner != g->now && !(g->tiles[u->at.y][u->at.x].visible & eye))) continue;
        float across = p->motion->x[i] - p->motion->y[i] - p->cam.x + p->cam.y, down = p->motion->x[i] + p->motion->y[i];
        if (across < -12 || across > 12 || down < row0 - 1 || down > row1 + 1) continue;
        int x, y, row = (int)ceilf(down - 0.01f);
        place(p->cam, p->motion->x[i], p->motion->y[i], &x, &y);
        if (row < row0 || row > row1 || x < -TILE_W || x > 320) continue;
        uint8_t *here = &crowd[u->at.y][u->at.x];
        if (plane) {                            // one stands for all that are there
            bool other = p->selected >= 0 && !chosen && unit_is_plane(g->units[p->selected].type) && g->units[p->selected].at.x == u->at.x && g->units[p->selected].at.y == u->at.y;
            if (*here & PLANE_THERE || other) continue;
            *here |= PLANE_THERE;
            x -= 9, y -= 5;
        }
        else if ((*here & ~PLANE_THERE) > 1) x += unit_is_civilian(u->type) ? -7 : 7;
        if (i == p->selected && fmodf(p->motion->time, 0.6f) < 0.3f) y--;       // ready to go
        standing[standing_count] = (Standing){x, y - (OBJECT_H - TILE_H), i, in_row[row - row0]};
        in_row[row - row0] = ++standing_count;
    }
}

static void draw_bar(int x, int y, int left)
{
    rdpq_set_fill_color(RGBA32(20, 18, 16, 255));
    fill(x - 1, y - 1, x + HEALTH + 1, y + 2);
    if (left <= 0) return;
    rdpq_set_fill_color(left > 6 ? RGBA32(110, 200, 80, 255) : left > 3 ? RGBA32(240, 190, 60, 255) : RGBA32(226, 72, 50, 255));
    fill(x, y, x + left, y + 1);
}

// One chevron for veterans, two for the elite.
static void draw_rank(int x, int y, Rank rank)
{
    rdpq_set_fill_color(RGBA32(20, 18, 16, 255));
    int peak = y - rank * 3;                        // cut to the shape of the chevron, to hide less
    fill(x + 1, peak, x + 4, peak + 1);
    fill(x, peak + 1, x + 5, peak + 2);
    fill(x - 1, peak + 2, x + 6, y + 2);
    rdpq_set_fill_color(RGBA32(PAL_CURSOR >> 16 & 255, PAL_CURSOR >> 8 & 255, PAL_CURSOR & 255, 255));
    for (int i = 0; i < (int)rank; i++) {
        int top = y - 1 - i * 3;
        fill(x + 2, top - 1, x + 3, top);
        fill(x + 1, top, x + 4, top + 1);
        fill(x, top + 1, x + 1, top + 2);
        fill(x + 4, top + 1, x + 5, top + 2);
    }
}

// The banner of a squad.
static void draw_banner(int x, int y, int owner)
{
    static const uint32_t CLOTH[SEATS] = {PAL_TEAM0, PAL_TEAM1, PAL_TEAM2, PAL_TEAM3, PAL_STONE_DK};
    rdpq_set_fill_color(RGBA32(20, 18, 16, 255));
    fill(x - 1, y - 1, x + 9, y + 7);
    fill(x + 6, y + 7, x + 9, y + 17);
    rdpq_set_fill_color(RGBA32(CLOTH[owner] >> 16 & 255, CLOTH[owner] >> 8 & 255, CLOTH[owner] & 255, 255));
    fill(x, y, x + 7, y + 6);
    rdpq_set_fill_color(RGBA32(PAL_CURSOR >> 16 & 255, PAL_CURSOR >> 8 & 255, PAL_CURSOR & 255, 255));
    fill(x + 7, y, x + 8, y + 16);
    for (int i = 0; i < SQUAD; i++) fill(x + 1 + i * 2, y + 2, x + 2 + i * 2, y + 4);       // one mark for each of them
}

static void draw_health(const MapPicture *p)
{
    rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
    for (int i = 0; i < standing_count; i++) {
        const Unit *u = &p->game->units[standing[i].unit];
        if (u->damage) draw_bar(standing[i].x + 11, standing[i].y + 4, HEALTH - u->damage);
        if (u->squad) draw_banner(standing[i].x, standing[i].y + 5, u->owner);
        Rank rank = unit_rank(u);
        if (rank && !unit_is_civilian(u->type)) draw_rank(standing[i].x + 3, standing[i].y + 27, rank);
        int aboard = u->owner == p->game->now && unit_is_boat(u->type) ? unit_cargo_count(p->game, standing[i].unit) : 0;
        for (int n = 0; n < aboard; n++) {          // a mark for each passenger
            int x = standing[i].x + 16 - aboard * 2 + n * 4, y = standing[i].y + 29;
            rdpq_set_fill_color(RGBA32(20, 18, 16, 255));
            fill(x - 1, y - 1, x + 3, y + 3);
            rdpq_set_fill_color(RGBA32(255, 243, 176, 255));
            fill(x, y, x + 2, y + 2);
        }
    }
}

static void draw_pointer(int x, int y, uint32_t color)
{
    if (x < 0 || x > 320 - TILE_W || y < 0 || y > 230) return;
    rdpq_set_fill_color(RGBA32(33, 29, 26, 255));
    for (int i = 0; i < 8; i++) fill(x + 8 + i, y - 3 + i, x + 24 - i, y + i);
    rdpq_set_fill_color(RGBA32(color >> 16 & 255, color >> 8 & 255, color & 255, 255));
    for (int i = 0; i < 7; i++) fill(x + 9 + i, y - 2 + i, x + 23 - i, y - 1 + i);
    rdpq_set_fill_color(RGBA32(255, 250, 230, 255));
    for (int i = 0; i < 3; i++) fill(x + 13 + i, y - 1 + i, x + 19 - i, y + i);
}

static void draw_dot(int x, int y, int r, uint32_t color)
{
    if (x < r || x > 320 - r || y < r || y > 240 - r) return;
    rdpq_set_fill_color(RGBA32(color >> 16 & 255, color >> 8 & 255, color & 255, 255));
    fill(x - r, y - r + 1, x + r, y + r - 1);
    fill(x - r + 1, y - r, x + r - 1, y + r);
}

// The way that A would go: dots from the unit from place to place, gray where it only gets next
// turn, and a pointer over the last.
static void draw_aim(const MapPicture *p, int bob)
{
    static const uint32_t COLORS[] = {[LOOK_GO] = PAL_MARK, [LOOK_ATTACK] = PAL_BANNER, [LOOK_CANNOT] = PAL_STONE};
    uint32_t color = COLORS[p->aim_look];
    Point from = p->game->units[p->selected].at;
    int x0, y0, x1 = 0, y1 = 0;
    place(p->cam, from.x, from.y, &x0, &y0);
    for (int n = 0; n < p->way_count; n++, x0 = x1, y0 = y1) {
        place(p->cam, p->way[n].x, p->way[n].y, &x1, &y1);
        uint32_t dots = n == p->way_count - 1 && p->aim_look != LOOK_GO ? color : n < p->way_today ? PAL_MARK : PAL_STONE;
        int steps = abs(p->way[n].x - from.x) > abs(p->way[n].y - from.y) ? abs(p->way[n].x - from.x) : abs(p->way[n].y - from.y);
        int parts = p->way_count == 1 && steps > 1 ? steps * 3 : 5;         // a plane goes all the way at once
        for (int i = n ? 1 : 2; i < parts; i++) {
            int x = x0 + 16 + (x1 - x0) * i / parts, y = y0 + 8 + (y1 - y0) * i / parts;
            draw_dot(x, y, 3, PAL_INK);
            draw_dot(x, y, 2, dots);
        }
    }
    bool tall = tile_at(p->game, p->aim.x, p->aim.y)->density || unit_at(p->game, p->aim) >= 0;
    draw_pointer(x1, y1 + bob + (tall ? 0 : 14), color);
}

// The cursor on the ground is easily covered, so an arrow hovers above what it is on.
static void draw_arrow(const MapPicture *p)
{
    int x, y, bob = fmodf(p->motion->time, 0.8f) < 0.4f ? -25 : -23;
    if (p->planning) {
        Point spot = city_spot(&p->game->cities[p->planning - 1]);
        if (!city_can_build_at(p->game, p->planning - 1, spot)) return;
        place(p->cam, spot.x, spot.y, &x, &y);
        draw_pointer(x, y + bob + (tile_at(p->game, spot.x, spot.y)->density ? 0 : 12), PAL_MARK);
        return;
    }
    if (p->aim_look && p->selected >= 0) { draw_aim(p, bob); return; }
    const Tile *t = tile_at(p->game, p->cursor.x, p->cursor.y);
    if (p->hide_cursor || (p->selected < 0 && !t->density && unit_at(p->game, p->cursor) < 0)) return;
    place(p->cam, p->cursor.x, p->cursor.y, &x, &y);
    for (int i = 0; i < standing_count; i++) if (standing[i].unit == p->selected) x = standing[i].x;
    draw_pointer(x, y + bob, p->selected >= 0 ? PAL_MARK : PAL_STONE_DK);
}

// The marked land in the picture, found once and drawn in several passes.
static struct { Point at; int16_t x, y; uint8_t mark, gives[3]; } marked[MAX_CELLS];        // gives: food, production, trade
static int marked_count;

static void find_marked(const MapPicture *p, int row0, int row1, int col0, int col1, int origin_x, int origin_y)
{
    marked_count = 0;
    if (p->land.mode == LAND_PLAIN) return;
    for (int row = row0; row <= row1; row++)
        EACH_COLUMN(row, x, y) {
            LandMark mark = map_inside(x, y) ? land_mark(p->game, p->land, x, y) : MARK_NONE;
            if (!mark) continue;
            Yield gives = land_dots(p->game, p->land, (Point){x, y});
            marked[marked_count].at = (Point){x, y};
            marked[marked_count].mark = mark;
            marked[marked_count].gives[0] = gives.food, marked[marked_count].gives[1] = gives.production, marked[marked_count].gives[2] = gives.trade;
            marked[marked_count].x = SCREEN_X;
            marked[marked_count++].y = SCREEN_Y;
        }
}

// Dots on marked land: green food, orange production, yellow trade.
static void draw_yields(const MapPicture *p)
{
    if (!marked_count) return;
    static const uint32_t COLORS[] = {PAL_FOOD, PAL_PRODUCTION, PAL_TRADE};
    const int step = 4;
    rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
    for (int ink = 1; ink >= 0; ink--) {
        for (int kind = 0; kind < 3; kind++) {
            uint32_t c = ink ? PAL_INK : COLORS[kind];
            rdpq_set_fill_color(RGBA32(c >> 16 & 255, c >> 8 & 255, c & 255, 255));
            for (int m = 0; m < marked_count; m++) {
                // Where there are many, the dots are small, each with only a shadow.
                bool small = marked[m].mark == MARK_WORKED || marked[m].mark == MARK_GIVES_FAR;
                const uint8_t *amounts = marked[m].gives;
                int size = small ? 2 : 3, all = amounts[0] + amounts[1] + amounts[2];
                int left = marked[m].x + 16 - all * step / 2, top = marked[m].y + (small ? 8 : 7);
                for (int k = 0; k < kind; k++) left += amounts[k] * step;
                if (!amounts[kind] || left < 1 || left + amounts[kind] * step > 319 || top < 1 || top > 235) continue;
                if (ink && !small) { fill(left - 1, top - 1, left + amounts[kind] * step, top + 4); continue; }
                for (int i = 0, d = ink; i < amounts[kind]; i++)
                    fill(left + i * step + d, top + d, left + i * step + d + size, top + d + size);
            }
        }
    }
}

// Looks closer only near the city, for speed.
static inline bool reached(const Game *g, int city, int x, int y)
{
    const City *c = &g->cities[city];
    return x >= c->low.x - FIELD_RANGE && x <= c->high.x + FIELD_RANGE && y >= c->low.y - FIELD_RANGE && y <= c->high.y + FIELD_RANGE && city_reaching(g, x, y) == city;
}

static bool works(const MapPicture *p, int x, int y) { return map_inside(x, y) && land_mark(p->game, p->land, x, y); }

// The land a city works, over any trees and hills. On its own screen the land out of
// its reach is dimmed, and marks show where the next houses go and where else they could.
static void draw_city_land(const MapPicture *p, int row0, int row1, int col0, int col1, int origin_x, int origin_y)
{
    const Game *g = p->game;
    int city = p->land.city;
    Point spot = city_spot(&g->cities[city]);
    int shade = SPR_SHADE + ((origin_x + origin_y) & 1);        // its dots stay put on the screen when the land moves, or they would flicker
    static struct { int16_t sprite, x, y; } later[MAX_CELLS];
    int count = 0, next = -1;
    // The shade goes down first, then the outlines, and the marks for houses on top.
    for (int row = row0; row <= row1 && p->planning; row++)
        EACH_COLUMN(row, x, y) {
            if (!map_inside(x, y) || !(g->tiles[y][x].seen & eye)) continue;
            const Tile *t = &g->tiles[y][x];
            if (city_can_build_at(g, city, (Point){x, y})) {
                bool chosen = x == spot.x && y == spot.y;
                if (chosen) next = count;
                later[count].sprite = chosen ? SPR_MARK_TO_DO : t->density ? SPR_RISE : SPR_PLUS;
                later[count].x = SCREEN_X;
                later[count++].y = SCREEN_Y - (t->density && !chosen ? 4 : 0);      // up on the roofs, but clear of the dots behind
            } else if (!land_mark(g, p->land, x, y) && !(t->density && t->city == city) && !reached(g, city, x, y)) add(shade, SCREEN_X, SCREEN_Y, false);
        }
    flush();
    for (int i = 0; i < marked_count; i++) {
        int x = marked[i].at.x, y = marked[i].at.y;
        int ends = 15 ^ (works(p, x + 1, y) | works(p, x - 1, y) << 1 | works(p, x, y + 1) << 2 | works(p, x, y - 1) << 3);
        if (ends && (g->tiles[y][x].seen & eye)) add(SPR_WORKED + ends, marked[i].x, marked[i].y, false);
    }
    flush();
    for (int i = 0; i < count; i++) if (i != next) add(later[i].sprite, later[i].x, later[i].y, false);
    flush();
    if (next >= 0) add(later[next].sprite, later[next].x, later[next].y, false);
    flush();
}

void map_view_draw(const MapPicture *p)
{
    const Game *g = p->game;
    eye = 1 << g->now;
    twice = p->cam.close;
    int edge_x = twice ? CENTER_X / 2 : 0, edge_y = twice ? CENTER_Y / 2 : 0;           // how much of each side is out of the picture
    int origin_x, origin_y;                         // of tile (0, 0)
    place(p->cam, 0, 0, &origin_x, &origin_y);

    // Objects reach 16 px above their tile, so start and end a little off screen.
    int row0 = (int)floorf((float)(edge_y - TILE_H - origin_y) / (TILE_H / 2));
    int row1 = (int)ceilf((float)(240 - edge_y + OBJECT_H - TILE_H - origin_y) / (TILE_H / 2));
    int col0 = (int)floorf((float)(edge_x - TILE_W - origin_x) / (TILE_W / 2));
    int col1 = (int)ceilf((float)(320 - edge_x - origin_x) / (TILE_W / 2));

    assert(row1 - row0 < MAX_ROWS && col1 - col0 < 26);

    // Nothing is drawn on land nobody has seen, so its color goes down first.
    rdpq_set_mode_fill(RGBA32(PAL_FOG >> 16 & 255, PAL_FOG >> 8 & 255, PAL_FOG & 255, 255));
    rdpq_fill_rectangle(0, 0, 320, 240);
    if (twice) {
        rdpq_set_mode_standard();
        rdpq_mode_combiner(RDPQ_COMBINER_TEX);
        rdpq_mode_alphacompare(1);
    } else rdpq_set_mode_copy(true);
    rdpq_mode_tlut(TLUT_RGBA16);

    // Each tile is looked at once. Its ground is queued: tiles never overlap, so they
    // can be grouped freely. What stands on it is noted, to be drawn row by row.
    wonder_count = 0;
    for (int w = 0; w < WONDERS; w++) if (wonder_spot(g, w, &wonders[wonder_count].at)) wonders[wonder_count++].sprite = SPR_WONDER + w;
    for (int o = 0; o < g->player_count; o++) looks[o] = tech_age(g, o);
    for (int o = 0; o < g->player_count; o++) {
        int city = space_city(g, o);
        if (city >= 0) wonders[wonder_count].at = space_spot(g, city), wonders[wonder_count++].sprite = SPR_LAUNCH + (space_count(g, o) && !space_flying(g, o));
    }
    if (!p->no_borders) borders_some(g);
    static int16_t objects[MAX_ROWS + 1];           // where each row's start
    static struct { int16_t x, y; } chimneys[24];
    int waves = (int)(p->motion->time * 1.6f), chimney_count = 0;
    static int16_t noted[MAX_CELLS * 2];
    int noted_count = 0;
    draw_count = 0;
    for (int row = row0; row <= row1; row++) {
        objects[row - row0] = noted_count;
        if (row < 0 || row > 2 * (map_size - 1)) continue;
        int from = col0, to = col1;                 // only what is on the map
        if (from < -row) from = -row;
        if (from < row - 2 * (map_size - 1)) from = row - 2 * (map_size - 1);
        if (to > row) to = row;
        if (to > 2 * (map_size - 1) - row) to = 2 * (map_size - 1) - row;
        from += (row ^ from) & 1;
        const Tile *t = &g->tiles[(row - from) / 2][(row + from) / 2];
        int sy = SCREEN_Y;
        for (int col = from; col <= to; col += 2, t += 1 - MAP_MAX) {
            if (!(t->seen & eye)) continue;
            int x = (row + col) >> 1, y = (row - col) >> 1, sx = SCREEN_X;
            bool dim = !(t->visible & eye);
            add(ground_sprite(t, x, y, waves), sx, sy, dim);
            if (shores[y][x]) add(SPR_SHORE + shores[y][x], sx, sy, dim);
            if (t->river) add(SPR_RIVER + path_mask(g, x, y, river_joins), sx, sy, dim);
            if (t->road && !t->density) add((t->rail ? SPR_RAIL : SPR_ROAD) + road_mask(g, x, y), sx, sy, dim);
            if (road_joins(t)) {
                if (road_over_corner(g, x, y, 1)) add(tracks_over_corner(g, x, y, 1) ? SPR_RAIL_DOWN : SPR_ROAD_DOWN, sx, sy + TILE_H / 2, dim);
                if (road_over_corner(g, x, y, -1)) add(tracks_over_corner(g, x, y, -1) ? SPR_RAIL_ACROSS : SPR_ROAD_ACROSS, sx + TILE_W / 2, sy, dim);
            }
            if (!p->no_borders && border_at(x, y)) add(SPR_BORDER + border_owner(x, y) * PATH_PIECES + border_at(x, y), sx, sy, dim);
            int hidden = (x == map_size - 1 || !(t[1].seen & eye)) | (x == 0 || !(t[-1].seen & eye)) << 1 |
                         (y == map_size - 1 || !(t[MAP_MAX].seen & eye)) << 2 | (y == 0 || !(t[-MAP_MAX].seen & eye)) << 3;
            if (hidden) add(SPR_FOG_EDGE + hidden, sx, sy, false);
            int spr = object_sprite(g, t, x, y, p->anims);
            if (spr >= 0) noted[noted_count++] = note(spr, sx, sy - (OBJECT_H - TILE_H), dim);
            int good = t->density ? GOOD_NONE : good_seen(g, g->now, t);
            if (good) noted[noted_count++] = note(SPR_GOOD + good - 1, sx, sy - (OBJECT_H - TILE_H), dim);
            if (t->density == DENSITY_MAX && !dim && variant(x, y) == 1 && chimney_count < 24) {
                chimneys[chimney_count].x = sx;
                chimneys[chimney_count++].y = sy;
            }
        }
    }
    objects[row1 - row0 + 1] = noted_count;
    drawlist_begin(twice);
    flush();

    find_marked(p, row0, row1, col0, col1, origin_x, origin_y);
    if (p->land.mode == LAND_WORK) {
        for (int i = 0; i < marked_count; i++) add(SPR_MARK_TO_DO, marked[i].x, marked[i].y, false);
        flush();
    }

    // The cursor lies on the ground, so whatever is there stands on top of it.
    if (!p->hide_cursor && !p->planning) {
        int x, y;
        place(p->cam, p->cursor.x, p->cursor.y, &x, &y);
        add(p->selected >= 0 ? SPR_CURSOR_HOLDING : SPR_CURSOR, x, y, false);
        flush();
    }

    // Objects in one row sit side by side, so grouping within a row is safe.
    find_units(p, row0, row1);
    for (int row = 0; row <= row1 - row0; row++) {
        for (int i = objects[row]; i < objects[row + 1]; i++) queue(noted[i]);
        for (int i = in_row[row]; i; i = standing[i - 1].next) {
            const Unit *u = &g->units[standing[i - 1].unit];
            add(unit_sprite(g, u->type, u->owner), standing[i - 1].x, standing[i - 1].y, false);
        }
        flush();
    }
    if (p->land.mode == LAND_CITY) draw_city_land(p, row0, row1, col0, col1, origin_x, origin_y);
    int user = p->hide_cursor || p->planning ? -1 : land_user(g, p->cursor);
    if (user >= 0) {                        // the city that works the land under the cursor
        int x, y;
        place(p->cam, g->cities[user].center.x, g->cities[user].center.y, &x, &y);
        if (x > -TILE_W && x < 320 && y > -TILE_H && y < 240) add(SPR_MARK_WORKED, x, y, false);
        flush();
    }
    if (p->aim_look && p->selected >= 0) {  // where they would go: over the trees, or nobody would see it
        int x, y;
        place(p->cam, p->aim.x, p->aim.y, &x, &y);
        if (x > -TILE_W && x < 320 && y > -TILE_H && y < 240) add(p->aim_look == LOOK_CANNOT ? SPR_SHADE : SPR_CURSOR, x, y, false);
        flush();
    }
    // Whoever waits for orders must not be lost behind a tower.
    for (int i = 0; i < standing_count && p->selected >= 0; i++) {
        const Unit *u = &g->units[p->selected];
        if (standing[i].unit == p->selected) add(unit_sprite(g, u->type, u->owner), standing[i].x, standing[i].y, false);
    }
    flush();
    for (int i = 0; i < chimney_count; i++)
        add(SPR_SMOKE + ((int)(p->motion->time * 4) + i) % 4, chimneys[i].x, chimneys[i].y - 28, false);
    flush();
    for (int i = 0; i < MAX_CLASHES; i++) {
        const Clash *c = &p->motion->clashes[i];
        int x, y;
        place(p->cam, c->at.x, c->at.y, &x, &y);
        if (c->left > 0 && c->left <= CLASH_SECONDS && x > -TILE_W && x < 320 && y > -TILE_H && y < 256) add(SPR_CLASH, x, y - 18, false);
    }
    flush();
    const Flight *f = &p->motion->flight;
    if (f->left > 0) {                      // always toward the lower right, as it is painted
        int x, y;
        float over = 0.5f - f->left / FLIGHT_SECONDS;
        place(p->cam, f->at.x, f->at.y, &x, &y);
        x += over * 144, y += over * 72 - 26;
        if (x > -TILE_W && x < 320 && y > -OBJECT_H && y < 240) add(unit_sprite(g, f->type, f->owner), x, y, false);
        flush();
    }
    drawlist_end();
    draw_yields(p);
    draw_health(p);
    draw_arrow(p);
}

void map_view_scene(int team, int people, int other, bool coast, int x, int y)
{
    int town = SPR_BUILDING + (MAX_PLAYERS + team) * 12 + 4, up = OBJECT_H - TILE_H;
    int sea = coast ? SPR_OCEAN : SPR_GRASS;
    const struct { int sprite, x, y; } GROUND[] = {{SPR_FIELD, 16, 16}, {SPR_GRASS, 48, 16}, {SPR_GRASS + 1, 0, 24}, {SPR_GRASS, 32, 24}, {sea, 64, 24}};
    rdpq_set_mode_copy(true);
    rdpq_mode_tlut(TLUT_RGBA16);
    drawlist_begin(false);
    for (int i = 0; i < 5; i++) drawlist_add(pixels[GROUND[i].sprite], colors[GROUND[i].sprite][0], TILE_H, x + GROUND[i].x, y + GROUND[i].y);
    const struct { int sprite, x, y; } THINGS[] = {{SPR_FARM, 48, 16}, {town, 16, 16}, {SPR_UNIT + other * SEATS + team, 32, 24}, {people < PEOPLES ? SPR_OWN + people * MAX_PLAYERS + team : SPR_UNIT + U_SETTLER * SEATS + team, 64, 24}, {town + 1, 0, 24}};
    for (int i = 0; i < 5; i++) drawlist_add(pixels[THINGS[i].sprite], colors[THINGS[i].sprite][0], OBJECT_H, x + THINGS[i].x, y + THINGS[i].y - up);
    drawlist_end();
}
