// Hearthlands: found a city and watch it spread.
#include <libdragon.h>

#include "rules/game.h"
#include "view/hud.h"
#include "view/map_view.h"
#include "view/playback.h"
#include "view/player.h"

#ifdef AUTOPLAY
#include "autoplay.h"
#endif

#define STICK_THRESHOLD 35
#define MAP_NUMBERS 99999
#define MAX_STEP 0.1f       // seconds; a hitch must not skip ahead

#ifndef AUTOPLAY
static int axis(int stick, bool plus, bool minus)
{
    return (stick > STICK_THRESHOLD || plus) - (stick < -STICK_THRESHOLD || minus);
}

static Input read_input(void)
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
#endif

static Input next_input(void)
{
#ifdef AUTOPLAY
    return autoplay();
#else
    return read_input();
#endif
}

// Shows the finished frame. The self-playing build can also save it as a picture.
static void show_frame(surface_t *frame)
{
#ifdef AUTOPLAY
    rdpq_detach_wait();
    autoplay_capture(frame);
    display_show(frame);
#else
    rdpq_detach_show();
#endif
}

// Waits for Start. How long the player takes picks the map.
static uint32_t title_screen(void)
{
    while (1) {
        uint32_t map_number = TICKS_READ() / 1000 % MAP_NUMBERS + 1;
#ifdef AUTOPLAY
        map_number = 1;
#endif
        bool go = next_input().start;
        surface_t *frame = display_get();
        rdpq_attach(frame, NULL);
        map_view_draw_blank();
        hud_draw_title(map_number);
        show_frame(frame);
        if (go) return map_number;
    }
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

    static Game game, before;
    static Player player;
    static Playback playback;
    bool playing = false;               // the last turn is still being shown
    game_new(&game, title_screen());
    player_start(&player, &game);

    while (1) {
        float dt = display_get_delta_time();
        if (dt > MAX_STEP) dt = MAX_STEP;

        Input in = next_input();
        if (playing) {
            playing = playback_update(&playback, dt, in.b);
        } else if (player_update(&player, &game, in, dt)) {
            before = game;
            game_end_turn(&game);
            playback_start(&playback, &before, &game, player.focus.cam);
            playing = playback_update(&playback, 0, false);
        }

        BuildAnims anims = {0};
        if (playing) playback_anims(&playback, &anims);
        const Game *shown = playing ? playback_game(&playback) : &game;
        Camera cam = playing ? playback_camera(&playback) : player.focus.cam;

        surface_t *frame = display_get();
        rdpq_attach(frame, NULL);
        map_view_draw(shown, cam, player.focus.cursor, player.selected >= 0, &anims);
        hud_draw(shown, player.focus.cursor, playing ? "B:skip" : player_hint(&player, &game));
        show_frame(frame);
#ifdef AUTOPLAY
        autoplay_log(game.turn);
#endif
    }
}
