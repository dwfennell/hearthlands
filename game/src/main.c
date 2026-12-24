// Hearthlands: found a city, watch it spread, and hold it against your rivals.
#include <libdragon.h>

#include "n64/save.h"
#include "n64/sound.h"
#include "rules/game.h"
#include "view/hud.h"
#include "view/map_view.h"
#include "view/playback.h"
#include "view/player.h"
#include "view/title.h"

#ifdef AUTOPLAY
#include "autoplay.h"
#else
#define autoplay_world(g) ((void)0)
#define autoplay_step(phase, ticks) ((void)0)
#define autoplay_part(part) ((void)0)
#define autoplay_save(ticks) ((void)(ticks))
#endif

#define STICK_THRESHOLD 35
#define MAX_STEP 0.1f               // seconds; a hitch must not skip ahead
#define TURN_BUDGET_US 7000         // of each frame, for thinking
#define TITLE_VISIT 7.0f            // seconds at each city behind the title
#define TITLE_TURN 0.7f             // seconds between turns there

static Game game, before;
static Player player;
static Playback playback;
static Motion motion;
static TurnWork work;
static Slots slots;
static int slot;                    // where this game is saved

// --- Input ---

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
        .l = pressed.l, .z = pressed.z, .hurry = held.b || held.start,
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

static float frame_time(void)
{
    float dt = display_get_delta_time();
    return dt > MAX_STEP ? MAX_STEP : dt;
}

// Shows the finished frame. The self-playing build can also save it as a picture.
static void show_frame(surface_t *frame)
{
#ifdef AUTOPLAY
    autoplay_part(PART_TEXT);
    rdpq_detach_wait();
    autoplay_part(PART_WAIT);
    autoplay_capture(frame);
    display_show(frame);
    autoplay_log(game.turn);
#else
    rdpq_detach_show();
#endif
    sound_poll();
}

// --- Thinking ---

// Works on the turn until this frame's share is used up, or until something
// moves in the picture. False once the turn is over.
static bool think(Camera cam, bool watch)
{
    uint32_t start = TICKS_READ();
    while (TICKS_TO_US(TICKS_SINCE(start)) < TURN_BUDGET_US) {
        int phase = work.phase;
        uint32_t step = TICKS_READ();
        (void)step;
        bool more = turn_step(&game, &work);
        autoplay_step(phase, TICKS_SINCE(step));
        if (phase == TURN_RIVALS && work.phase > TURN_RIVALS) before = game;       // for showing what the cities do
        if (!more) return false;
        if (work.phase > TURN_RIVALS || !watch) continue;
        motion_update(&motion, &game, 0);
        if (motion_busy(&motion, &game, cam)) break;
    }
    return true;
}

// --- The title, over a world of rivals ---

static void reveal(Game *g)
{
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) g->tiles[y][x].seen |= 1, g->tiles[y][x].visible |= 1;
}

static void start_world(void)
{
    game_setup(&game, TICKS_READ() / 1000 % MAP_NUMBERS + 1, MAX_PLAYERS, 1);
    game.players[0].human = 0;
    reveal(&game);
    motion_reset(&motion, &game);
    turn_start(&game, &work);
}

static void title_screen(void)
{
    Title title;
    SlotInfo saved[SLOTS];
    for (int i = 0; i < SLOTS; i++) saved[i] = slots_info(&slots, i);
    title_start(&title, saved, slots_newest(&slots), TICKS_READ() / 1000 % MAP_NUMBERS + 1);
    start_world();
    Camera cam = {MAP_SIZE / 2, MAP_SIZE / 2}, goal = cam;
    float visit = 0, rest = 0;
    int city = 0;
    bool thinking = true;
    while (1) {
        float dt = frame_time();
        TitleChoice choice = title_update(&title, next_input(), TICKS_READ() / 7, dt);
#ifdef AUTOPLAY
        // Always a new game, in the first slot.
        if (choice == TITLE_CONTINUE) title_open(&title, PAGE_SETUP), choice = TITLE_WAITING;
        if (choice == TITLE_NEW || title.page == PAGE_REPLACE) choice = TITLE_NEW, title.slot = 0;
#endif
        if (choice != TITLE_WAITING) slot = title.slot;
        if (choice == TITLE_CONTINUE && slots_read(&slots, slot, &game)) return;
#ifdef AUTOPLAY
        title.map = AUTO_MAP, title.difficulty = 0, title.world = AUTO_WORLD;
#endif
        if (choice == TITLE_NEW) { GameSetup setup = title_game(&title); game_setup_with(&game, &setup); return; }

        if (thinking) thinking = think(cam, false);
        else if ((rest += dt) > TITLE_TURN) {
            if (game.win_kind != WIN_NONE) start_world();
            turn_start(&game, &work);
            thinking = true;
            rest = 0;
        }
        reveal(&game);
        if ((visit -= dt) < 0 && game.city_count) {
            city = (city + 5) % game.city_count;
            goal = (Camera){game.cities[city].center.x, game.cities[city].center.y};
            visit = TITLE_VISIT;
        }
        float share = dt * 0.8f;
        cam.x += (goal.x - cam.x) * share;
        cam.y += (goal.y - cam.y) * share;
        motion_update(&motion, &game, dt);

        surface_t *frame = display_get();
        rdpq_attach(frame, NULL);
        map_view_draw(&(MapPicture){.game = &game, .motion = &motion, .cam = cam, .selected = -1, .hide_cursor = true});
        hud_draw_title(&title);
        show_frame(frame);
    }
}

// --- Playing ---

static void event_sounds(const Game *g)
{
    int from = g->event_count < motion.events ? 0 : motion.events;
    for (int i = from; i < g->event_count; i++) {
        const Event *e = &g->events[i];
        bool mine = e->who == 0, on_me = e->other == 0, visible = g->tiles[e->at.y][e->at.x].visible & 1;
        if (e->kind == EVENT_FIGHT && visible) sound_play(SOUND_FIGHT);
        if (e->kind == EVENT_SHOT && visible) sound_play(SOUND_SHOT);
        if (e->kind == EVENT_CAPTURE && (mine || on_me)) sound_play(mine ? SOUND_HORN : SOUND_LOST);
        if (e->kind == EVENT_WAR && (mine || on_me)) sound_play(SOUND_HORN);
        if (e->kind == EVENT_TECH && mine) sound_play(SOUND_LEARN);
        if (e->kind == EVENT_FOUNDED && mine) sound_play(SOUND_FOUND);
    }
}

static void input_sounds(Input in, Point cursor_before, int row_before)
{
    Point now = player.focus.cursor;
    if (in.a || in.l || in.r) sound_play(SOUND_SELECT);
    else if (in.b) sound_play(SOUND_BACK);
    else if (now.x != cursor_before.x || now.y != cursor_before.y || player.menu.at != row_before) sound_play(SOUND_STEP);
}

// Looks at the last thing that happened to the player.
static void look_at_trouble(float dt)
{
    for (int i = game.event_count - 1; i >= 0; i--) {
        const Event *e = &game.events[i];
        bool trouble = e->kind == EVENT_FIGHT || e->kind == EVENT_SHOT || e->kind == EVENT_CAPTURE;
        if (!trouble || e->other != 0) continue;
        player.focus.panned = true;
        player.focus.cam.x += (e->at.x - player.focus.cam.x) * dt * 8;
        player.focus.cam.y += (e->at.y - player.focus.cam.y) * dt * 8;
        return;
    }
}

static void save(void)
{
    uint32_t start = TICKS_READ();
    if (!slots_write(&slots, slot, &game)) player_tell(&player, "No room to save. Your last save is kept.");
    autoplay_save(TICKS_SINCE(start));
}

typedef enum { PLAYING, RIVALS_MOVE, CITIES_GROW } Stage;

static void play(void)
{
    Stage stage = PLAYING;
    player_start(&player, &game);
    motion_reset(&motion, &game);
    save();

    while (!player.quit) {
        float dt = frame_time();
        Input in = next_input();
        autoplay_world(&game);
        autoplay_part(-1);
        if (stage == PLAYING) {
            Point cursor = player.focus.cursor;
            int row = player.menu.at;
            if (player_update(&player, &game, in, dt)) {
                sound_play(SOUND_TURN);
                turn_start(&game, &work);
                stage = RIVALS_MOVE;
            } else input_sounds(in, cursor, row);
        } else if (stage == RIVALS_MOVE) {
            look_at_trouble(dt);
            bool wait = work.phase <= TURN_RIVALS && !in.hurry && motion_busy(&motion, &game, player.focus.cam);
            if (!wait && !think(player.focus.cam, !in.hurry)) {
                player.focus.panned = false;
                playback_start(&playback, &before, &game, player.focus.cam);
                stage = CITIES_GROW;
            }
        } else {
            int built = playback.applied;
            if (!playback_update(&playback, dt, in.b || in.hurry)) {
                stage = PLAYING;
                player_news(&player, &game);
                save();
            } else if (playback.applied > built) sound_play(SOUND_BUILD);
        }

        BuildAnims anims = {0};
        if (stage == CITIES_GROW) playback_anims(&playback, &anims);
        bool cities_working = stage == RIVALS_MOVE && work.phase > TURN_RIVALS;
        const Game *shown = stage == CITIES_GROW ? playback_game(&playback) : cities_working ? &before : &game;
        Camera cam = stage == CITIES_GROW ? playback_camera(&playback) : player.focus.cam;
        event_sounds(shown);
        motion_update(&motion, shown, dt);

        autoplay_part(PART_THINK);
        surface_t *frame = display_get();
        rdpq_attach(frame, NULL);
        autoplay_part(-1);
        map_view_draw(&(MapPicture){.game = shown, .motion = &motion, .anims = &anims, .cam = cam,
                                    .cursor = player.focus.cursor, .selected = stage == PLAYING ? player.selected : -1,
                                    .hide_cursor = stage != PLAYING});
        autoplay_part(PART_MAP);
        hud_draw(shown, &player, &game, cam, stage == PLAYING ? NULL : stage == CITIES_GROW ? "Your lands grow...  B:skip" : "Rivals move...  B:hurry");
        show_frame(frame);
    }
    save();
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
    slots_open(&slots, save_memory(), &before);
    sound_init();
    while (1) {
        title_screen();
        play();
    }
}
