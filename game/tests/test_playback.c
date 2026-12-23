#include <math.h>
#include <string.h>
#include "../src/rules/map.h"
#include "../src/view/playback.h"
#include "check.h"

#define FRAME (1 / 60.0f)

static Game before, after;
static Playback p;
static const Camera HERE = {20, 20};

static void meadow(void)
{
    memset(&before, 0, sizeof before);
    for (int y = 0; y < MAP_SIZE; y++)
        for (int x = 0; x < MAP_SIZE; x++) before.tiles[y][x] = (Tile){.terrain = T_GRASS, .city = NO_CITY, .seen = 1};
    after = before;
    after.turn = 1;
}

static void change(ChangeKind kind, int x, int y, int city)
{
    Tile *t = &after.tiles[y][x];
    if (kind == CHANGE_ROAD) t->road = 1;
    else t->density += kind == CHANGE_BUILD ? 1 : -1;
    after.changes[after.change_count++] = (Change){kind, {x, y}, city};
}

static bool shows_after(void) { return !memcmp(playback_game(&p), &after, sizeof after); }
static bool at_home(void)
{
    Camera c = playback_camera(&p);
    return fabsf(c.x - HERE.x) < 0.01f && fabsf(c.y - HERE.y) < 0.01f;
}

static float play_out(void)
{
    float t = FRAME;
    while (playback_update(&p, FRAME, false) && t < 20) t += FRAME;
    return t;
}

static void ends_at_the_new_state(void)
{
    meadow();
    before.tiles[21][21].density = after.tiles[21][21].density = 1;
    change(CHANGE_BUILD, 20, 20, 0);
    change(CHANGE_SHRINK, 21, 21, 0);
    change(CHANGE_ROAD, 22, 20, 0);
    playback_start(&p, &before, &after, HERE);
    CHECK(playback_game(&p)->tiles[20][20].density == 0 && !playback_game(&p)->tiles[20][22].road);
    CHECK(playback_game(&p)->tiles[21][21].density == 1);
    play_out();
    CHECK(shows_after() && at_home());
}

static void new_buildings_belong_to_their_city(void)
{
    meadow();
    before.tiles[20][21].worked = 1;            // farmed by another city until now
    before.tiles[20][21].city = 0;
    change(CHANGE_BUILD, 20, 20, 3);
    change(CHANGE_BUILD, 21, 20, 3);
    after.tiles[20][20].city = after.tiles[20][21].city = 3;
    playback_start(&p, &before, &after, HERE);
    playback_update(&p, 0.3f, false);
    CHECK(playback_game(&p)->tiles[20][20].city == 3 && playback_game(&p)->tiles[20][21].city == 3);
}

static void builds_take_half_a_second(void)
{
    meadow();
    change(CHANGE_BUILD, 20, 20, 0);
    playback_start(&p, &before, &after, HERE);
    BuildAnims a;
    playback_update(&p, 0.1f, false);
    playback_anims(&p, &a);
    CHECK(a.count == 1 && a.list[0].at.x == 20 && a.list[0].progress < 0.5f);
    playback_update(&p, 0.2f, false);
    playback_anims(&p, &a);
    CHECK(a.count == 1 && a.list[0].progress > 0.5f && playback_game(&p)->tiles[20][20].density == 1);
    CHECK(playback_update(&p, 0.15f, false));
    CHECK(!playback_update(&p, 0.1f, false));
    playback_anims(&p, &a);
    CHECK(a.count == 0);
}

static void on_screen_changes_overlap(void)
{
    meadow();
    for (int i = 0; i < 10; i++) change(CHANGE_BUILD, 18 + i % 5, 19 + i / 5, 0);
    playback_start(&p, &before, &after, HERE);
    float t = play_out();
    CHECK_MSG(t > 1.0f && t <= 1.55f, "%.2f s", t);
}

static void pans_once_to_the_busiest_city(void)
{
    meadow();
    change(CHANGE_BUILD, 40, 40, 0);
    change(CHANGE_BUILD, 5, 40, 1);
    change(CHANGE_BUILD, 6, 40, 1);
    playback_start(&p, &before, &after, HERE);
    float nearest = 1000, last = 0;
    int turns = 0;
    bool leaving = true;
    for (float t = 0; t < 5 && playback_update(&p, FRAME, false); t += FRAME) {
        Camera c = playback_camera(&p);
        float from_home = hypotf(c.x - HERE.x, c.y - HERE.y), from_city = hypotf(c.x - 5.5f, c.y - 40);
        if (from_city < nearest) nearest = from_city;
        if (leaving && from_home < last - 0.001f) { leaving = false; turns++; }
        if (!leaving && from_home > last + 0.001f) { leaving = true; turns++; }
        last = from_home;
    }
    CHECK_MSG(nearest < 2 && turns == 1, "nearest %.1f, %d turns", nearest, turns);
    CHECK(shows_after() && at_home());
}

static void stays_home_if_anything_shows(void)
{
    meadow();
    change(CHANGE_BUILD, 5, 40, 1);
    change(CHANGE_BUILD, 20, 21, 0);
    playback_start(&p, &before, &after, HERE);
    do CHECK(at_home()); while (playback_update(&p, FRAME, false));
    CHECK(shows_after());
}

static void unseen_changes_are_not_shown(void)
{
    meadow();
    change(CHANGE_ROAD, 40, 40, 0);
    before.tiles[40][40].seen = after.tiles[40][40].seen = 0;
    playback_start(&p, &before, &after, HERE);
    CHECK(!playback_update(&p, FRAME, false) && shows_after());
}

static void skip_ends_it_now(void)
{
    meadow();
    change(CHANGE_BUILD, 5, 40, 1);
    playback_start(&p, &before, &after, HERE);
    playback_update(&p, 0.3f, false);
    CHECK(!playback_update(&p, FRAME, true));
    CHECK(shows_after() && at_home());
}

static void nothing_changed_is_instant(void)
{
    meadow();
    playback_start(&p, &before, &after, HERE);
    CHECK(!playback_update(&p, FRAME, false) && shows_after() && at_home());
}

static void a_full_list_is_fine(void)
{
    meadow();
    for (int i = 0; i < MAX_CHANGES; i++) change(CHANGE_BUILD, 14 + i % 12, 15 + i / 12, 0);
    playback_start(&p, &before, &after, HERE);
    BuildAnims a;
    do { playback_anims(&p, &a); CHECK(a.count <= MAX_ANIMS); } while (playback_update(&p, FRAME, false));
    CHECK(shows_after());
}

int main(void)
{
    RUN(ends_at_the_new_state); RUN(new_buildings_belong_to_their_city); RUN(builds_take_half_a_second); RUN(on_screen_changes_overlap);
    RUN(pans_once_to_the_busiest_city); RUN(stays_home_if_anything_shows); RUN(unseen_changes_are_not_shown);
    RUN(skip_ends_it_now); RUN(nothing_changed_is_instant); RUN(a_full_list_is_fine);
    return FINISH();
}
