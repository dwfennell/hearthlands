// "make AUTOPLAY=1 BENCH=1" builds game-auto-bench.z64. It plays fixed worlds to a
// crowded turn, then times the same scenes on every run and takes their pictures.
#ifndef BENCH_H
#define BENCH_H
#include <malloc.h>
#include "rules/players.h"

static uint32_t bench_ready;               // when the thinking was done
static LandView bench_land;                // what the picture shows about the land
static int bench_selected = -1;
typedef struct { uint32_t frames, map, hud, cpu, worst, begun, sound; } BenchTimes;

// Shown like the game shows it: the graphics chip works on while the next frame starts.
static void bench_frame(BenchTimes *b, uint32_t start, const Player *player, Camera cam, const char *status)
{
    if (!b->frames) b->begun = start;
    surface_t *frame = display_get();
    uint32_t waited = TICKS_READ();         // for a free picture, which is not work
    uint32_t before_wait = TICKS_DISTANCE(start, bench_ready);
    rdpq_attach(frame, NULL);
    map_view_draw(&(MapPicture){.game = &game, .motion = &motion, .cam = cam, .cursor = player->focus.cursor, .selected = bench_selected, .planning = bench_land.mode == LAND_CITY ? bench_land.city + 1 : 0, .land = bench_land});
    uint32_t map = TICKS_SINCE(waited);
    hud_draw(&game, player, &game, cam, status);
    uint32_t hud = TICKS_SINCE(waited) - map, cpu = before_wait + TICKS_SINCE(waited);
    if (auto_shot) {
        rdpq_detach_wait();
        autoplay_capture(frame);
        display_show(frame);
    } else rdpq_detach_show();
    uint32_t sound = TICKS_READ();
    sound_poll();
    b->sound += TICKS_TO_US(TICKS_SINCE(sound));
    b->frames++;
    b->map += TICKS_TO_US(map);
    b->hud += TICKS_TO_US(hud);
    b->cpu += TICKS_TO_US(cpu);
    if (TICKS_TO_US(cpu) > b->worst) b->worst = TICKS_TO_US(cpu);
}

static void bench_say(const char *scene, const BenchTimes *b)
{
    float seconds = TICKS_SINCE(b->begun) / (float)TICKS_PER_SECOND;
    debugf("BENCH %s: %.1f fps; map %lu us, hud %lu us, cpu %lu us, worst %lu us, sound %lu us\n", scene, b->frames / seconds, (unsigned long)(b->map / b->frames),
           (unsigned long)(b->hud / b->frames), (unsigned long)(b->cpu / b->frames), (unsigned long)b->worst, (unsigned long)(b->sound / b->frames));
}

// How long a whole picture takes from start to finish, when nothing overlaps: the
// processor, the graphics chip, and the music that shares it.
static void bench_whole(const Player *player, Camera cam)
{
    uint32_t sum = 0, worst = 0;
    const int skip = 8, frames = 40;        // the first ones are still settling
    for (int i = 0; i < skip + frames; i++) {
        surface_t *frame = display_get();
        rspq_wait();
        uint32_t start = TICKS_READ();
        sound_poll();
        rdpq_attach(frame, NULL);
        map_view_draw(&(MapPicture){.game = &game, .motion = &motion, .cam = cam, .cursor = player->focus.cursor, .selected = -1});
        hud_draw(&game, player, &game, cam, NULL);
        rdpq_detach_wait();
        uint32_t took = TICKS_TO_US(TICKS_SINCE(start));
        display_show(frame);
        if (i < skip) continue;
        sum += took;
        if (took > worst) worst = took;
    }
    debugf("BENCH whole picture: %lu us, worst %lu us\n", (unsigned long)(sum / frames), (unsigned long)worst);
}

static void bench_world(const char *name, int map, int world, int turns)
{
    if (map) game_setup_world(&game, map, MAX_PLAYERS, 1, world);       // or go on with the last one
    game.players[0].human = 0;
    while (game.turn < turns) {
        game.win_kind = WIN_NONE;                   // it goes on after a win, or there would be nothing to time
        game_end_turn(&game);
    }
    game.win_kind = WIN_NONE;
    game.players[0].human = 1;
    game.now = 0;
    seats_start(&seats, &game);
    map_view_new_map(&game);
    motion_reset(&motion, &game);
    Player *player = &seats.people[0];
    int capital = player_capital(&game, 0);
    if (capital >= 0) player->focus.cursor = game.cities[capital].center;
    Camera cam = {player->focus.cursor.x, player->focus.cursor.y};
    char shot[32];
    debugf("BENCH %s turn %d, %d units, %d cities\n", name, turns, game.unit_count, game.city_count);

    bench_whole(player, cam);
    BenchTimes still = {0}, walk = {0}, pan = {0}, rivals = {0};
    for (int i = 0; i < 90; i++) {
        uint32_t start = bench_ready = TICKS_READ();
        motion_update(&motion, &game, 1 / 60.0f);
        bench_ready = TICKS_READ();
        snprintf(shot, sizeof shot, "%s", name);
        if (i == 60) auto_shot = shot;
        bench_frame(&still, start, player, cam, NULL);
        if (i == 60) still = (BenchTimes){0};       // the picture took long to write
    }
    bench_say("still", &still);
    // With workers or settlers waiting for orders, and on a city's own screen, the land is marked.
    for (int scene = 0; scene < 3; scene++) {
        BenchTimes marks = {0};
        bench_land = scene == 1 ? (LandView){.mode = LAND_CITY, .city = capital} : (LandView){.mode = scene ? LAND_SETTLE : LAND_WORK, .around = player->focus.cursor};
        for (int i = 0; i < game.unit_count && !scene; i++) if (game.units[i].active && !game.units[i].owner && game.units[i].type == U_WORKER) bench_selected = i;
        if (capital < 0) break;
        for (int i = 0; i < 60; i++) {
            uint32_t start = bench_ready = TICKS_READ();
            snprintf(shot, sizeof shot, "%s-%s", name, scene == 1 ? "city" : scene ? "settler" : "worker");
            if (i == 30) auto_shot = shot;
            bench_frame(&marks, start, player, cam, NULL);
            if (i == 30) marks = (BenchTimes){0};
        }
        bench_say(scene == 1 ? "city land" : scene ? "settler" : "worker", &marks);
        bench_selected = -1;
    }
    bench_land = (LandView){0};
    for (int i = 0; i < 120; i++) {                 // eight units nearby, always between two tiles
        uint32_t start = TICKS_READ();
        motion_update(&motion, &game, 1 / 60.0f);
        for (int u = 0, moving = 0; u < game.unit_count && moving < 8; u++) {
            Point at = game.units[u].at;
            if (!game.units[u].active || !motion_in_view(cam, at.x, at.y)) continue;
            motion.x[u] = at.x + (i % 30) / 30.0f;
            moving++;
        }
        bench_ready = TICKS_READ();
        bench_frame(&walk, start, player, cam, NULL);
    }
    bench_say("walking", &walk);
    for (int i = 0; i < 180; i++) {
        uint32_t start = TICKS_READ();
        motion_update(&motion, &game, 1 / 60.0f);
        bench_ready = TICKS_READ();
        float way = i / 180.0f * map_size;
        bench_frame(&pan, start, player, (Camera){way, map_size / 2}, NULL);
    }
    bench_say("scrolling", &pan);
    // Up close everything is drawn at twice the size.
    BenchTimes close = {0}, close_pan = {0};
    Camera near = {cam.x, cam.y, .close = true};
    bench_whole(player, near);
    for (int i = 0; i < 60; i++) {
        uint32_t start = bench_ready = TICKS_READ();
        snprintf(shot, sizeof shot, "%s-close", name);
        if (i == 30) auto_shot = shot;
        bench_frame(&close, start, player, near, NULL);
        if (i == 30) close = (BenchTimes){0};
    }
    bench_say("close", &close);
    for (int i = 0; i < 180; i++) {
        uint32_t start = bench_ready = TICKS_READ();
        bench_frame(&close_pan, start, player, (Camera){i / 180.0f * map_size, map_size / 2, .close = true}, NULL);
    }
    bench_say("close scrolling", &close_pan);
    memset(auto_longest, 0, sizeof auto_longest);
    memset(auto_thought, 0, sizeof auto_thought);
    memset(auto_thinking, 0, sizeof auto_thinking);
    uint32_t begun = TICKS_READ();
    for (int turn = 0; turn < 5; turn++) {
        game.win_kind = WIN_NONE;
        turn_start(&game, &work);
        for (bool more = true; more;) {
            uint32_t start = TICKS_READ();
            more = think(cam, false);
            motion_update(&motion, &game, 1 / 60.0f);
            bench_ready = TICKS_READ();
            bench_frame(&rivals, start, player, cam, "Rivals move...  B:hurry");
        }
    }
    uint32_t took = TICKS_TO_MS(TICKS_SINCE(begun));
    bench_say("rivals", &rivals);
    debugf("BENCH a rival round: %lu ms, longest step", (unsigned long)took / 5);
    for (int i = 0; i < TURN_DONE; i++) debugf(" %lu", (unsigned long)TICKS_TO_US(auto_longest[i]));
    debugf(" us\n");
    static const char *PARTS[AI_PHASES] = {"look", "lands", "guard", "sites", "plan", "route", "cities", "roads", "forts", "units"};
    for (int i = 0; i < AI_PHASES; i++)
        debugf("BENCH   %-6s %6lu us a round, longest %5lu us\n", PARTS[i], (unsigned long)TICKS_TO_US(auto_thinking[i]) / 5, (unsigned long)TICKS_TO_US(auto_thought[i]));
}

static void bench(void)
{
    struct mallinfo heap = mallinfo();
    debugf("BENCH ready %lu ms after power on, heap in use: %d bytes\n", (unsigned long)TICKS_TO_MS(TICKS_READ()), heap.uordblks);
    bench_world("early", 74, WORLD_LAND, 40);
    bench_world("late", 0, WORLD_LAND, 110);
    bench_world("islands", 12, WORLD_ISLANDS, 50);
    debugf("BENCH done\n");
}
#endif
