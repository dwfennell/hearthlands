// Hearthlands: found a city and watch it spread.
#include <libdragon.h>

#include "rules/game.h"
#include "view/hud.h"
#include "view/map_view.h"
#include "view/player.h"

#ifdef AUTOPLAY
#include "autoplay.h"
#endif

#define STICK_THRESHOLD 35
#define MAX_STEP 0.1f       // seconds; a hitch must not skip ahead

static int axis(int stick, bool plus, bool minus)
{
    return (stick > STICK_THRESHOLD || plus) - (stick < -STICK_THRESHOLD || minus);
}

__attribute__((unused)) static Input read_input(void)     // autoplay replaces it
{
    joypad_poll();
    joypad_buttons_t pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    joypad_buttons_t held = joypad_get_buttons_held(JOYPAD_PORT_1);
    joypad_inputs_t in = joypad_get_inputs(JOYPAD_PORT_1);
    return (Input){
        .dir = {axis(in.stick_x, held.d_right, held.d_left), axis(-in.stick_y, held.d_down, held.d_up)},
        .pan = {held.c_right - held.c_left, held.c_down - held.c_up},
        .a = pressed.a, .b = pressed.b, .r = pressed.r, .start = pressed.start,
    };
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
    static Player player;
    game_new(&game, 1);
    player_start(&player, &game);

    while (1) {
        float dt = display_get_delta_time();
        if (dt > MAX_STEP) dt = MAX_STEP;

#ifdef AUTOPLAY
        Input in = autoplay();
#else
        Input in = read_input();
#endif
        if (player_update(&player, &game, in, dt)) game_end_turn(&game);

        rdpq_attach(display_get(), NULL);
        map_view_draw(&game, player.focus.cam, player.focus.cursor, player.selected >= 0, NULL);
        hud_draw(&game, player.focus.cursor, player_hint(&player, &game));
        rdpq_detach_show();
#ifdef AUTOPLAY
        autoplay_log_speed();
#endif
    }
}
