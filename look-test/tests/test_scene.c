// Mac-side tests for the shared scene. Run with: make -C look-test test
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../src/scene.h"

static int failures, current_failed;
#define CHECK(cond) do { if (!(cond)) { \
    printf("  %s:%d: %s\n", __FILE__, __LINE__, #cond); current_failed = 1; } } while (0)

typedef struct { TileView t[SCENE_SIZE][SCENE_SIZE]; } Snapshot;

static Snapshot snap(const Scene *s)
{
    Snapshot out;
    memset(&out, 0, sizeof out);
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++)
            out.t[y][x] = scene_tile(s, x, y);
    return out;
}

static bool same_tile(TileView a, TileView b)
{
    return a.terrain == b.terrain && a.river == b.river && a.field == b.field &&
           a.density == b.density && a.variant == b.variant && fabsf(a.build - b.build) < 0.01f;
}

static bool same(const Snapshot *a, const Snapshot *b)
{
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++)
            if (!same_tile(a->t[y][x], b->t[y][x])) return false;
    return true;
}

// Plays one full cycle a growth step at a time, calling fn at each step.
// Leaves the scene on the finished city, before it loops.
static int play(Scene *s, void (*fn)(const Snapshot *prev, const Snapshot *now))
{
    int steps = 0, last = scene_city_tiles(s);
    Snapshot prev = snap(s);
    for (;;) {
        Scene saved = *s;
        scene_update(s, STEP_SECONDS);
        if (scene_city_tiles(s) < last) { *s = saved; return steps; }
        last = scene_city_tiles(s);
        Snapshot now = snap(s);
        if (fn) fn(&prev, &now);
        prev = now;
        if (++steps > 500) { CHECK(!"never loops"); return steps; }
    }
}

static void starts_with_one_hut(void)
{
    Scene s; scene_init(&s);
    CHECK(scene_city_tiles(&s) == 1);
}

static void grows_to_about_forty(void)
{
    Scene s; scene_init(&s);
    play(&s, NULL);
    int n = scene_city_tiles(&s), seen[4] = {0};
    CHECK(n >= 38 && n <= 42);
    Snapshot f = snap(&s);
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++) seen[f.t[y][x].density]++;
    CHECK(seen[1] > 0); CHECK(seen[2] > 0); CHECK(seen[3] > 0);
}

static void check_dry(const Snapshot *prev, const Snapshot *now)
{
    (void)prev;
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++)
            if (now->t[y][x].density)
                CHECK(now->t[y][x].terrain != T_OCEAN && now->t[y][x].terrain != T_MOUNTAIN);
}
static void never_builds_on_water_or_mountain(void)
{
    Scene s; scene_init(&s);
    CHECK(play(&s, check_dry) > 40);
}

static int flood(const Snapshot *f, bool seen[SCENE_SIZE][SCENE_SIZE], int x, int y)
{
    if (x < 0 || y < 0 || x >= SCENE_SIZE || y >= SCENE_SIZE) return 0;
    if (seen[y][x] || !f->t[y][x].density) return 0;
    seen[y][x] = true;
    return 1 + flood(f, seen, x + 1, y) + flood(f, seen, x - 1, y)
             + flood(f, seen, x, y + 1) + flood(f, seen, x, y - 1);
}
static void check_connected(const Snapshot *prev, const Snapshot *now)
{
    (void)prev;
    bool seen[SCENE_SIZE][SCENE_SIZE] = {{0}};
    int total = 0, reached = 0;
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++)
            if (now->t[y][x].density) { total++; if (!reached) reached = flood(now, seen, x, y); }
    CHECK(total == reached);
}
static void city_stays_connected(void)
{
    Scene s; scene_init(&s);
    CHECK(play(&s, check_connected) > 40);
}

static void map_has_every_feature(void)
{
    Scene s; scene_init(&s);
    int count[T_MOUNTAIN + 1] = {0}, river = 0;
    Snapshot f = snap(&s);
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++) { count[f.t[y][x].terrain]++; river += f.t[y][x].river; }
    CHECK(count[T_COAST] > 0); CHECK(count[T_HILLS] > 0); CHECK(count[T_FOREST] > 0);
    CHECK(river >= 8);
}

static int new_farmable, new_were_fields;
static bool farmable(TileView t) { return t.terrain == T_GRASS || t.terrain == T_PLAINS; }
static void check_fields(const Snapshot *prev, const Snapshot *now)
{
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++) {
            TileView t = now->t[y][x];
            if (t.field) {
                bool near_city = false;
                for (int v = y - 2; v <= y + 2; v++)
                    for (int u = x - 2; u <= x + 2; u++)
                        if (u >= 0 && v >= 0 && u < SCENE_SIZE && v < SCENE_SIZE && now->t[v][u].density)
                            near_city = true;
                CHECK(t.density == 0); CHECK(farmable(t)); CHECK(near_city);
            }
            if (t.density && !prev->t[y][x].density && farmable(t)) {
                new_farmable++;
                new_were_fields += prev->t[y][x].field;
            }
        }
}
static void fields_lead_houses(void)
{
    Scene s; scene_init(&s);
    new_farmable = new_were_fields = 0;
    play(&s, check_fields);
    CHECK(new_farmable > 10);
    CHECK(new_were_fields * 2 > new_farmable);
}

static void build_progress(void)
{
    Scene s; scene_init(&s);
    scene_update(&s, STEP_SECONDS);
    int bx = -1, by = -1;
    for (int y = 0; y < SCENE_SIZE; y++)
        for (int x = 0; x < SCENE_SIZE; x++)
            if (scene_tile(&s, x, y).density && scene_tile(&s, x, y).build < 0.05f) { bx = x; by = y; }
    CHECK(bx >= 0);
    scene_update(&s, BUILD_SECONDS / 2);
    CHECK(fabsf(scene_tile(&s, bx, by).build - 0.5f) < 0.05f);
    scene_update(&s, BUILD_SECONDS / 2 + 0.01f);
    CHECK(scene_tile(&s, bx, by).build == 1.0f);
}

static void loops_cleanly(void)
{
    Scene s; scene_init(&s);
    Snapshot first = snap(&s);
    play(&s, NULL);
    Snapshot full = snap(&s);
    CHECK(!same(&first, &full));
    // Small steps, so the first frame after the loop is right at the start.
    int guard = 0;
    while (scene_city_tiles(&s) > 1 && guard++ < 2000) scene_update(&s, 0.01f);
    Snapshot again = snap(&s);
    CHECK(same(&first, &again));
}

static void pause_freezes_time(void)
{
    Scene s; scene_init(&s);
    scene_update(&s, 10.0f);
    Snapshot before = snap(&s);
    s.paused = true;
    scene_update(&s, 5.0f);
    Snapshot after = snap(&s);
    CHECK(same(&before, &after));
}

static void stress_fills_everything(void)
{
    Scene s; scene_init(&s);
    s.stress = true;
    for (int y = -40; y <= 40; y++)
        for (int x = -40; x <= 40; x++) {
            TileView t = scene_tile(&s, x, y);
            CHECK(t.density == 3 && t.build == 1.0f);
        }
}

static void stress_resumes(void)
{
    Scene s; scene_init(&s);
    scene_update(&s, 10.0f);
    Snapshot before = snap(&s);
    s.stress = true;
    scene_update(&s, 20.0f);
    s.stress = false;
    Snapshot after = snap(&s);
    CHECK(same(&before, &after));
}

static void scroll_is_clamped(void)
{
    Scene s; scene_init(&s);
    scene_scroll(&s, 999, -999);
    CHECK(s.cam_x == 15); CHECK(s.cam_y == 0);
}

static void outside_map_is_ocean(void)
{
    Scene s; scene_init(&s);
    CHECK(scene_tile(&s, -1, 0).terrain == T_OCEAN);
    CHECK(scene_tile(&s, 0, SCENE_SIZE).terrain == T_OCEAN);
    CHECK(scene_tile(&s, -1, 0).density == 0);
}

#define RUN(t) do { current_failed = 0; t(); \
    printf("%s %s\n", current_failed ? "FAIL" : "ok  ", #t); failures += current_failed; total++; } while (0)

int main(void)
{
    int total = 0;
    RUN(starts_with_one_hut); RUN(grows_to_about_forty); RUN(never_builds_on_water_or_mountain);
    RUN(city_stays_connected); RUN(map_has_every_feature); RUN(fields_lead_houses);
    RUN(build_progress); RUN(loops_cleanly); RUN(pause_freezes_time);
    RUN(stress_fills_everything); RUN(stress_resumes); RUN(scroll_is_clamped); RUN(outside_map_is_ocean);
    printf("%d passed, %d failed\n", total - failures, failures);
    return failures != 0;
}
