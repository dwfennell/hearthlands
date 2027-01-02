// Posterity: found a city, watch it spread, and hold it against your rivals.
#include <libdragon.h>

#include "n64/save.h"
#include "n64/sound.h"
#include "rules/ai.h"
#include "rules/map.h"
#include "rules/game.h"
#include "view/hud.h"
#include "view/map_view.h"
#include "view/playback.h"
#include "view/seats.h"
#include "view/settings.h"
#include "view/tips.h"
#include "view/title.h"

#ifdef AUTOPLAY
#include "autoplay.h"
#else
#define autoplay_world(g, p) ((void)0)
#define autoplay_step(phase, thought, ticks) ((void)0)
#define autoplay_part(part) ((void)0)
#define autoplay_save(ticks) ((void)(ticks))
#endif

#define STICK_THRESHOLD 35
#define MAX_STEP 0.1f               // seconds; a hitch must not skip ahead
#define TURN_BUDGET_US 7000         // of each frame, for thinking
#define TITLE_VISIT 7.0f            // seconds at each city behind the title
#define TITLE_TURN 0.7f             // seconds between turns there

static Game game, before;
static Seats seats;
static Playback playback;
static Motion motion;
static TurnWork work;
static Slots slots;
static int slot;                    // where this game is saved

// --- Input ---

// Everyone can plug in their own controller, or pass the first one around.
static bool own_controller(int player) { return joypad_is_connected(JOYPAD_PORT_1 + player); }

#ifndef AUTOPLAY
static int axis(int stick, bool plus, bool minus)
{
    return (stick > STICK_THRESHOLD || plus) - (stick < -STICK_THRESHOLD || minus);
}

// Whoever's turn begins can take it with their own controller or with the first:
// the one that pressed A counts until the next pass. passing_to: that player, or -1.
static Input read_input(int passing_to)
{
    static joypad_port_t port = JOYPAD_PORT_1;
    joypad_poll();
    if (passing_to >= 0) {
        joypad_port_t own = JOYPAD_PORT_1 + passing_to;
        port = joypad_get_buttons_pressed(own).a ? own : JOYPAD_PORT_1;
    }
    joypad_buttons_t pressed = joypad_get_buttons_pressed(port);
    joypad_buttons_t held = joypad_get_buttons_held(port);
    joypad_inputs_t in = joypad_get_inputs(port);
    return (Input){
        .dir = {axis(in.stick_x, held.d_right, held.d_left), axis(-in.stick_y, held.d_down, held.d_up)},
        .pad = {held.d_right - held.d_left, held.d_down - held.d_up},
        .pan = {held.c_right - held.c_left, held.c_down - held.c_up},
        .a = pressed.a, .b = pressed.b, .r = pressed.r, .start = pressed.start,
        .l = pressed.l, .z = pressed.z, .hurry = held.b || held.start,
    };
}
#endif

static Input next_input(int passing_to)
{
#ifdef AUTOPLAY
    (void)passing_to;
    return autoplay();
#else
    return read_input(passing_to);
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
        int thought = phase == TURN_RIVALS && work.ready ? ai_phase() : AI_PHASES;
        (void)thought;
        bool more = turn_step(&game, &work);
        autoplay_step(phase, thought, TICKS_SINCE(step));
        if (phase == TURN_RIVALS && work.phase > TURN_RIVALS) before = game;       // for showing what the cities do
        if (!more) return false;
        if (work.phase > TURN_RIVALS || !watch) continue;
        motion_update(&motion, &game, 0);
        if (motion_busy(&motion, &game, cam)) break;
    }
    return true;
}

#ifdef AUTO_BENCH
#include "bench.h"
#endif
#ifdef AUTO_REPORT
#include "report.h"
#endif

// --- The title, over a world of rivals ---

static void reveal(Game *g)
{
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) g->tiles[y][x].seen |= 1, g->tiles[y][x].visible |= 1;
}

static void start_world(void)
{
    game_setup(&game, TICKS_READ() / 1000 % MAP_NUMBERS + 1, MAX_PLAYERS, 1);
    game.players[0].human = 0;
    reveal(&game);
    map_view_new_map(&game);
    motion_reset(&motion, &game);
    turn_start(&game, &work);
}

static void list_saves(SlotInfo saved[SLOTS])
{
    for (int i = 0; i < SLOTS; i++) saved[i] = slots_info(&slots, i);
}

static void title_screen(void)
{
    Title title;
    SlotInfo saved[SLOTS];
    list_saves(saved);
    title_start(&title, saved, slots_newest(&slots), TICKS_READ() / 1000 % MAP_NUMBERS + 1);
    start_world();
    Camera cam = {map_size / 2, map_size / 2}, goal = cam;
    float visit = 0, rest = 0;
    int city = 0;
    bool thinking = true;
    while (1) {
        float dt = frame_time();
#ifdef AUTOPLAY
        if (title.page == PAGE_GAMES && TICKS_READ() > TICKS_FROM_MS(13000)) title_open(&title, PAGE_SETUP);     // after its picture
#endif
        TitleChoice choice = title_update(&title, next_input(0), TICKS_READ() / 7, dt);
#ifdef AUTOPLAY
        // Always a new game, in the first slot.
        if (choice == TITLE_NEW || title.page == PAGE_REPLACE) choice = TITLE_NEW, title.slot = 0;
#endif
        if (choice != TITLE_WAITING) slot = title.slot;
        if (choice == TITLE_DELETE) {
            slots_delete(&slots, title.slot);       // if that fails, the game is still in the list
            list_saves(saved);
            title_saves(&title, saved, slots_newest(&slots));
        }
        if (choice == TITLE_CONTINUE) {
            if (slots_read(&slots, slot, &game)) return;
            start_world();                          // it cannot be read, and what was behind the title is gone
            thinking = true;
        }
#ifdef AUTOPLAY
        title.map = AUTO_MAP, title.difficulty = 0, title.world = AUTO_WORLD, title.size = AUTO_SIZE;
        if (choice == TITLE_NEW) title.people[0] = ANYONE;
#endif
        if (choice == TITLE_NEW) { GameSetup setup = title_game(&title); game_setup_with(&game, &setup); tips_start(); return; }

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
        map_view_draw(&(MapPicture){.game = &game, .motion = &motion, .cam = cam, .selected = -1, .hide_cursor = true, .no_borders = true});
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
        bool mine = e->who == g->now, on_me = e->other == g->now, visible = g->tiles[e->at.y][e->at.x].visible >> g->now & 1;
        if (e->kind == EVENT_FIGHT && visible) sound_play(SOUND_FIGHT);
        if (e->kind == EVENT_SHOT && visible) sound_play(SOUND_SHOT);
        if (e->kind == EVENT_CAPTURE && (mine || on_me)) sound_play(mine ? SOUND_HORN : SOUND_LOST);
        if (e->kind == EVENT_WAR && (mine || on_me)) sound_play(SOUND_HORN);
        if (e->kind == EVENT_TECH && mine) sound_play(SOUND_LEARN);
        if (e->kind == EVENT_FOUNDED && mine) sound_play(SOUND_FOUND);
    }
}

static AimLook aim_look(Aim aim)
{
    return aim.kind == AIM_NONE ? LOOK_NONE : aim.kind == AIM_ATTACK ? LOOK_ATTACK : aim.kind >= AIM_FAR ? LOOK_CANNOT : LOOK_GO;
}

static void input_sounds(const Player *p, Input in, Point cursor_before, const Plan *plan_before, int row_before)
{
    Point now = p->focus.cursor;
    if (in.a || in.l || in.r) sound_play(SOUND_SELECT);
    else if (in.b) sound_play(SOUND_BACK);
    else if (now.x != cursor_before.x || now.y != cursor_before.y || memcmp(&p->plan, plan_before, sizeof p->plan) || p->menu.at != row_before) sound_play(SOUND_STEP);
}

// Looks at the last thing that happened to the player.
static void look_at_trouble(Focus *focus, float dt)
{
    for (int i = game.event_count - 1; i >= 0; i--) {
        const Event *e = &game.events[i];
        bool trouble = e->kind == EVENT_FIGHT || e->kind == EVENT_SHOT || e->kind == EVENT_CAPTURE;
        if (!trouble || e->other != game.now) continue;
        focus->panned = true;
        focus->cam.x += (e->at.x - focus->cam.x) * dt * 8;
        focus->cam.y += (e->at.y - focus->cam.y) * dt * 8;
        return;
    }
}

static void save(void)
{
    uint32_t start = TICKS_READ();
    if (!slots_write(&slots, slot, &game)) player_tell(&seats.people[game.now], "Could not save. Your last save is kept.");
    autoplay_save(TICKS_SINCE(start));
}

// With several people the map is hidden until the next one is ready.
typedef enum { PLAYING, RIVALS_MOVE, PASSING, CITIES_GROW } Stage;

static void play(void)
{
    seats_start(&seats, &game);
    before = game;
    map_view_new_map(&game);
    motion_reset(&motion, &game);
    Stage stage = game_people(&game) > 1 ? PASSING : PLAYING;
    save();

    while (1) {
        float dt = frame_time();
        Input in = next_input(stage == PASSING ? game.now : -1);
        Player *player = &seats.people[game.now];
        autoplay_world(&game, player);
        autoplay_part(-1);
        bool shared = game_people(&game) > 1, show = false;
        if (stage == PLAYING) {
            Point cursor = player->focus.cursor;
            Plan plan = player->plan;
            Settings liked = settings;
            int row = player->menu.at;
            bool ends = player_update(player, &game, in, dt);
            if (memcmp(&liked, &settings, sizeof liked)) {
                sound_set(!settings.no_music, !settings.no_sounds);
                settings_keep(slots.memory);
            }
            if (ends) {
                sound_play(SOUND_TURN);
                if (seats_end_turn(&seats, &game)) {
                    turn_start(&game, &work);
                    stage = RIVALS_MOVE;
                } else {
                    stage = PASSING;
                    save();
                }
            } else input_sounds(player, in, cursor, &plan, row);
            if (player->quit) break;
        } else if (stage == RIVALS_MOVE) {
            if (!shared) look_at_trouble(&player->focus, dt);
            bool wait = !shared && work.phase <= TURN_RIVALS && !in.hurry && motion_busy(&motion, &game, player->focus.cam);
            if (!wait && !think(player->focus.cam, !shared && !in.hurry)) {
                player->focus.panned = false;
                game_next_person(&game);
                if (game_people(&game) > 1 || player != &seats.people[game.now]) {
                    stage = PASSING;
                    save();
                } else show = true;
            }
        } else if (stage == PASSING) {
            if (in.a) {
                sound_play(SOUND_SELECT);
                motion_reset(&motion, &game);
                show = true;
            }
        } else {
            int built = playback.applied;
            if (!playback_update(&playback, dt, in.b || in.hurry)) {
                stage = PLAYING;
                seats_begin_turn(&seats, &game);
                if (!shared) save();
            } else if (playback.applied > built) sound_play(SOUND_BUILD);
        }
        player = &seats.people[game.now];
        if (show) {
            before.now = game.now;
            playback_start(&playback, &before, &game, player->focus.cam);
            stage = CITIES_GROW;
        }

        BuildAnims anims = {0};
        if (stage == CITIES_GROW) playback_anims(&playback, &anims);
        bool cities_working = stage == RIVALS_MOVE && work.phase > TURN_RIVALS;
        const Game *shown = stage == CITIES_GROW ? playback_game(&playback) : cities_working ? &before : &game;
        Camera cam = stage == CITIES_GROW ? playback_camera(&playback) : player_camera(player);
        bool hidden = stage == PASSING || (stage == RIVALS_MOVE && shared);
        if (!hidden) event_sounds(shown);
        motion_update(&motion, shown, dt);

        autoplay_part(PART_THINK);
        surface_t *frame = display_get();
        rdpq_attach(frame, NULL);
        autoplay_part(-1);
        if (hidden) hud_draw_pass(&game, stage == RIVALS_MOVE, own_controller(game.now ? game.now : 1));
        else {
            Aim aim = stage == PLAYING ? player_aim(player, &game) : (Aim){0};
            Point way[PLAN_STEPS];
            int today = 0, steps = stage == PLAYING ? player_way(player, &game, way, &today) : 0;
            map_view_draw(&(MapPicture){.game = shown, .aim = aim.at, .aim_look = aim_look(aim), .way = way, .way_count = steps, .way_today = today, .motion = &motion, .anims = &anims, .cam = cam,
                                        .cursor = steps ? game.units[player->selected].at : player->focus.cursor, .selected = stage == PLAYING ? player->selected : -1,
                                        .hide_cursor = stage != PLAYING || player->screen == SCREEN_CITY,
                                        .planning = stage == PLAYING && player->screen == SCREEN_CITY ? player->city + 1 : 0, .land = stage == PLAYING ? player_land(player, &game) : (LandView){0}});
            autoplay_part(PART_MAP);
            hud_draw(shown, player, &game, cam, stage == PLAYING ? NULL : stage == CITIES_GROW ? "Your lands grow...  B:skip" : "Rivals move...  B:hurry");
        }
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
    settings_load(slots.memory);
#if defined(AUTOPLAY) && !defined(AUTO_HINTS)
    settings.hints = false;                     // they would wait for an answer
#endif
    sound_init();
    sound_set(!settings.no_music, !settings.no_sounds);
#ifdef AUTO_BENCH
    bench();
#endif
#ifdef AUTO_REPORT
    report();
    while (1) sound_poll();                     // nothing is played, so nothing is saved
#endif
    while (1) {
        title_screen();
        play();
    }
}
