// Simple 3D look: low-poly shapes built in code, colored from the shared
// palette, seen by a fixed camera at the same angle and scale as the sprites.
#include "view_3d.h"

#include <libdragon.h>
#include <math.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>

#include "palette.h"

#define TILE 32.0f          // world units per tile
#define FINE 4              // shapes are stored at 4x for sub-unit detail
#define FRAMES 3            // must match the display's buffer count
#define MAX_TILES 512       // tiles on screen
#define CROWDED 150         // buildings on screen before the plainer dense shape is used
#define BATCH 68            // vertices per load, below the 70 the chip holds
#define SHAPE_VERTS 512
#define VIEW_W 452.55f      // 10 tile diagonals across, as in the sprite look
#define VIEW_H 339.41f

static const float ZOOM[VIEW_3D_ZOOMS] = {1.0f, 1.5f, 2.25f};

// ---- Shape building ----------------------------------------------------------

typedef struct { float x, y, z; } Vec;
typedef struct { Vec p; uint32_t rgba; } Vert;

static Vert quads[SHAPE_VERTS], tris[SHAPE_VERTS];
static int quad_verts, tri_verts;

static void push(Vert *list, int *count, Vec p, uint32_t color)
{
    assertf(*count < SHAPE_VERTS, "shape too big");
    list[(*count)++] = (Vert){p, color << 8 | 0xFF};
}

// Corners go around the edge; Tiny3D wants them in zigzag order.
static void quad(uint32_t color, Vec a, Vec b, Vec c, Vec d)
{
    push(quads, &quad_verts, a, color); push(quads, &quad_verts, b, color);
    push(quads, &quad_verts, d, color); push(quads, &quad_verts, c, color);
}

static void tri(uint32_t color, Vec a, Vec b, Vec c)
{
    push(tris, &tri_verts, a, color); push(tris, &tri_verts, b, color); push(tris, &tri_verts, c, color);
}

static void pack(T3DVertPacked *out, const Vert *in, int count)
{
    for (int i = 0; i < count; i++) {
        T3DVertPacked *v = &out[i / 2];
        int16_t *pos = i & 1 ? v->posB : v->posA;
        pos[0] = lroundf(in[i].p.x * FINE);
        pos[1] = lroundf(in[i].p.y * FINE);
        pos[2] = lroundf(in[i].p.z * FINE);
        if (i & 1) v->rgbaB = in[i].rgba; else v->rgbaA = in[i].rgba;
    }
}

static void record(const Vert *list, int count, int per_face)
{
    int step = BATCH / per_face * per_face;
    for (int at = 0; at < count; at += step) {
        int n = count - at < step ? count - at : step;
        T3DVertPacked *verts = malloc_uncached(sizeof(T3DVertPacked) * ((n + 1) / 2));
        pack(verts, list + at, n);
        t3d_vert_load(verts, 0, (n + 1) & ~1);
        if (per_face == 4) t3d_quad_draw_unindexed(0, n / 4);
        else t3d_tri_draw_unindexed(0, n / 3);
        t3d_tri_sync();
    }
}

// Turns everything pushed since the last call into a reusable block.
static rspq_block_t *finish_shape(void)
{
    rspq_block_begin();
    record(quads, quad_verts, 4);
    record(tris, tri_verts, 3);
    quad_verts = tri_verts = 0;
    return rspq_block_end();
}

// The camera only ever sees the +x side (in shade), the +z side (lit) and tops,
// so the other sides are left out. Roofs are steep enough to hide their backs.
static void walls(float x0, float z0, float x1, float z1, float h, uint32_t light, uint32_t dark)
{
    quad(light, (Vec){x0, 0, z1}, (Vec){x1, 0, z1}, (Vec){x1, h, z1}, (Vec){x0, h, z1});
    quad(dark, (Vec){x1, 0, z0}, (Vec){x1, 0, z1}, (Vec){x1, h, z1}, (Vec){x1, h, z0});
}

static void flat(float x0, float z0, float x1, float z1, float y, uint32_t color)
{
    quad(color, (Vec){x0, y, z0}, (Vec){x1, y, z0}, (Vec){x1, y, z1}, (Vec){x0, y, z1});
}

static void window(float x, float z, float y, uint32_t color)
{
    quad(color, (Vec){x, y, z + 0.3f}, (Vec){x + 1.8f, y, z + 0.3f},
                (Vec){x + 1.8f, y + 2.6f, z + 0.3f}, (Vec){x, y + 2.6f, z + 0.3f});
}

typedef struct { uint32_t light, dark; } Pair;
static const Pair WOOD = {PAL_WOOD, PAL_WOOD_DK}, PLASTER = {PAL_WALL, PAL_WALL_DK},
                  STONE = {PAL_STONE, PAL_STONE_DK}, THATCH = {PAL_THATCH, PAL_THATCH_DK},
                  TILES = {PAL_ROOF, PAL_ROOF_DK};

// 3 triangles: the visible slope and the gable end.
static void roof_on(float x, float z, float w, float d, float h, float rise, Pair wall, Pair roof, bool along_x)
{
    float x1 = x + w, z1 = z + d, xm = x + w / 2, zm = z + d / 2, r = h + rise;
    if (along_x) {
        quad(roof.light, (Vec){x, h, z1}, (Vec){x1, h, z1}, (Vec){x1, r, zm}, (Vec){x, r, zm});
        tri(wall.dark, (Vec){x1, h, z}, (Vec){x1, h, z1}, (Vec){x1, r, zm});
    } else {
        quad(roof.dark, (Vec){x1, h, z}, (Vec){x1, h, z1}, (Vec){xm, r, z1}, (Vec){xm, r, z});
        tri(wall.light, (Vec){x, h, z1}, (Vec){x1, h, z1}, (Vec){xm, r, z1});
    }
}

// 7 triangles.
static void house(float x, float z, float w, float d, float h, float rise, Pair wall, Pair roof, bool along_x)
{
    walls(x, z, x + w, z + d, h, wall.light, wall.dark);
    roof_on(x, z, w, d, h, rise, wall, roof, along_x);
}

// A cone or a point: lit on the left, shaded on the right.
static void cone(float cx, float cz, float y0, float r0, float y1, float r1, int sides, Pair color)
{
    for (int i = 0; i < sides; i++) {
        float a = 2 * M_PI * i / sides, b = 2 * M_PI * (i + 1) / sides, mid = (a + b) / 2;
        uint32_t c = sinf(mid) - cosf(mid) > -0.1f ? color.light : color.dark;
        Vec p = {cx + cosf(a) * r0, y0, cz + sinf(a) * r0}, q = {cx + cosf(b) * r0, y0, cz + sinf(b) * r0};
        Vec s = {cx + cosf(b) * r1, y1, cz + sinf(b) * r1}, t = {cx + cosf(a) * r1, y1, cz + sinf(a) * r1};
        if (r1 > 0) quad(c, p, q, s, t); else tri(c, p, q, (Vec){cx, y1, cz});
    }
}

// Varies the four versions of each building without a random generator.
static bool pick(int variant, int item, int salt) { return ((variant * 5 + item * 3 + salt) >> 1) & 1; }

static const float PLOT[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};

static rspq_block_t *make_huts(int v)                       // 18 triangles
{
    for (int i = 0; i < 4; i++) {
        if (i == (v + 1) % 4) continue;
        float x = 4 + PLOT[i][0] * 14 + (v + i) % 3, z = 4 + PLOT[i][1] * 14 + (v * 2 + i) % 3;
        walls(x, z, x + 8, z + 8, 4, WOOD.light, WOOD.dark);
        Vec top = {x + 4, 10, z + 4};
        tri(THATCH.light, (Vec){x - 1, 3.5f, z + 9}, (Vec){x + 9, 3.5f, z + 9}, top);
        tri(THATCH.dark, (Vec){x + 9, 3.5f, z - 1}, (Vec){x + 9, 3.5f, z + 9}, top);
    }
    return finish_shape();
}

static rspq_block_t *make_houses(int v)                     // 32 triangles
{
    flat(1, 1, 31, 31, 1.2f, PAL_SAND_DK);
    for (int i = 0; i < 4; i++) {
        float x = 3 + PLOT[i][0] * 14, z = 3 + PLOT[i][1] * 14, h = 6 + (v + i * 2) % 3;
        house(x, z, 12, 11.5f, h, 5, PLASTER, (v + i) % 4 ? TILES : THATCH, pick(v, i, 1));
    }
    window(8, 28.5f, 0.5f, PAL_WOOD_DK);
    return finish_shape();
}

// At most 46 triangles. The plain version, for crowded screens, leaves out
// windows and the walls hidden behind the tile's own front houses: at most 24.
static rspq_block_t *make_dense(int v, bool plain)
{
    flat(0, 0, 32, 32, 1.2f, PAL_STONE_DK);
    for (int i = 0; i < 4; i++) {
        float x = 1 + PLOT[i][0] * 15.5f, z = 1 + PLOT[i][1] * 15.5f;
        if (i == v && i < 3) {
            walls(x + 2, z + 2, x + 12, z + 12, 22, STONE.light, STONE.dark);
            flat(x + 2, z + 2, x + 12, z + 12, 22, PAL_SNOW);
            if (!plain) window(x + 6, z + 12, 15, PAL_WOOD_DK);
            continue;
        }
        float h = 10 + (v + i * 2) % 3;
        Pair wall = pick(v, i, 2) ? STONE : PLASTER;
        if (plain) {
            float x1 = x + 14.5f, z1 = z + 14;
            if (PLOT[i][1]) quad(wall.light, (Vec){x, 0, z1}, (Vec){x1, 0, z1}, (Vec){x1, h, z1}, (Vec){x, h, z1});
            if (PLOT[i][0]) quad(wall.dark, (Vec){x1, 0, z}, (Vec){x1, 0, z1}, (Vec){x1, h, z1}, (Vec){x1, h, z});
            roof_on(x, z, 14.5f, 14, h, 5.5f, wall, TILES, pick(v, i, 3));
            continue;
        }
        house(x, z, 14.5f, 14, h, 5.5f, wall, TILES, pick(v, i, 3));
        window(x + 3, z + 14, 4, PAL_WOOD_DK);
        window(x + 9, z + 14, 4, PAL_WOOD_DK);
    }
    return finish_shape();
}

static rspq_block_t *make_scaffold(void)
{
    flat(2, 2, 30, 30, 1.2f, PAL_SAND_DK);
    for (int i = 0; i < 4; i++) {
        float x = 5 + PLOT[i][0] * 21, z = 5 + PLOT[i][1] * 21;
        walls(x, z, x + 1.5f, z + 1.5f, 17, PAL_WOOD_DK, PAL_WOOD_DK);
    }
    for (int level = 0; level < 2; level++) {
        float y = 7 + level * 7;
        for (int side = 0; side < 2; side++) {
            float at = 5.5f + side * 21;
            quad(PAL_WOOD, (Vec){5, y, at}, (Vec){27, y, at}, (Vec){27, y + 1.4f, at}, (Vec){5, y + 1.4f, at});
            quad(PAL_WOOD, (Vec){at, y, 5}, (Vec){at, y, 27}, (Vec){at, y + 1.4f, 27}, (Vec){at, y + 1.4f, 5});
        }
    }
    return finish_shape();
}

static rspq_block_t *make_forest(void)
{
    static const float AT[8][2] = {{6, 6}, {16, 4}, {26, 7}, {5, 17}, {17, 15}, {27, 18}, {10, 27}, {21, 27}};
    for (int i = 0; i < 8; i++)
        cone(AT[i][0], AT[i][1], 0.5f, 5, 15 + i % 3 * 2, 0, 5,
             (Pair){i & 1 ? PAL_FOREST : PAL_FOREST_LT, PAL_FOREST_DK});
    return finish_shape();
}

static rspq_block_t *make_hills(void)
{
    static const float AT[3][4] = {{11, 10, 11, 9}, {23, 13, 9, 11}, {14, 23, 10, 7}};
    Pair c = {PAL_HILL, PAL_HILL_DK};
    for (int i = 0; i < 3; i++) {
        float x = AT[i][0], z = AT[i][1], r = AT[i][2], h = AT[i][3];
        cone(x, z, 0, r, h * 0.7f, r * 0.65f, 7, c);
        cone(x, z, h * 0.7f, r * 0.65f, h, 0, 7, c);
    }
    return finish_shape();
}

static rspq_block_t *make_mountain(void)
{
    static const float AT[2][4] = {{13, 17, 15, 34}, {23, 10, 11, 25}};
    for (int i = 0; i < 2; i++) {
        float x = AT[i][0], z = AT[i][1], r = AT[i][2], h = AT[i][3];
        cone(x, z, 0, r, h * 0.7f, r * 0.3f, 6, (Pair){PAL_ROCK, PAL_ROCK_DK});
        cone(x, z, h * 0.7f, r * 0.3f, h, 0, 6, (Pair){PAL_SNOW, PAL_STONE});
    }
    return finish_shape();
}

static rspq_block_t *make_field(void)
{
    for (int i = 0; i < 6; i++)
        flat(0, i * TILE / 6, TILE, (i + 1) * TILE / 6, 0.8f, i % 2 ? PAL_FIELD_DK : PAL_FIELD);
    return finish_shape();
}

// Side order: +x, -x, +z, -z, as in the sprite look.
static rspq_block_t *make_river(int mask)
{
    static const Pair LAYER[3] = {{PAL_SAND_DK}, {PAL_RIVER}, {PAL_RIVER_LT}};
    static const float HALF[3] = {7, 5.4f, 2};
    for (int l = 0; l < 3; l++) {
        float a = 16 - HALF[l], b = 16 + HALF[l], y = 1.0f + l * 0.5f;
        uint32_t c = LAYER[l].light;
        flat(a, a, b, b, y, c);
        if (mask & 1) flat(b, a, TILE, b, y, c);
        if (mask & 2) flat(0, a, a, b, y, c);
        if (mask & 4) flat(a, b, b, TILE, y, c);
        if (mask & 8) flat(a, 0, b, a, y, c);
    }
    return finish_shape();
}

// ---- Drawing -------------------------------------------------------------------

static rspq_block_t *buildings[3][4], *plain_dense[4], *rivers[16], *scaffold, *forest, *hills, *mountain, *field;
static T3DMat4FP *matrices[FRAMES];
static T3DVertPacked *ground[FRAMES];
static T3DViewport viewport;
static int frame, matrix_count, ground_verts, building_count;

void view_3d_init(void)
{
    t3d_init((T3DInitParams){0});
    viewport = t3d_viewport_create_buffered(FRAMES);
    for (int i = 0; i < FRAMES; i++) {
        matrices[i] = malloc_uncached(sizeof(T3DMat4FP) * MAX_TILES * 2);
        ground[i] = malloc_uncached(sizeof(T3DVertPacked) * MAX_TILES * 2);
    }
    for (int v = 0; v < 4; v++) {
        buildings[0][v] = make_huts(v);
        buildings[1][v] = make_houses(v);
        buildings[2][v] = make_dense(v, false);
        plain_dense[v] = make_dense(v, true);
    }
    for (int m = 0; m < 16; m++) rivers[m] = make_river(m);
    scaffold = make_scaffold();
    forest = make_forest();
    hills = make_hills();
    mountain = make_mountain();
    field = make_field();
}

static uint32_t mix(uint32_t a, uint32_t b, int t)          // t: 0..3
{
    uint32_t out = 0xFF;
    for (int shift = 0; shift < 24; shift += 8) {
        int ca = a >> shift & 0xFF, cb = b >> shift & 0xFF;
        out |= (uint32_t)(ca + (cb - ca) * t / 3) << (shift + 8);
    }
    return out;
}

// Ground colors vary per corner. Neighbors share corners, so the ground looks
// mottled instead of tiled.
static uint32_t corner_color(Terrain t, int x, int y)
{
    static const uint32_t A[] = {PAL_OCEAN, PAL_SAND, PAL_GRASS_DK, PAL_PLAINS_DK, PAL_GRASS_DK, PAL_HILL_DK, PAL_ROCK_DK};
    static const uint32_t B[] = {PAL_OCEAN, PAL_SAND_DK, PAL_GRASS_LT, PAL_PLAINS, PAL_FOREST_LT, PAL_HILL, PAL_ROCK};
    unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u;
    return mix(A[t], B[t], (h >> 7) & 3);
}

static void ground_quad(const int16_t p[4][2], const uint32_t c[4])
{
    assertf(ground_verts + 4 <= MAX_TILES * 4, "too much ground on screen");
    T3DVertPacked *v = &ground[frame][ground_verts / 2];
    v[0] = (T3DVertPacked){.posA = {p[0][0], 0, p[0][1]}, .rgbaA = c[0], .posB = {p[1][0], 0, p[1][1]}, .rgbaB = c[1]};
    v[1] = (T3DVertPacked){.posA = {p[3][0], 0, p[3][1]}, .rgbaA = c[3], .posB = {p[2][0], 0, p[2][1]}, .rgbaB = c[2]};
    ground_verts += 4;
}

static void add_ground(TileView t, int x, int y)
{
    int16_t x0 = x * 32, z0 = y * 32;
    if (t.terrain == T_OCEAN) {
        // The screen is cleared to ocean, so a tile only adds a ripple.
        int16_t rx = x0 + 6 + ((x * 5 + y * 3) & 7), rz = z0 + 22 - ((x * 3 + y * 7) & 7);
        uint32_t c = PAL_OCEAN_LT << 8 | 0xFF;
        ground_quad((int16_t[4][2]){{rx, rz}, {rx + 1, rz + 1}, {rx + 8, rz - 6}, {rx + 7, rz - 7}},
                    (uint32_t[4]){c, c, c, c});
        return;
    }
    ground_quad((int16_t[4][2]){{x0, z0}, {x0 + 32, z0}, {x0 + 32, z0 + 32}, {x0, z0 + 32}},
                (uint32_t[4]){corner_color(t.terrain, x, y), corner_color(t.terrain, x + 1, y),
                              corner_color(t.terrain, x + 1, y + 1), corner_color(t.terrain, x, y + 1)});
}

static void flush_ground(void)
{
    for (int at = 0; at < ground_verts; at += BATCH) {
        int n = ground_verts - at < BATCH ? ground_verts - at : BATCH;
        t3d_vert_load(&ground[frame][at / 2], 0, n);
        t3d_quad_draw_unindexed(0, n / 4);
        t3d_tri_sync();
    }
}

static void place(rspq_block_t *shape, int x, int y, float height)
{
    assertf(matrix_count < MAX_TILES * 2, "too many shapes on screen");
    T3DMat4FP *m = &matrices[frame][matrix_count++];
    t3d_mat4fp_from_srt(m, (float[3]){1.0f / FINE, height / FINE, 1.0f / FINE},
                        (float[4]){0, 0, 0, 1}, (float[3]){x * TILE, 0, y * TILE});
    t3d_matrix_set(m, true);
    rspq_block_run(shape);
}

static int river_mask(const Scene *s, int x, int y)
{
    static const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    int mask = 0;
    for (int i = 0; i < 4; i++) {
        TileView n = scene_tile(s, x + DX[i], y + DY[i]);
        if (n.river || n.terrain == T_OCEAN) mask |= 1 << i;
    }
    return mask;
}

static void add_objects(const Scene *s, TileView t, int x, int y)
{
    if (t.field) place(field, x, y, 1);
    if (t.river) place(rivers[river_mask(s, x, y)], x, y, 1);
    if (t.density) {
        if (t.build < 0.5f) place(scaffold, x, y, 1);
        else {
            bool plain = t.density == 3 && building_count > CROWDED;
            place(plain ? plain_dense[t.variant] : buildings[t.density - 1][t.variant], x, y,
                  fmaxf(0.05f, t.build * 2 - 1));
        }
    } else if (!t.river) {
        if (t.terrain == T_FOREST) place(forest, x, y, 1);
        if (t.terrain == T_HILLS) place(hills, x, y, 1);
        if (t.terrain == T_MOUNTAIN) place(mountain, x, y, 1);
    }
}

void view_3d_draw(const Scene *s, int zoom)
{
    frame = (frame + 1) % FRAMES;
    matrix_count = ground_verts = building_count = 0;

    float scale = ZOOM[zoom];
    T3DVec3 target = {{(s->cam_x + 0.5f) * TILE, 0, (s->cam_y + 0.5f) * TILE}};
    T3DVec3 eye = {{target.v[0] + 600 * 0.6124f, 600 * 0.5f, target.v[2] + 600 * 0.6124f}};
    float w = VIEW_W / 2 / scale, h = VIEW_H / 2 / scale;
    t3d_viewport_set_ortho(&viewport, -w, w, -h, h, 50, 1150);
    t3d_viewport_look_at(&viewport, &eye, &target, &(T3DVec3){{0, 1, 0}});

    t3d_frame_start();
    t3d_viewport_attach(&viewport);
    t3d_screen_clear_color(RGBA32(PAL_OCEAN >> 16, PAL_OCEAN >> 8 & 0xFF, PAL_OCEAN & 0xFF, 0xFF));
    t3d_screen_clear_depth();
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    rdpq_mode_antialias(AA_NONE);   // the display mode would not show it anyway
    t3d_state_set_drawflags(T3D_FLAG_SHADED | T3D_FLAG_DEPTH | T3D_FLAG_NO_LIGHT);

    // Same rows and columns as the sprite look; tall shapes need extra rows below:
    // mountains, the tallest, reach about 3 rows up.
    int col_c = lroundf(s->cam_x - s->cam_y), row_c = lroundf(s->cam_x + s->cam_y);
    int cols = (int)ceilf(10 / scale) + 1, rows = (int)ceilf(15 / scale) + 1;

    t3d_matrix_push_pos(1);
    T3DMat4FP *world = &matrices[frame][matrix_count++];
    t3d_mat4fp_from_srt(world, (float[3]){1, 1, 1}, (float[4]){0, 0, 0, 1}, (float[3]){0, 0, 0});
    t3d_matrix_set(world, true);
    for (int pass = 0; pass < 2; pass++) {
        for (int row = row_c - rows; row <= row_c + rows + 3; row++)
            for (int col = col_c - cols; col <= col_c + cols; col++) {
                if ((row ^ col) & 1) continue;
                int x = (row + col) / 2, y = (row - col) / 2;
                TileView t = scene_tile(s, x, y);
                if (pass) {
                    add_objects(s, t, x, y);
                    continue;
                }
                building_count += t.density > 0;
                // Finished dense tiles hide their ground, except along the city edge.
                if (!s->stress || t.density < 3) add_ground(t, x, y);
            }
        if (!pass) flush_ground();
    }
    t3d_matrix_pop(1);
    t3d_tri_sync();
}
