#include "map_view.h"

#include <libdragon.h>
#include <math.h>
#include <string.h>
#include "../rules/city.h"
#include "../palette.h"
#include "../rules/map.h"
#include "../rules/rules.h"
#include "../rules/units.h"

#define TILE_W 32
#define TILE_H 16
#define OBJECT_H 32
#define CENTER_X 160
#define CENTER_Y 120
#define PATH_PIECES 16
#define MAX_DRAWS 2048

enum {
    SPR_TERRAIN,                                    // 7, in Terrain order
    SPR_FIELD = SPR_TERRAIN + T_MOUNTAIN + 1,
    SPR_FOG,
    SPR_CURSOR, SPR_CURSOR_HOLDING,
    SPR_MARK_WORKED, SPR_MARK_TO_DO,
    SPR_RIVER,                                      // 16, by connected sides
    SPR_ROAD = SPR_RIVER + PATH_PIECES,             // 16, by connected sides
    SPR_GROUND_END = SPR_ROAD + PATH_PIECES,
    SPR_SCAFFOLD = SPR_GROUND_END,
    SPR_FOREST, SPR_HILLS, SPR_MOUNTAIN, SPR_RUINS,
    SPR_FARM, SPR_MINE, SPR_LUMBER, SPR_FISHERY,
    SPR_BUILDING,                                   // 4 players x 3 densities x 4 variants
    SPR_UNIT = SPR_BUILDING + MAX_PLAYERS * 12,     // each type x 4 players, in front of buildings
    SPR_CLASH = SPR_UNIT + UNIT_TYPES * MAX_PLAYERS,
    SPR_COUNT,
};
_Static_assert(SPR_COUNT <= 256, "Draw.sprite is one byte");

typedef struct { int16_t x, y; uint8_t sprite, dim; } Draw;

static sprite_t *sprites[SPR_COUNT];
static rspq_block_t *upload[SPR_COUNT];             // recorded uploads, much faster to replay
static rspq_block_t *upload_dim[SPR_COUNT];         // the same colors, darker: out of sight
static Draw draws[MAX_DRAWS];
static int draw_count;

static sprite_t *load(const char *name)
{
    char path[48];
    snprintf(path, sizeof path, "rom:/%s.ci4.sprite", name);
    return sprite_load(path);
}

static sprite_t *load_numbered(const char *name, int n)
{
    char full[32];
    snprintf(full, sizeof full, "%s%d", name, n);
    return load(full);
}

static sprite_t *load_team(const char *name, int team)
{
    char full[32];
    snprintf(full, sizeof full, "%s_%d", name, team);
    return load(full);
}

static uint16_t *darker(sprite_t *sprite)
{
    const uint16_t *from = sprite_get_palette(sprite);
    uint16_t *to = malloc_uncached_aligned(8, 16 * sizeof *to);
    for (int i = 0; i < 16; i++) {
        int r = from[i] >> 11 & 31, g = from[i] >> 6 & 31, b = from[i] >> 1 & 31;
        to[i] = (r * 9 / 16) << 11 | (g * 9 / 16) << 6 | (b * 11 / 16) << 1 | (from[i] & 1);
    }
    return to;
}

void map_view_init(void)
{
    static const char *TERRAIN[] = {"ocean", "coast", "grass", "plains", "forest", "hills", "mountain"};
    static const char *DENSITY[] = {"huts", "houses", "dense"};
    static const char *UNIT[UNIT_TYPES] = {"settler", "worker", "scout", "warrior", "archer", "spearman", "horseman",
        "swordsman", "catapult", "pikeman", "knight", "musketeer", "cannon", "cavalry", "galley", "war_galley", "frigate"};
    for (int i = 0; i <= T_MOUNTAIN; i++) sprites[SPR_TERRAIN + i] = load(TERRAIN[i]);
    for (int i = 0; i < PATH_PIECES; i++) {
        sprites[SPR_RIVER + i] = load_numbered("river", i);
        sprites[SPR_ROAD + i] = load_numbered("road", i);
    }
    for (int team = 0; team < MAX_PLAYERS; team++) {
        for (int i = 0; i < 12; i++) {
            char name[16];
            snprintf(name, sizeof name, "%s%d", DENSITY[i / 4], i % 4);
            sprites[SPR_BUILDING + team * 12 + i] = load_team(name, team);
        }
        for (int i = 0; i < UNIT_TYPES; i++) sprites[SPR_UNIT + i * MAX_PLAYERS + team] = load_team(UNIT[i], team);
    }
    sprites[SPR_FIELD] = load("field");
    sprites[SPR_FOG] = load("fog");
    sprites[SPR_CURSOR] = load("cursor");
    sprites[SPR_CURSOR_HOLDING] = load("cursor_holding");
    sprites[SPR_MARK_WORKED] = load("mark_worked");
    sprites[SPR_MARK_TO_DO] = load("mark_to_do");
    sprites[SPR_SCAFFOLD] = load("scaffold");
    sprites[SPR_FOREST] = load("obj_forest");
    sprites[SPR_HILLS] = load("obj_hills");
    sprites[SPR_MOUNTAIN] = load("obj_mountain");
    sprites[SPR_RUINS] = load("ruins");
    sprites[SPR_FARM] = load("farm");
    sprites[SPR_MINE] = load("mine");
    sprites[SPR_LUMBER] = load("lumber");
    sprites[SPR_FISHERY] = load("fishery");
    sprites[SPR_CLASH] = load("clash");
    for (int i = 0; i < SPR_COUNT; i++) {
        rspq_block_begin();
        rdpq_sprite_upload(TILE0, sprites[i], NULL);
        upload[i] = rspq_block_end();
        rspq_block_begin();
        rdpq_tex_upload_tlut(darker(sprites[i]), 0, 16);
        upload_dim[i] = rspq_block_end();
    }
}

static void add(int sprite, int x, int y, bool dim)
{
    assertf(draw_count < MAX_DRAWS, "too many sprites on screen");
    draws[draw_count++] = (Draw){x, y, sprite, dim};
}

// Draws the queued sprites, texture by texture, so each is uploaded only once.
// Only for sprites that do not overlap each other, or that may in this order.
static void flush(void)
{
    static int16_t next[MAX_DRAWS];
    static int16_t head[SPR_COUNT][2];
    uint8_t used[SPR_COUNT];
    int used_count = 0;
    static bool ready;
    if (!ready) { memset(head, 0xFF, sizeof head); ready = true; }
    for (int i = 0; i < draw_count; i++) {
        int spr = draws[i].sprite;
        if (head[spr][0] < 0 && head[spr][1] < 0) {         // keep the list in sprite order
            int at = used_count++;
            for (; at > 0 && used[at - 1] > spr; at--) used[at] = used[at - 1];
            used[at] = spr;
        }
        next[i] = head[spr][draws[i].dim];
        head[spr][draws[i].dim] = i;
    }
    for (int n = 0; n < used_count; n++) {
        int spr = used[n], height = spr < SPR_GROUND_END ? TILE_H : OBJECT_H;
        rspq_block_run(upload[spr]);
        for (int dim = 0; dim < 2; dim++) {
            if (dim && head[spr][1] >= 0) rspq_block_run(upload_dim[spr]);
            for (int i = head[spr][dim]; i >= 0; i = next[i])
                rdpq_texture_rectangle(TILE0, draws[i].x, draws[i].y,
                                       draws[i].x + TILE_W, draws[i].y + height, 0, 0);
            head[spr][dim] = -1;
        }
    }
    draw_count = 0;
}

static const Tile *tile_at(const Game *g, int x, int y)
{
    static const Tile OUTSIDE = {.terrain = T_OCEAN, .city = NO_CITY};      // never seen, so fog
    return map_inside(x, y) ? &g->tiles[y][x] : &OUTSIDE;
}

static uint8_t eye = 1;                 // the bit in a tile of whoever is looking

static bool river_joins(const Tile *t) { return t->river || t->terrain == T_OCEAN; }
static bool road_joins(const Tile *t) { return t->road || t->density; }

// Side order matches SIDES in make_sprites.py: +x, -x, +y, -y.
static int path_mask(const Game *g, int x, int y, bool (*joins)(const Tile *))
{
    return joins(tile_at(g, x + 1, y)) | joins(tile_at(g, x - 1, y)) << 1 |
           joins(tile_at(g, x, y + 1)) << 2 | joins(tile_at(g, x, y - 1)) << 3;
}

static int ground_sprite(const Tile *t)
{
    if (!(t->seen & eye)) return SPR_FOG;
    if (t->worked && (t->terrain == T_GRASS || t->terrain == T_PLAINS)) return SPR_FIELD;
    return SPR_TERRAIN + t->terrain;
}

static int object_sprite(const Game *g, const Tile *t, int x, int y, const BuildAnims *anims)
{
    if (!(t->seen & eye)) return -1;
    for (int i = 0; anims && i < anims->count; i++) {
        const BuildAnim *a = &anims->list[i];
        if (a->at.x == x && a->at.y == y && a->progress < 0.5f) return SPR_SCAFFOLD;
    }
    if (t->density) return SPR_BUILDING + g->cities[t->city].owner * 12 + (t->density - 1) * 4 + (x * 7 + y * 13) % 4;
    if (t->ruins) return SPR_RUINS;
    if (t->improved) {
        static const uint8_t WORKS[] = {[T_COAST] = SPR_FISHERY, [T_GRASS] = SPR_FARM, [T_PLAINS] = SPR_FARM,
                                        [T_FOREST] = SPR_LUMBER, [T_HILLS] = SPR_MINE, [T_MOUNTAIN] = SPR_MINE};
        return WORKS[t->terrain];
    }
    if (t->river || t->road) return -1;
    if (t->terrain == T_FOREST) return SPR_FOREST;
    if (t->terrain == T_HILLS) return SPR_HILLS;
    if (t->terrain == T_MOUNTAIN) return SPR_MOUNTAIN;
    return -1;
}

// Rows run back to front (row = x + y); columns run left to right (col = x - y).
#define EACH_COLUMN(row, x, y) \
    for (int col = col0 + ((row ^ col0) & 1), x, y; \
         x = (row + col) / 2, y = (row - col) / 2, col <= col1; col += 2)
#define SCREEN_X (origin_x + col * (TILE_W / 2))
#define SCREEN_Y (origin_y + row * (TILE_H / 2))

void map_view_place(Camera cam, float x, float y, int *left, int *top)
{
    *left = CENTER_X - TILE_W / 2 + (int)lroundf((x - y - cam.x + cam.y) * (TILE_W / 2));
    *top = CENTER_Y - TILE_H / 2 + (int)lroundf((x + y - cam.x - cam.y) * (TILE_H / 2));
}

typedef struct { int16_t x, y, row, unit; } Standing;
static Standing standing[MAX_UNITS];
static int standing_count;

// The units in the picture. Two on one tile stand side by side.
static void find_units(const MapPicture *p, int row0, int row1)
{
    static uint8_t crowd[MAP_SIZE][MAP_SIZE];
    const Game *g = p->game;
    memset(crowd, 0, sizeof crowd);
    standing_count = 0;
    for (int i = 0; i < g->unit_count; i++) if (g->units[i].active && !unit_aboard(g, i)) crowd[g->units[i].at.y][g->units[i].at.x]++;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || unit_aboard(g, i) || (u->owner != g->now && !(g->tiles[u->at.y][u->at.x].visible & eye))) continue;
        int x, y, row = (int)ceilf(p->motion->x[i] + p->motion->y[i] - 0.01f);
        map_view_place(p->cam, p->motion->x[i], p->motion->y[i], &x, &y);
        if (row < row0 || row > row1 || x < -TILE_W || x > 320) continue;
        if (crowd[u->at.y][u->at.x] > 1) x += unit_is_civilian(u->type) ? -7 : 7;
        if (i == p->selected && fmodf(p->motion->time, 0.6f) < 0.3f) y--;       // ready to go
        standing[standing_count++] = (Standing){x, y - (OBJECT_H - TILE_H), row, i};
    }
}

static void draw_bar(int x, int y, int left)
{
    rdpq_set_fill_color(RGBA32(20, 18, 16, 255));
    rdpq_fill_rectangle(x - 1, y - 1, x + HEALTH + 1, y + 2);
    if (left <= 0) return;
    rdpq_set_fill_color(left > 6 ? RGBA32(110, 200, 80, 255) : left > 3 ? RGBA32(240, 190, 60, 255) : RGBA32(226, 72, 50, 255));
    rdpq_fill_rectangle(x, y, x + left, y + 1);
}

static void draw_health(const MapPicture *p)
{
    rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
    for (int i = 0; i < standing_count; i++) {
        const Unit *u = &p->game->units[standing[i].unit];
        if (u->damage) draw_bar(standing[i].x + 11, standing[i].y + 4, HEALTH - u->damage);
        int aboard = u->owner == p->game->now ? unit_cargo_count(p->game, standing[i].unit) : 0;
        for (int n = 0; n < aboard; n++) {          // a mark for each passenger
            int x = standing[i].x + 16 - aboard * 2 + n * 4, y = standing[i].y + 29;
            rdpq_set_fill_color(RGBA32(20, 18, 16, 255));
            rdpq_fill_rectangle(x - 1, y - 1, x + 3, y + 3);
            rdpq_set_fill_color(RGBA32(255, 243, 176, 255));
            rdpq_fill_rectangle(x, y, x + 2, y + 2);
        }
    }
}

static void draw_pointer(int x, int y, uint32_t color)
{
    if (x < 0 || x > 320 - TILE_W || y < 0 || y > 230) return;
    rdpq_set_fill_color(RGBA32(33, 29, 26, 255));
    for (int i = 0; i < 6; i++) rdpq_fill_rectangle(x + 10 + i, y - 1 + i, x + 22 - i, y + 1 + i);
    rdpq_set_fill_color(RGBA32(color >> 16 & 255, color >> 8 & 255, color & 255, 255));
    for (int i = 0; i < 5; i++) rdpq_fill_rectangle(x + 11 + i, y + i, x + 21 - i, y + 1 + i);
}

// The cursor on the ground is easily covered, so an arrow hovers above what it is on.
static void draw_arrow(const MapPicture *p)
{
    int x, y, bob = fmodf(p->motion->time, 0.8f) < 0.4f ? -25 : -23;
    if (p->planning) {
        Point spot = city_spot(&p->game->cities[p->planning - 1]);
        if (!city_can_build_at(p->game, p->planning - 1, spot)) return;
        map_view_place(p->cam, spot.x, spot.y, &x, &y);
        draw_pointer(x, y + bob + (tile_at(p->game, spot.x, spot.y)->density ? 0 : 12), PAL_MARK);
        return;
    }
    const Tile *t = tile_at(p->game, p->cursor.x, p->cursor.y);
    if (p->hide_cursor || (p->selected < 0 && !t->density && unit_at(p->game, p->cursor) < 0)) return;
    map_view_place(p->cam, p->cursor.x, p->cursor.y, &x, &y);
    for (int i = 0; i < standing_count; i++) if (standing[i].unit == p->selected) x = standing[i].x;
    draw_pointer(x, y + bob, p->selected >= 0 ? 0xF05A3C : PAL_CURSOR);
}

// Dots on marked land: green food, orange production, yellow trade. A city shows
// what each tile brings in; a worker, what building there would add.
static void draw_yields(const MapPicture *p, int row0, int row1, int col0, int col1, int origin_x, int origin_y)
{
    if (p->land.mode == LAND_PLAIN) return;
    static const uint32_t COLORS[] = {PAL_FOOD, PAL_PRODUCTION, PAL_TRADE};
    // A city marks many tiles, so its dots are small, each with only a shadow.
    bool small = p->land.mode == LAND_CITY;
    int size = small ? 2 : 3, step = 4;
    rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
    for (int ink = 1; ink >= 0; ink--) {
        for (int kind = 0; kind < 3; kind++) {
            uint32_t c = ink ? PAL_INK : COLORS[kind];
            rdpq_set_fill_color(RGBA32(c >> 16 & 255, c >> 8 & 255, c & 255, 255));
            for (int row = row0; row <= row1; row++)
                EACH_COLUMN(row, x, y) {
                    if (!map_inside(x, y) || !land_mark(p->game, p->land, x, y)) continue;
                    const Tile *t = &p->game->tiles[y][x];
                    Yield gives = p->land.mode == LAND_CITY ? tile_yield(t) : land_work_gives(t);
                    int amounts[] = {gives.food, gives.production, gives.trade}, all = amounts[0] + amounts[1] + amounts[2];
                    int left = SCREEN_X + 16 - all * step / 2, top = SCREEN_Y + 7;
                    for (int k = 0; k < kind; k++) left += amounts[k] * step;
                    if (!amounts[kind] || left < 1 || left + amounts[kind] * step > 319 || top < 1 || top > 235) continue;
                    if (ink && !small) { rdpq_fill_rectangle(left - 1, top - 1, left + amounts[kind] * step, top + 4); continue; }
                    for (int i = 0, d = ink; i < amounts[kind]; i++)
                        rdpq_fill_rectangle(left + i * step + d, top + d, left + i * step + d + size, top + d + size);
                }
        }
    }
}

void map_view_draw(const MapPicture *p)
{
    const Game *g = p->game;
    eye = 1 << g->now;
    int origin_x, origin_y;                         // of tile (0, 0)
    map_view_place(p->cam, 0, 0, &origin_x, &origin_y);

    // Objects reach 16 px above their tile, so start and end a little off screen.
    int row0 = (int)floorf((float)(-TILE_H - origin_y) / (TILE_H / 2));
    int row1 = (int)ceilf((float)(240 + OBJECT_H - TILE_H - origin_y) / (TILE_H / 2));
    int col0 = (int)floorf((float)(-TILE_W - origin_x) / (TILE_W / 2));
    int col1 = (int)ceilf((float)(320 - origin_x) / (TILE_W / 2));

    rdpq_set_mode_copy(true);

    // Ground first: tiles never overlap, so they can be grouped freely.
    for (int row = row0; row <= row1; row++)
        EACH_COLUMN(row, x, y) {
            const Tile *t = tile_at(g, x, y);
            add(ground_sprite(t), SCREEN_X, SCREEN_Y, !(t->visible & eye) && (t->seen & eye));
        }
    flush();
    for (int row = row0; row <= row1; row++)
        EACH_COLUMN(row, x, y) {
            const Tile *t = tile_at(g, x, y);
            if ((t->seen & eye) && t->river) add(SPR_RIVER + path_mask(g, x, y, river_joins), SCREEN_X, SCREEN_Y, !(t->visible & eye));
        }
    flush();
    for (int row = row0; row <= row1; row++)
        EACH_COLUMN(row, x, y) {
            const Tile *t = tile_at(g, x, y);
            if ((t->seen & eye) && t->road && !t->density)
                add(SPR_ROAD + path_mask(g, x, y, road_joins), SCREEN_X, SCREEN_Y, !(t->visible & eye));
        }
    flush();

    if (p->land.mode != LAND_PLAIN) {
        for (int row = row0; row <= row1; row++)
            EACH_COLUMN(row, x, y) {
                int mark = map_inside(x, y) ? land_mark(g, p->land, x, y) : MARK_NONE;
                if (mark) add(mark == MARK_TO_DO ? SPR_MARK_TO_DO : SPR_MARK_WORKED, SCREEN_X, SCREEN_Y, false);
            }
        flush();
    }

    if (p->planning) {
        Point spot = city_spot(&g->cities[p->planning - 1]);
        int x, y;
        map_view_place(p->cam, spot.x, spot.y, &x, &y);
        if (city_can_build_at(g, p->planning - 1, spot)) add(SPR_MARK_TO_DO, x, y, false);
        flush();
    }

    // The cursor lies on the ground, so whatever is there stands on top of it.
    if (!p->hide_cursor) {
        int x, y;
        map_view_place(p->cam, p->cursor.x, p->cursor.y, &x, &y);
        add(p->selected >= 0 ? SPR_CURSOR_HOLDING : SPR_CURSOR, x, y, false);
        flush();
    }

    // Objects in one row sit side by side, so grouping within a row is safe.
    find_units(p, row0, row1);
    for (int row = row0; row <= row1; row++) {
        EACH_COLUMN(row, x, y) {
            const Tile *t = tile_at(g, x, y);
            int spr = object_sprite(g, t, x, y, p->anims);
            if (spr >= 0) add(spr, SCREEN_X, SCREEN_Y - (OBJECT_H - TILE_H), !(t->visible & eye));
        }
        for (int i = 0; i < standing_count; i++) {
            const Unit *u = &g->units[standing[i].unit];
            if (standing[i].row == row) add(SPR_UNIT + u->type * MAX_PLAYERS + u->owner, standing[i].x, standing[i].y, false);
        }
        flush();
    }
    for (int i = 0; i < MAX_CLASHES; i++) {
        const Clash *c = &p->motion->clashes[i];
        int x, y;
        map_view_place(p->cam, c->at.x, c->at.y, &x, &y);
        if (c->left > 0 && x > -TILE_W && x < 320 && y > -TILE_H && y < 256) add(SPR_CLASH, x, y - 18, false);
    }
    flush();
    draw_yields(p, row0, row1, col0, col1, origin_x, origin_y);
    draw_health(p);
    draw_arrow(p);
}
