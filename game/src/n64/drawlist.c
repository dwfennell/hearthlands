#include "drawlist.h"

#include <string.h>

// The chip may still be reading the lists of the last two frames, so they take turns.
// A list too long for its room is sent in parts, with a wait in between.
#define LISTS 3                     // as many as display_init has pictures
#define ROOM 4096                   // commands in one list
#define MOST 24                     // commands that one picture can take
#define SCREEN_H 240
#define SCREEN_W 320

// Texture memory has room for four pictures and sixteen palettes. Whatever is already
// there is not sent again, which matters most in rows of the same forest or army.
#define PLACES 4
#define PLACE_WORDS 64              // 512 bytes, for 32 x 32 pixels
#define PALETTE_PLACES 16
#define PALETTE_WORDS 256           // where palettes start
#define LOADER 4                    // the tile used for sending; libdragon keeps 7 to itself

static uint64_t lists[LISTS][ROOM] __attribute__((aligned(16)));
static uint64_t *list;              // written past the cache, which is quicker here
static int turn, length;
static struct { const void *pixels; uint32_t used; int palette; } places[PLACES];
static const uint16_t *palettes[PALETTE_PLACES];
static int next_palette, last_place, last_palette;
static uint32_t clock_now;
static bool twice;

static inline void put(uint32_t high, uint32_t low) { list[length++] = (uint64_t)high << 32 | low; }

// Before texture memory changes, what is being drawn from it must be done.
static inline void sync(void)
{
    put(0xE7000000, 0);             // pipe
    put(0xE6000000, 0);             // load
    put(0xE8000000, 0);             // tile
}

static inline void set_image(const void *from, int width) { put(0xFD100000 | (width - 1), PhysicalAddr(from)); }     // 16 bits a pixel

static void send(void)
{
    if (!length) return;
    rdpq_exec(list, length * sizeof *list);
}

static void start_list(void)
{
    length = 0;
    memset(places, 0, sizeof places);
    memset(palettes, 0, sizeof palettes);
    next_palette = 0;
    last_place = last_palette = 0;
    sync();
    for (int i = 0; i < PLACES; i++) {
        places[i].palette = -1;
        put(0xF2000000, i << 24 | (PICTURE_W - 1) << 14 | (PICTURE_W - 1) << 2);        // size: 32 x 32
    }
}

void drawlist_begin(bool twice_as_big)
{
    twice = twice_as_big;
    turn = (turn + 1) % LISTS;
    list = UncachedAddr(lists[turn]);
    start_list();
}

void drawlist_end(void)
{
    send();
    length = 0;
}

static int place_palette(const uint16_t *colors)
{
    if (palettes[last_palette] == colors) return last_palette;
    for (int i = 0; i < PALETTE_PLACES; i++) if (palettes[i] == colors) return last_palette = i;
    int at = next_palette;
    next_palette = (at + 1) % PALETTE_PLACES;
    sync();
    set_image(colors, 16);
    put(0xF5800000 | (PALETTE_WORDS + at * 16), LOADER << 24);      // 4 bits a pixel, or the chip scrambles it
    put(0xF0000000, LOADER << 24 | 15 << 14);
    palettes[at] = colors;
    return last_palette = at;
}

static int place_pixels(const void *pixels, int height)
{
    if (places[last_place].pixels == pixels) return last_place;
    int at = 0;
    for (int i = 0; i < PLACES; i++) {
        if (places[i].pixels == pixels) return last_place = i;
        if (places[i].used < places[at].used) at = i;
    }
    int words = height * (PICTURE_W / 16);          // of 8 bytes; a line is 2 of them
    sync();
    set_image(pixels, PICTURE_W / 4);
    put(0xF5100000 | at * PLACE_WORDS, LOADER << 24);               // 16 bits a pixel
    put(0xF3000000, LOADER << 24 | (words * 4 - 1) << 12 | 2048 / 2);
    places[at].pixels = pixels;
    return last_place = at;
}

void drawlist_add(const void *pixels, const uint16_t *colors, int height, int x, int y)
{
    assert(PhysicalAddr(pixels) % 8 == 0 && PhysicalAddr(colors) % 8 == 0);
    int size = twice ? 2 : 1;
    if (twice) x = x * 2 - SCREEN_W / 2, y = y * 2 - SCREEN_H / 2;
    int left = x < 0 ? 0 : x, top = y < 0 ? 0 : y;
    if (x <= -PICTURE_W * size || x >= SCREEN_W || y <= -height * size || y >= SCREEN_H) return;
    if (length > ROOM - MOST) {
        send();
        rspq_wait();
        start_list();
    }
    int palette = place_palette(colors), at = place_pixels(pixels, height);
    places[at].used = ++clock_now;
    if (places[at].palette != palette) {            // 4 bits a pixel, 2 words a line, cut off at its edges
        put(0xE8000000, 0);
        put(0xF5400000 | 2 << 9 | at * PLACE_WORDS, at << 24 | palette << 20 | 1 << 19 | 1 << 9);
        places[at].palette = palette;
    }
    if (twice) {                                    // half a step in the picture for each pixel
        put(0xE4000000 | (x + PICTURE_W * 2) << 14 | (y + height * 2) << 2, at << 24 | left << 14 | top << 2);
        put((left - x) << 20 | (top - y) << 4, 1 << 25 | 1 << 9);
        return;
    }
    // Copy mode counts the last pixel in, and takes four at a time.
    put(0xE4000000 | (x + PICTURE_W - 1) << 14 | (y + height - 1) << 2, at << 24 | left << 14 | top << 2);
    put((left - x) << 21 | (top - y) << 5, 4 << 26 | 1 << 10);
}
