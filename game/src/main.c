// Hearthlands: found a city and watch it spread.
#include <libdragon.h>

#include "rules/map.h"
#include "view/controls.h"
#include "view/hud.h"
#include "view/map_view.h"

#ifdef AUTOPLAY
#include "autoplay.h"
#endif

#define STICK_THRESHOLD 35
#define MAX_STEP 0.1f       // seconds; a hitch must not skip ahead

static int axis(int stick, bool plus, bool minus)
{
    return (stick > STICK_THRESHOLD || plus) - (stick < -STICK_THRESHOLD || minus);
}

int main(void)
{
    debug_init_usblog();
    debug_init_emulog();
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE);
    dfs_init(DFS_DEFAULT_LOCATION);
    rdpq_init();
    joypad_init();
    hud_init();
    map_view_init();

    static Game game;
    static Focus focus;
    static Stepper stepper;
    map_generate(&game, 1);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) game.tiles[y][x].seen = 1;
    game.turn = 1;
    focus_set(&focus, map_start(&game));

    while (1) {
        float dt = display_get_delta_time();
        if (dt > MAX_STEP) dt = MAX_STEP;

        joypad_poll();
        joypad_buttons_t pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);
        joypad_buttons_t held = joypad_get_buttons_held(JOYPAD_PORT_1);
        joypad_inputs_t in = joypad_get_inputs(JOYPAD_PORT_1);
        Point dir = {axis(in.stick_x, held.d_right, held.d_left), axis(-in.stick_y, held.d_down, held.d_up)};
        Point pan = {held.c_right - held.c_left, held.c_down - held.c_up};
#ifdef AUTOPLAY
        autoplay(&pressed, &dir, &pan);
#endif

        Point step = screen_to_map(stepper_update(&stepper, dir, dt));
        if (step.x || step.y) focus_move(&focus, (Point){focus.cursor.x + step.x, focus.cursor.y + step.y});
        focus_update(&focus, pan, dt);

        rdpq_attach(display_get(), NULL);
        map_view_draw(&game, focus.cam, focus.cursor, NULL);
        hud_draw(&game, focus.cursor, "");
        rdpq_detach_show();
#ifdef AUTOPLAY
        autoplay_log_speed();
#endif
    }
}
