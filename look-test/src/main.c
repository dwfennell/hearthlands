// Look test: one growing city, drawn as angled sprites or as simple 3D.
#include <libdragon.h>
#include <math.h>

#include "scene.h"
#include "view_3d.h"
#include "view_sprites.h"

#ifdef AUTOPLAY
#include "autoplay.h"
#endif

#define FONT_ID 1
#define MARGIN 16           // TVs can hide the edges of the picture
#define STICK_DEAD_ZONE 8
#define STICK_FULL 60.0f
#define SCROLL_SPEED 8.0f   // tiles per second
#define MAX_STEP 0.1f       // seconds; a hitch must not skip ahead
#define TIMING_FRAMES 60

typedef struct {
    float ms[TIMING_FRAMES];
    int next, count;
    uint32_t last_ticks;
    float since_log;
} Timing;

static void timing_reset(Timing *t) { *t = (Timing){.last_ticks = TICKS_READ()}; }

static void timing_frame(Timing *t)
{
    uint32_t now = TICKS_READ();
    float ms = TICKS_DISTANCE(t->last_ticks, now) * 1000.0f / TICKS_PER_SECOND;
    t->last_ticks = now;
    t->since_log += ms / 1000;
    t->ms[t->next] = ms;
    t->next = (t->next + 1) % TIMING_FRAMES;
    if (t->count < TIMING_FRAMES) t->count++;
}

static void timing_read(const Timing *t, float *fps, float *worst_ms)
{
    float total = 0;
    *worst_ms = 0;
    for (int i = 0; i < t->count; i++) {
        total += t->ms[i];
        *worst_ms = fmaxf(*worst_ms, t->ms[i]);
    }
    *fps = total > 0 ? t->count * 1000 / total : 0;
}

static float stick_axis(int raw)
{
    if (abs(raw) < STICK_DEAD_ZONE) return 0;
    return fmaxf(-1, fminf(1, raw / STICK_FULL));
}

int main(void)
{
    debug_init_usblog();
    debug_init_emulog();
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE);
    dfs_init(DFS_DEFAULT_LOCATION);
    rdpq_init();
    joypad_init();
    rdpq_font_t *font = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO);
    rdpq_font_style(font, 0, &(rdpq_fontstyle_t){
        .color = RGBA32(255, 255, 255, 255), .outline_color = RGBA32(0, 0, 0, 255)});
    rdpq_text_register_font(FONT_ID, font);
    view_sprites_init();
    view_3d_init();

    static Scene scene;
    static Timing timing;
    bool in_3d = false;
    int zoom = 0;
    scene_init(&scene);
    timing_reset(&timing);

    while (1) {
        float dt = fminf(display_get_delta_time(), MAX_STEP);

        // With no controller these all read as zero, so the demo just plays.
        joypad_poll();
        joypad_buttons_t pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);
        joypad_inputs_t in = joypad_get_inputs(JOYPAD_PORT_1);
#ifdef AUTOPLAY
        autoplay(&pressed, &in);
#endif
        if (pressed.a) scene.paused = !scene.paused;
        if (pressed.c_up && in_3d && zoom < VIEW_3D_ZOOMS - 1) zoom++;
        if (pressed.c_down && in_3d && zoom > 0) zoom--;
        if (pressed.l) in_3d = !in_3d;
        if (pressed.z) scene.stress = !scene.stress;
        if (pressed.l || pressed.z || pressed.c_up || pressed.c_down) timing_reset(&timing);

        // Screen right is +x -y on the map; screen down is +x +y.
        float right = stick_axis(in.stick_x) * SCROLL_SPEED * dt;
        float down = -stick_axis(in.stick_y) * SCROLL_SPEED * dt;
        scene_scroll(&scene, (right + down) / 2, (down - right) / 2);
        scene_update(&scene, dt);

        rdpq_attach(display_get(), display_get_zbuf());
        if (in_3d) view_3d_draw(&scene, zoom);
        else view_sprites_draw(&scene);

        timing_frame(&timing);
        const char *name = in_3d ? "3D" : "SPRITES";
        rdpq_text_print(NULL, FONT_ID, MARGIN, MARGIN + 8, name);
        if (scene.stress) {
            float fps, worst;
            timing_read(&timing, &fps, &worst);
            rdpq_text_printf(NULL, FONT_ID, MARGIN, MARGIN + 20, "%.1f fps  worst %.1f ms", fps, worst);
            if (timing.since_log >= 1) {
                timing.since_log = 0;
                debugf("look=%s zoom=%d fps=%.1f worst_ms=%.1f\n", name, zoom, fps, worst);
            }
        }
        rdpq_text_print(NULL, FONT_ID, MARGIN, 240 - MARGIN,
                        in_3d ? "L:look A:pause Z:stress C:zoom" : "L:look A:pause Z:stress");
        rdpq_detach_show();
    }
}
