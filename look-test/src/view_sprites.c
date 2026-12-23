// Angled 2D look: 16-color sprites, drawn back to front.
#include "view_sprites.h"

#include <libdragon.h>
#include <math.h>

#define TILE_W 32
#define TILE_H 16
#define OBJECT_H 32
#define CENTER_X 160
#define CENTER_Y 120
#define RIVER_PIECES 16
#define MAX_DRAWS 1024

enum {
    SPR_TERRAIN,                                    // 7, in Terrain order
    SPR_FIELD = SPR_TERRAIN + T_MOUNTAIN + 1,
    SPR_RIVER,                                      // 16, by connected sides
    SPR_GROUND_END = SPR_RIVER + RIVER_PIECES,
    SPR_SCAFFOLD = SPR_GROUND_END,
    SPR_FOREST, SPR_HILLS, SPR_MOUNTAIN,
    SPR_BUILDING,                                   // 3 densities x 4 variants
    SPR_COUNT = SPR_BUILDING + 12,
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

void view_sprites_init(void)
{
    static const char *TERRAIN[] = {"ocean", "coast", "grass", "plains", "forest", "hills", "mountain"};
    static const char *DENSITY[] = {"huts", "houses", "dense"};
    for (int i = 0; i <= T_MOUNTAIN; i++) sprites[SPR_TERRAIN + i] = load(TERRAIN[i]);
    for (int i = 0; i < RIVER_PIECES; i++) sprites[SPR_RIVER + i] = load_numbered("river", i);
    for (int i = 0; i < 12; i++) sprites[SPR_BUILDING + i] = load_numbered(DENSITY[i / 4], i % 4);
    sprites[SPR_FIELD] = load("field");
    sprites[SPR_SCAFFOLD] = load("scaffold");
    sprites[SPR_FOREST] = load("obj_forest");
    sprites[SPR_HILLS] = load("obj_hills");
    sprites[SPR_MOUNTAIN] = load("obj_mountain");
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

// Side order matches SIDES in make_sprites.py: +x, -x, +y, -y.
static int river_piece(const Scene *s, int x, int y)
{
    static const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    int mask = 0;
    for (int i = 0; i < 4; i++) {
        TileView n = scene_tile(s, x + DX[i], y + DY[i]);
        if (n.river || n.terrain == T_OCEAN) mask |= 1 << i;
    }
    return SPR_RIVER + mask;
}

static int object_sprite(TileView t)
{
    if (t.density) return t.build < 0.5f ? SPR_SCAFFOLD : SPR_BUILDING + (t.density - 1) * 4 + t.variant;
    if (t.river) return -1;
    if (t.terrain == T_FOREST) return SPR_FOREST;
    if (t.terrain == T_HILLS) return SPR_HILLS;
    if (t.terrain == T_MOUNTAIN) return SPR_MOUNTAIN;
    return -1;
}

void view_sprites_draw(const Scene *s)
{
    // Screen position of tile (0, 0)'s top-left corner.
    int origin_x = CENTER_X - TILE_W / 2 - (int)lroundf((s->cam_x - s->cam_y) * (TILE_W / 2));
    int origin_y = CENTER_Y - TILE_H / 2 - (int)lroundf((s->cam_x + s->cam_y) * (TILE_H / 2));

    // Rows run back to front (row = x + y); columns run left to right (col = x - y).
    // Objects reach 16 px above their tile, so start and end a little off screen.
    int row0 = (int)floorf((float)(-TILE_H - origin_y) / (TILE_H / 2));
    int row1 = (int)ceilf((float)(240 + OBJECT_H - TILE_H - origin_y) / (TILE_H / 2));
    int col0 = (int)floorf((float)(-TILE_W - origin_x) / (TILE_W / 2));
    int col1 = (int)ceilf((float)(320 - origin_x) / (TILE_W / 2));

    rdpq_set_mode_copy(true);

    // Ground first: tiles never overlap, so they can be grouped freely.
    for (int row = row0; row <= row1; row++)
        for (int col = col0 + ((row ^ col0) & 1); col <= col1; col += 2) {
            int x = (row + col) / 2, y = (row - col) / 2;
            TileView t = scene_tile(s, x, y);
            add(t.field ? SPR_FIELD : SPR_TERRAIN + t.terrain,
                origin_x + col * (TILE_W / 2), origin_y + row * (TILE_H / 2));
        }
    flush();

    for (int row = row0; row <= row1; row++)
        for (int col = col0 + ((row ^ col0) & 1); col <= col1; col += 2) {
            int x = (row + col) / 2, y = (row - col) / 2;
            if (scene_tile(s, x, y).river)
                add(river_piece(s, x, y), origin_x + col * (TILE_W / 2), origin_y + row * (TILE_H / 2));
        }
    flush();

    // Objects in one row sit side by side, so grouping within a row is safe.
    for (int row = row0; row <= row1; row++) {
        for (int col = col0 + ((row ^ col0) & 1); col <= col1; col += 2) {
            int x = (row + col) / 2, y = (row - col) / 2;
            int spr = object_sprite(scene_tile(s, x, y));
            if (spr >= 0)
                add(spr, origin_x + col * (TILE_W / 2), origin_y + row * (TILE_H / 2) - (OBJECT_H - TILE_H));
        }
        flush();
    }
}
