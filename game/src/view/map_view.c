#include "map_view.h"

#include <libdragon.h>
#include <math.h>
#include "../rules/map.h"

#define TILE_W 32
#define TILE_H 16
#define OBJECT_H 32
#define CENTER_X 160
#define CENTER_Y 120
#define PATH_PIECES 16
#define MAX_DRAWS 1024

enum {
    SPR_TERRAIN,                                    // 7, in Terrain order
    SPR_FIELD = SPR_TERRAIN + T_MOUNTAIN + 1,
    SPR_FOG,
    SPR_CURSOR, SPR_CURSOR_HOLDING,
    SPR_RIVER,                                      // 16, by connected sides
    SPR_ROAD = SPR_RIVER + PATH_PIECES,             // 16, by connected sides
    SPR_GROUND_END = SPR_ROAD + PATH_PIECES,
    SPR_SCAFFOLD = SPR_GROUND_END,
    SPR_FOREST, SPR_HILLS, SPR_MOUNTAIN, SPR_RUINS,
    SPR_BUILDING,                                   // 3 densities x 4 variants
    SPR_SETTLER = SPR_BUILDING + 12,                // last, so it stands in front
    SPR_COUNT,
};

typedef struct { int16_t x, y; uint8_t sprite; } Draw;

static sprite_t *sprites[SPR_COUNT];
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

void map_view_init(void)
{
    static const char *TERRAIN[] = {"ocean", "coast", "grass", "plains", "forest", "hills", "mountain"};
    static const char *DENSITY[] = {"huts", "houses", "dense"};
    for (int i = 0; i <= T_MOUNTAIN; i++) sprites[SPR_TERRAIN + i] = load(TERRAIN[i]);
    for (int i = 0; i < PATH_PIECES; i++) {
        sprites[SPR_RIVER + i] = load_numbered("river", i);
        sprites[SPR_ROAD + i] = load_numbered("road", i);
    }
    for (int i = 0; i < 12; i++) sprites[SPR_BUILDING + i] = load_numbered(DENSITY[i / 4], i % 4);
    sprites[SPR_FIELD] = load("field");
    sprites[SPR_FOG] = load("fog");
    sprites[SPR_CURSOR] = load("cursor");
    sprites[SPR_CURSOR_HOLDING] = load("cursor_holding");
    sprites[SPR_SCAFFOLD] = load("scaffold");
    sprites[SPR_FOREST] = load("obj_forest");
    sprites[SPR_HILLS] = load("obj_hills");
    sprites[SPR_MOUNTAIN] = load("obj_mountain");
    sprites[SPR_RUINS] = load("ruins");
    sprites[SPR_SETTLER] = load("settler");
}

static void add(int sprite, int x, int y)
{
    assertf(draw_count < MAX_DRAWS, "too many sprites on screen");
    draws[draw_count++] = (Draw){x, y, sprite};
}

// Draws the queued sprites, texture by texture, so each is uploaded only once.
// Only for sprites that do not overlap each other.
static void flush(void)
{
    static int16_t next[MAX_DRAWS];
    int16_t head[SPR_COUNT];
    for (int i = 0; i < SPR_COUNT; i++) head[i] = -1;
    for (int i = 0; i < draw_count; i++) {
        next[i] = head[draws[i].sprite];
        head[draws[i].sprite] = i;
    }
    for (int spr = 0; spr < SPR_COUNT; spr++) {
        if (head[spr] < 0) continue;
        int height = spr < SPR_GROUND_END ? TILE_H : OBJECT_H;
        rdpq_sprite_upload(TILE0, sprites[spr], NULL);
        for (int i = head[spr]; i >= 0; i = next[i])
            rdpq_texture_rectangle(TILE0, draws[i].x, draws[i].y,
                                   draws[i].x + TILE_W, draws[i].y + height, 0, 0);
    }
    draw_count = 0;
}

static const Tile *tile_at(const Game *g, int x, int y)
{
    static const Tile OUTSIDE = {.terrain = T_OCEAN, .city = NO_CITY};      // never seen, so fog
    return map_inside(x, y) ? &g->tiles[y][x] : &OUTSIDE;
}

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
    if (!t->seen) return SPR_FOG;
    if (t->worked && (t->terrain == T_GRASS || t->terrain == T_PLAINS)) return SPR_FIELD;
    return SPR_TERRAIN + t->terrain;
}

static int object_sprite(const Tile *t, int x, int y, const BuildAnims *anims)
{
    if (!t->seen) return -1;
    for (int i = 0; anims && i < anims->count; i++) {
        const BuildAnim *a = &anims->list[i];
        if (a->at.x == x && a->at.y == y && a->progress < 0.5f) return SPR_SCAFFOLD;
    }
    if (t->density) return SPR_BUILDING + (t->density - 1) * 4 + (x * 7 + y * 13) % 4;
    if (t->ruins) return SPR_RUINS;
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

void map_view_draw(const Game *g, Camera cam, Point cursor, bool holding, const BuildAnims *anims)
{
    // Screen position of tile (0, 0)'s top-left corner.
    int origin_x = CENTER_X - TILE_W / 2 - (int)lroundf((cam.x - cam.y) * (TILE_W / 2));
    int origin_y = CENTER_Y - TILE_H / 2 - (int)lroundf((cam.x + cam.y) * (TILE_H / 2));

    // Objects reach 16 px above their tile, so start and end a little off screen.
    int row0 = (int)floorf((float)(-TILE_H - origin_y) / (TILE_H / 2));
    int row1 = (int)ceilf((float)(240 + OBJECT_H - TILE_H - origin_y) / (TILE_H / 2));
    int col0 = (int)floorf((float)(-TILE_W - origin_x) / (TILE_W / 2));
    int col1 = (int)ceilf((float)(320 - origin_x) / (TILE_W / 2));

    rdpq_set_mode_copy(true);

    // Ground first: tiles never overlap, so they can be grouped freely.
    for (int row = row0; row <= row1; row++)
        EACH_COLUMN(row, x, y) add(ground_sprite(tile_at(g, x, y)), SCREEN_X, SCREEN_Y);
    flush();
    for (int row = row0; row <= row1; row++)
        EACH_COLUMN(row, x, y) {
            const Tile *t = tile_at(g, x, y);
            if (t->seen && t->river) add(SPR_RIVER + path_mask(g, x, y, river_joins), SCREEN_X, SCREEN_Y);
        }
    flush();
    for (int row = row0; row <= row1; row++)
        EACH_COLUMN(row, x, y) {
            const Tile *t = tile_at(g, x, y);
            if (t->seen && t->road && !t->density)
                add(SPR_ROAD + path_mask(g, x, y, road_joins), SCREEN_X, SCREEN_Y);
        }
    flush();

    // Objects in one row sit side by side, so grouping within a row is safe.
    for (int row = row0; row <= row1; row++) {
        EACH_COLUMN(row, x, y) {
            int spr = object_sprite(tile_at(g, x, y), x, y, anims);
            if (spr >= 0) add(spr, SCREEN_X, SCREEN_Y - (OBJECT_H - TILE_H));
        }
        for (int i = 0; i < g->settler_count; i++) {
            Point p = g->settlers[i].at;
            int col = p.x - p.y;
            if (g->settlers[i].active && p.x + p.y == row && col >= col0 && col <= col1)
                add(SPR_SETTLER, SCREEN_X, SCREEN_Y - (OBJECT_H - TILE_H));
        }
        flush();
    }

    int row = cursor.x + cursor.y, col = cursor.x - cursor.y;
    add(holding ? SPR_CURSOR_HOLDING : SPR_CURSOR, SCREEN_X, SCREEN_Y);
    flush();
}

void map_view_draw_blank(void)
{
    rdpq_set_mode_copy(true);
    for (int row = -1; row <= 240 / (TILE_H / 2); row++)
        for (int col = -1 + (row & 1); col <= 320 / (TILE_W / 2); col += 2)
            add(SPR_FOG, col * (TILE_W / 2), row * (TILE_H / 2));
    flush();
}
