#include "tips.h"
#include "hud.h"

#include <libdragon.h>
#include <string.h>
#include "city_card.h"
#include "help.h"
#include "labels.h"
#include "map_view.h"
#include "names.h"
#include "small_letters.h"
#include "tree.h"
#include "rival_card.h"
#include "unit_card.h"
#include "../n64/portraits.h"
#include "world_map.h"
#include "history_page.h"
#include "../rules/history.h"
#include "../n64/replay.h"
#include "../rules/players.h"
#include "../palette.h"
#include "../rules/map.h"
#include "../rules/rules.h"
#include "../rules/units.h"

#define BAR_TOP 207         // where the bar along the bottom starts
#define MARGIN 16           // TVs can hide the edges of the picture
#define LETTER 6
#define LINE 10
#define SMALL_LINE 9        // between lines of small letters
#define TOP_WORDS 13        // the line the words in the top bar stand on
#define BOTTOM_WORDS 221    // and the first of the two in the bottom one
#define RGB(pal) RGBA32((pal) >> 16 & 255, (pal) >> 8 & 255, (pal) & 255, 255)

enum { STYLE_PLAIN, STYLE_FAINT, STYLE_GOLD, STYLE_FOOD, STYLE_PRODUCTION, STYLE_TRADE, STYLE_INK, STYLE_SOFT, STYLE_LOCKED, STYLE_HEART };
static const uint32_t STYLE[] = {PAL_SNOW, PAL_FAINT, PAL_CURSOR, PAL_FOOD, PAL_PRODUCTION, PAL_TRADE, PAL_INK, PAL_SOFT, PAL_LOCKED, PAL_TEAM0};
static const uint32_t TEAM[] = {PAL_TEAM0, PAL_TEAM1, PAL_TEAM2, PAL_TEAM3};
static const uint32_t TEAM_DARK[] = {PAL_TEAM0_DK, PAL_TEAM1_DK, PAL_TEAM2_DK, PAL_TEAM3_DK};

static sprite_t *hud_letters, *hud_small, *hud_cloth;                     // art/make_hud.py draws these
static sprite_t *title_logo, *title_letters, *title_corner, *title_side, *title_sticker;

void hud_init(void)
{
    portraits_init();
    hud_letters = sprite_load("rom:/hud_letters.ia4.sprite");
    hud_small = sprite_load("rom:/hud_small.ia4.sprite");
    hud_cloth = sprite_load("rom:/hud_cloth.ia4.sprite");
    title_logo = sprite_load("rom:/title_logo.ci4.sprite");
    title_letters = sprite_load("rom:/title_letters.ci4.sprite");
    title_corner = sprite_load("rom:/title_corner.ci4.sprite");
    title_side = sprite_load("rom:/title_side.ci4.sprite");
    title_sticker = sprite_load("rom:/title_sticker.ci8.sprite");
}

// Most frames say the same as the last. So the shapes and words of a frame are listed
// first, and only drawn anew if something in the list changed.
#define ITEMS 320
#define WORDS 4096
enum { FLAT, CLOTH, GLASS, LETTERS, SMALL };                         // cloth: ribbed, like the border of the title. Glass: the map shows through
enum { TOP_LEFT = 1, TOP_RIGHT = 2, BOTTOM_LEFT = 4, BOTTOM_RIGHT = 8, ALL_ROUND = 15, INWARD = 16 };
typedef struct {
    int16_t x0, y0, x1, y1;
    uint8_t kind, corners, round;                               // which corners are rounded, and how much
    int16_t words;                                              // place in `said`
    uint32_t pal;
} Item;
static Item items[ITEMS];
static char said[WORDS];
static int item_count, said_count;

#define GLASS_ALPHA 140         // of 255

// How far in each row starts, from the corner on, for each amount of rounding.
#define ROUND_MOST 6
static const uint8_t INSET[ROUND_MOST + 1][ROUND_MOST] = {{0}, {1}, {2, 1}, {3, 1, 1}, {4, 2, 1, 1}, {5, 3, 2, 1, 1}, {6, 4, 3, 2, 1, 1}};

static void fill(const Item *t, int x0, int y0, int x1, int y1)
{
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 320) x1 = 320;
    if (y1 > 240) y1 = 240;
    if (x0 >= x1 || y0 >= y1) return;
    if (t->kind == CLOTH) rdpq_texture_rectangle(TILE1, x0, y0, x1, y1, x0 & 15, y0 & 15);
    else rdpq_fill_rectangle(x0, y0, x1, y1);
}

static void draw_shape(const Item *t)
{
    int r = t->round;
    const uint8_t *inset = INSET[r];
    if (t->corners & INWARD) {                                  // fills the angle between two edges
        for (int i = 0; i < r; i++) fill(t, t->x1 - inset[i], t->y1 - 1 - i, t->x1, t->y1 - i);
        return;
    }
    for (int i = 0; i < r; i++) {
        fill(t, t->x0 + (t->corners & TOP_LEFT ? inset[i] : 0), t->y0 + i, t->x1 - (t->corners & TOP_RIGHT ? inset[i] : 0), t->y0 + i + 1);
        fill(t, t->x0 + (t->corners & BOTTOM_LEFT ? inset[i] : 0), t->y1 - 1 - i, t->x1 - (t->corners & BOTTOM_RIGHT ? inset[i] : 0), t->y1 - i);
    }
    fill(t, t->x0, t->y0 + r, t->x1, t->y1 - r);
}

// Pictures among the letters, a little wider than one: a sword, a shield, a boot, a target, a plane and a heart.
static const char ICONS[] = "{}`~\\|";

static void draw_letters(const Item *t)
{
    int x = t->x0, y = t->y0 - 7;
    for (const char *c = &said[t->words]; *c; c++, x += LETTER) {
        int at = *c - ' ';
        int wide = strchr(ICONS, *c) ? 8 : LETTER;
        if (at > 0 && at < 96 && x >= 0 && x <= 320 - wide && y >= 0 && y <= 230)
            rdpq_texture_rectangle(TILE0, x, y, x + wide, y + 10, at % 16 * 8, at / 16 * 10);
    }
}

static void draw_small(const Item *t)
{
    int x = t->x0, y = t->y0 - 6;
    for (const char *c = &said[t->words]; *c; c++) {
        int at = *c - ' ';
        if (at < 0 || at >= 96) continue;
        if (at && x >= 0 && x <= 320 - 6 && y >= 0 && y <= 231) rdpq_texture_rectangle(TILE0, x, y, x + 6, y + 9, at % 16 * 8, at / 16 * 9);
        x += SMALL_WIDE[at];
    }
}

// Letters and cloth fit in texture memory together, but only one size of letters does.
static void load_letters(int kind)
{
    rdpq_tex_multi_begin();
    rdpq_sprite_upload(TILE0, kind == SMALL ? hud_small : hud_letters, NULL);
    rdpq_sprite_upload(TILE1, hud_cloth, &(rdpq_texparms_t){.s.repeats = REPEAT_INFINITE, .t.repeats = REPEAT_INFINITE});
    rdpq_tex_multi_end();
}

static void show_items(void)
{
    static Replay replay;
    if (!item_count) return;
    uint32_t key = item_count;
    for (int i = 0; i < item_count; i++) {
        const Item *t = &items[i];
        key = replay_mix(replay_mix(key, (uint32_t)t->x0 << 16 | (uint16_t)t->y0), t->pal ^ t->kind);
        if (t->kind >= LETTERS) for (const char *c = &said[t->words]; *c; c++) key = replay_mix(key, *c);
        else key = replay_mix(replay_mix(key, (uint32_t)t->x1 << 16 | (uint16_t)t->y1), t->kind << 16 | t->corners << 8 | t->round);
    }
    if (!replay_run(&replay, key)) {
        enum { PLAIN, TEXTURED } mode = PLAIN;
        int loaded = LETTERS;
        load_letters(loaded);
        for (int i = 0; i < item_count; i++) {
            const Item *t = &items[i];
            bool flat = t->kind == FLAT;
            if (t->kind >= LETTERS && t->kind != loaded) load_letters(loaded = t->kind);
            if (flat) rdpq_set_mode_fill(RGB(t->pal));
            else if (t->kind == GLASS) {
                rdpq_set_mode_standard();
                rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
                rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
                rdpq_set_prim_color(RGBA32(t->pal >> 16 & 255, t->pal >> 8 & 255, t->pal & 255, GLASS_ALPHA));
            } else if (mode != TEXTURED) {
                rdpq_set_mode_standard();
                rdpq_mode_combiner(RDPQ_COMBINER_TEX_FLAT);
                rdpq_mode_alphacompare(1);
            }
            mode = flat || t->kind == GLASS ? PLAIN : TEXTURED;
            if (mode == TEXTURED) rdpq_set_prim_color(RGB(t->pal));
            if (t->kind == LETTERS) draw_letters(t);
            else if (t->kind == SMALL) draw_small(t);
            else draw_shape(t);
        }
        replay_end(&replay);
    }
    item_count = said_count = 0;
}

static void shape(int kind, int x0, int y0, int x1, int y1, int corners, int round, uint32_t pal)
{
    if (item_count == ITEMS) show_items();
    if (x1 > x0 && y1 > y0) items[item_count++] = (Item){x0, y0, x1, y1, kind, corners, round, 0, pal};
}

static void box(int x0, int y0, int x1, int y1, uint32_t pal) { shape(FLAT, x0, y0, x1, y1, 0, 0, pal); }

static void say(int kind, int x, int y, int style, const char *words, int count)
{
    if (count <= 0 || count >= WORDS) return;
    if (item_count == ITEMS || said_count + count + 1 > WORDS) show_items();
    memcpy(&said[said_count], words, count);
    said[said_count + count] = 0;
    items[item_count++] = (Item){.x0 = x, .y0 = y, .kind = kind, .words = said_count, .pal = STYLE[style]};
    said_count += count + 1;
}

static void letters(int x, int y, int style, const char *words, int count) { say(LETTERS, x, y, style, words, count); }

// Small letters, for what lies on the map. No buttons in these.
static void small(int x, int y, int style, const char *words) { say(SMALL, x, y, style, words, strlen(words)); }

static int small_width(const char *words)
{
    int wide = -1;                                              // no gap after the last
    for (; *words; words++) if (*words >= ' ' && *words < 127) wide += SMALL_WIDE[*words - ' '];
    return wide < 0 ? 0 : wide;
}

// "A:" and the like stand for a button of the controller. Returns its letters, or 0.
static int button(const char *words, uint32_t *pal)
{
    static const struct { const char *name; uint32_t pal; } BUTTONS[] = {
        {"A:", PAL_BUTTON_A}, {"B:", PAL_BUTTON_B}, {"C:", PAL_BUTTON_C}, {"START:", PAL_BUTTON_START},
        {"L:", PAL_BUTTON_GRAY}, {"R:", PAL_BUTTON_GRAY}, {"Z:", PAL_BUTTON_GRAY},
    };
    for (int i = 0; i < 7; i++) {
        int n = strlen(BUTTONS[i].name);
        if (!strncmp(words, BUTTONS[i].name, n)) { *pal = BUTTONS[i].pal; return n - 1; }
    }
    return 0;
}

// Words, with the buttons in them drawn in the colors they have on the controller. y: the
// line the letters stand on. Every letter takes the same room, buttons and all.
static void text(int x, int y, int style, const char *words)
{
    int from = 0, i = 0;
    while (words[i]) {
        uint32_t pal;
        if (strchr(ICONS, words[i])) {
            static const uint8_t COLORS[] = {STYLE_PRODUCTION, STYLE_TRADE, STYLE_FOOD, STYLE_SOFT, STYLE_SOFT, STYLE_HEART};
            letters(x + from * LETTER, y, style, &words[from], i - from);
            letters(x + i * LETTER, y, COLORS[strchr(ICONS, words[i]) - ICONS], &words[i], 1);
            from = ++i;
            continue;
        }
        int n = i == 0 || words[i - 1] == ' ' ? button(&words[i], &pal) : 0;
        if (!n) { i++; continue; }
        letters(x + from * LETTER, y, style, &words[from], i - from);
        int left = x + i * LETTER, right = left + n * LETTER + 3;
        shape(FLAT, left - 1, y - 9, right + 1, y + 3, ALL_ROUND, 3, PAL_INK);
        shape(FLAT, left, y - 8, right, y + 2, ALL_ROUND, 2, pal);
        letters(left + 2, y, pal == PAL_BUTTON_C ? STYLE_INK : STYLE_PLAIN, &words[i], n);
        i += n + 1;
        from = i;
    }
    letters(x + from * LETTER, y, style, &words[from], i - from);
}

// --- Frames: dark, gold, dark and a lit edge around cloth, like the border of the title ---

static uint32_t team(const uint32_t colors[], int player) { return colors[player % MAX_PLAYERS]; }

static void frame(int x0, int y0, int x1, int y1, int corners, uint32_t lit, uint32_t cloth)
{
    const uint32_t EDGES[] = {PAL_INK, PAL_MARK, PAL_INK, lit};
    for (int i = 0; i < 4; i++) shape(FLAT, x0 + i, y0 + i, x1 - i, y1 - i, corners, 6 - i, EDGES[i]);
    shape(CLOTH, x0 + 4, y0 + 4, x1 - 4, y1 - 4, corners, 2, cloth);
}

#define PAD 8               // from the edge of a frame to its words
#define HEADING 15          // how high a heading is, with as much room over its words as under them

// The heading inside a frame, in the player's color.
static void heading(int x0, int y0, int x1, int y1, int player, const char *words)
{
    shape(FLAT, x0 + 3, y0 + 3, x1 - 3, y1, TOP_LEFT | TOP_RIGHT, 3, team(TEAM, player));
    shape(CLOTH, x0 + 4, y0 + 4, x1 - 4, y1, TOP_LEFT | TOP_RIGHT, 2, team(TEAM_DARK, player));
    box(x0 + 3, y1, x1 - 3, y1 + 1, PAL_INK);
    box(x0 + 3, y1 + 1, x1 - 3, y1 + 2, PAL_MARK);
    box(x0 + 3, y1 + 2, x1 - 3, y1 + 3, PAL_INK);
    if (words) text(x0 + PAD, y1 - 2, STYLE_GOLD, words);
}

#define TOP_END 21
static void top_bar(int player)
{
    shape(CLOTH, 0, 0, 320, TOP_END - 4, 0, 0, team(TEAM_DARK, player));
    box(0, TOP_END - 4, 320, TOP_END - 3, PAL_INK);
    box(0, TOP_END - 3, 320, TOP_END - 1, PAL_MARK);
    box(0, TOP_END - 1, 320, TOP_END, PAL_INK);
}

// The bar along the bottom. Its edge sweeps up and around a box in the corner, if there is one.
static void bottom_bar_of(int y, int card_x, int card_y, uint32_t lit, uint32_t cloth)
{
    const struct { uint8_t in; uint32_t pal; } EDGES[] = {{0, PAL_INK}, {1, PAL_MARK}, {3, PAL_INK}, {4, lit}, {5, cloth}};
    for (int i = 0; i < 5; i++) {
        int in = EDGES[i].in, kind = i == 4 ? CLOTH : FLAT;
        shape(kind, 0, y + in, 320, 240, 0, 0, EDGES[i].pal);
        if (card_x >= 320) continue;
        shape(kind, card_x + in, card_y + in, 320, y + in, TOP_LEFT, 6 - in, EDGES[i].pal);
        shape(kind, card_x + in - ROUND_MOST, y + in - ROUND_MOST, card_x + in, y + in, INWARD, in + 1, EDGES[i].pal);
    }
}

static void bottom_bar(int y, int card_x, int card_y) { bottom_bar_of(y, card_x, card_y, PAL_FOG_LT, PAL_FOG); }

// The line of a list that is chosen.
static void chosen_line(int x0, int y, int x1)
{
    shape(FLAT, x0, y, x1, y + LINE + 1, ALL_ROUND, 2, PAL_CHOSEN_LT);
    shape(FLAT, x0 + 1, y + 1, x1 - 1, y + LINE, ALL_ROUND, 1, PAL_CHOSEN);
}

static void progress(int x, int y, int width, int percent, uint32_t pal)
{
    box(x - 1, y, x + width + 1, y + 3, PAL_INK);
    box(x, y + 1, x + width * percent / 100, y + 2, pal);
}

static void text_right(int y, int style, const char *words) { text(320 - MARGIN - (int)strlen(words) * LETTER, y, style, words); }

// --- The names of cities, on the map ---

static void draw_cities(const Game *g, Camera cam)
{
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (!(g->tiles[c->center.y][c->center.x].seen >> g->now & 1) || !motion_in_view(cam, c->center.x, c->center.y)) continue;
        if (g->tiles[c->center.y][c->center.x].density == 0) continue;
        char label[32], work[32];
        int x, y;
        snprintf(label, sizeof label, "%s%s %d", player_capital(g, c->name / 16) == i ? "*" : "", city_name(g, i), c->population);
        bool works = city_work(g, i, work, sizeof work);
        int width = small_width(label), below = works ? small_width(work) : 0, half = (width > below ? width : below) / 2 + 3;
        map_view_place(cam, c->center.x, c->center.y, &x, &y);
        x += cam.close ? 32 : 16;
        y += cam.close ? 30 : 15;
        if (y > BAR_TOP + 6) continue;                          // the bar covers the city, so its name would seem to be another's
        Area at = labels_place((Area){x - half, y - 1, x + half, y + 10 + (c->damage ? 3 : 0) + (works ? 10 : 0)});
        int middle = at.x0 + half;
        x = middle - width / 2;
        y = at.y0 + 1;
        box(x - 2, y - 1, x + width + 2, y, team(TEAM, c->owner));
        shape(GLASS, x - 3, y, x + width + 3, y + 10, BOTTOM_LEFT | BOTTOM_RIGHT, 2, team(TEAM_DARK, c->owner));
        if (c->damage) {
            box(x - 2, y + 10, x + width + 2, y + 13, PAL_INK);
            box(x - 1, y + 10, x - 1 + (width + 2) * (HEALTH - c->damage) / HEALTH, y + 12, PAL_BANNER);
        }
        small(x, y + 8, STYLE_PLAIN, label);
        if (!works) continue;
        x = middle - below / 2;
        y += c->damage ? 13 : 10;
        shape(GLASS, x - 3, y, x + below + 3, y + 10, BOTTOM_LEFT | BOTTOM_RIGHT, 2, PAL_INK);
        small(x, y + 7, c->item == ITEM_NONE ? STYLE_GOLD : STYLE_SOFT, work);
    }
}

// One line of a list, whose second part may stand in a column of its own.
static void list_line(const Menu *m, int i, int x, int y)
{
    const MenuLine *l = &m->lines[i];
    const char *second = strchr(l->text, '\t');
    int style = !l->on ? STYLE_FAINT : i == m->at ? STYLE_GOLD : STYLE_PLAIN;
    if (!second) { text(x, y, style, l->text); return; }
    letters(x, y, style, l->text, second - l->text);
    text(x + m->column * LETTER, y, !l->on || i == m->at ? style : STYLE_SOFT, second + 1);
}

// --- Rivals ---

#define BOOK_LEFT 14
#define BOOK_RIGHT 306
#define BOOK_TOP 30
#define BOOK_PAGE 50                // where the tabs end
#define BOOK_END 200

static struct { int type, team, x, y; } faces[1];           // portraits go on top, after the shapes and words
static int face_count;
#define FACE_LEADER -1              // as a type: the leader of the people `team`

static void leader(const RivalCard *c, int player, int x, int y)
{
    shape(FLAT, x - 3, y - 3, x + PORTRAIT_SIZE + 3, y + PORTRAIT_SIZE + 3, ALL_ROUND, 2, PAL_INK);
    shape(FLAT, x - 2, y - 2, x + PORTRAIT_SIZE + 2, y + PORTRAIT_SIZE + 2, ALL_ROUND, 1, c->kind == TIES_UNMET ? PAL_STONE_DK : team(TEAM, player));
    faces[face_count++] = (typeof(*faces)){FACE_LEADER, c->people, x, y};
}

// A little label for war or peace. Returns where it ends; y: the line the letters stand on.
static int ties(const RivalCard *c, int x, int y)
{
    static const uint32_t PAL[] = {[TIES_UNMET] = PAL_STONE_DK, [TIES_GONE] = PAL_STONE_DK, [TIES_TREATY] = PAL_OCEAN, [TIES_PEACE] = PAL_FOREST, [TIES_WAR] = PAL_BANNER, [TIES_ANGRY] = PAL_WOOD_DK, [TIES_ALLY] = PAL_FOREST};
    int right = x + small_width(c->ties) + 6;
    shape(FLAT, x, y - 8, right, y + 3, ALL_ROUND, 2, PAL_INK);
    shape(FLAT, x + 1, y - 7, right - 1, y + 2, ALL_ROUND, 1, PAL[c->kind]);
    small(x + 3, y, STYLE_PLAIN, c->ties);
    return right;
}

#define RIVAL_HIGH 24
#define RIVAL_ROWS 3                // room for the picture, however few they are
#define RIVAL_FACE 246              // where the picture stands on the page
static void draw_rivals(const Menu *m, const Game *g, int y)
{
    int x = BOOK_LEFT + 10, end = RIVAL_FACE - 10, top = y + 3;
    for (int i = 0; i < m->count; i++, y += RIVAL_HIGH) {
        RivalCard c;
        int player = m->lines[i].value, second = end - 58;
        rival_card(g, player, &c);
        if (i == m->at) {
            shape(FLAT, BOOK_LEFT + 6, y, end, y + RIVAL_HIGH - 1, ALL_ROUND, 2, PAL_CHOSEN_LT);
            shape(FLAT, BOOK_LEFT + 7, y + 1, end - 1, y + RIVAL_HIGH - 2, ALL_ROUND, 1, PAL_CHOSEN);
            leader(&c, player, RIVAL_FACE, top);
            int middle = RIVAL_FACE + PORTRAIT_SIZE / 2;
            small(middle - small_width(c.title) / 2, top + PORTRAIT_SIZE + 12, STYLE_SOFT, c.title);
            small(middle - small_width(c.leader) / 2, top + PORTRAIT_SIZE + 21, STYLE_GOLD, c.leader);
        }
        box(x, y + 4, x + 3, y + RIVAL_HIGH - 5, c.kind == TIES_UNMET ? PAL_STONE_DK : team(TEAM, player));
        text(x + 7, y + 10, !m->lines[i].on ? STYLE_FAINT : i == m->at ? STYLE_GOLD : STYLE_PLAIN, c.name);
        ties(&c, second, y + 10);
        if (!c.land[0]) continue;
        small(x + 7, y + 20, STYLE_SOFT, c.land);
        small(second, y + 20, STYLE_SOFT, c.army + 6);
    }
}

// What can be said to a rival, or what a rival says, with the leader looking on.
#define TALK_LEFT 30
#define TALK_RIGHT 290
static void draw_talk(const Menu *m, const Game *g, int player, bool letter)
{
    RivalCard c;
    rival_card(g, player, &c);
    int rows = letter ? 0 : m->count, high = HEADING + PORTRAIT_SIZE + 14 + (rows ? rows * LINE + 8 : 0) + (m->note[0] ? LINE + 2 : 0) + 16;
    int y = 114 - high / 2, x = TALK_LEFT + 14, right = x + PORTRAIT_SIZE + 12;
    frame(TALK_LEFT, y, TALK_RIGHT, y + high + 4, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    heading(TALK_LEFT, y, TALK_RIGHT, y + HEADING, player, m->title);
    y += HEADING + 10;
    leader(&c, player, x, y);
    char name[MENU_WIDTH + 2];
    snprintf(name, sizeof name, "%s %s", c.title, c.leader);
    text(right, y + 7, STYLE_GOLD, name);
    if (letter) {
        const char *rest = m->info[0];
        for (int row = 0; row < 3 && *rest; row++) {
            char line[MENU_WIDTH + 2];
            int n = wrap_words(rest, (TALK_RIGHT - 10 - right) / LETTER);
            snprintf(line, sizeof line, "%.*s", n, rest);
            text(right, y + 22 + row * LINE, STYLE_PLAIN, line);
            rest += n + (rest[n] == ' ');
        }
    } else {
        int after = ties(&c, right, y + 20);
        small(after + 6, y + 20, STYLE_SOFT, c.army);
        small(right, y + 33, STYLE_SOFT, c.mood[0] ? c.mood : c.land);
        small(right, y + 44, STYLE_SOFT, c.wars);
    }
    y += PORTRAIT_SIZE + 6;
    if (rows) {
        box(TALK_LEFT + 10, y, TALK_RIGHT - 10, y + 1, PAL_STONE_DK);
        y += 4;
        if (m->count) chosen_line(TALK_LEFT + 7, y + m->at * LINE - 1, TALK_RIGHT - 7);
        for (int i = 0; i < m->count; i++) list_line(m, i, TALK_LEFT + 11, y + i * LINE + 8);
        y += rows * LINE + 2;
    }
    if (m->note[0]) text(TALK_LEFT + 11, (y += LINE + 2) - 2, STYLE_PLAIN, m->note);
    text(TALK_LEFT + 11, y + 13, STYLE_GOLD, m->foot);
}

// --- The book that L opens: always the same size, with its tabs along the top ---

#define TOPICS_WIDE 84

static void draw_tabs(const Menu *m, int player)
{
    heading(BOOK_LEFT, BOOK_TOP, BOOK_RIGHT, BOOK_PAGE - 3, player, NULL);
    int wide = 0;
    for (int i = 0; i < BOOK_TABS; i++) wide += strlen(book_tab(i)) * LETTER;
    int apart = (BOOK_RIGHT - BOOK_LEFT - 12 - wide) / BOOK_TABS, x = BOOK_LEFT + 6;
    for (int i = 0; i < BOOK_TABS; i++) {
        int next = x + (int)strlen(book_tab(i)) * LETTER + apart;
        bool open = i == m->tab - 1;
        if (open) {                                             // it opens onto the page below
            shape(FLAT, x, BOOK_TOP + 3, next, BOOK_PAGE, TOP_LEFT | TOP_RIGHT, 3, PAL_INK);
            shape(FLAT, x + 1, BOOK_TOP + 4, next - 1, BOOK_PAGE, TOP_LEFT | TOP_RIGHT, 2, PAL_MARK);
            shape(CLOTH, x + 2, BOOK_TOP + 5, next - 2, BOOK_PAGE, TOP_LEFT | TOP_RIGHT, 1, PAL_FOG);
        }
        text(x + apart / 2, BOOK_TOP + 14, open ? STYLE_GOLD : STYLE_PLAIN, book_tab(i));
        x = next;
    }
}

static void draw_help(const Menu *m, const Game *g)
{
    HelpPage page;
    help_page(&page, g, m->at);
    int split = BOOK_LEFT + 4 + TOPICS_WIDE, x = split + 8, y = BOOK_PAGE + 10;
    box(split, BOOK_PAGE + 2, split + 1, BOOK_END - 6, PAL_STONE_DK);
    text(x, y, STYLE_GOLD, page.title);
    y += 4;
    for (int i = 0; i < page.count; i++) {
        if (i && page.lines[i][0] == '-') y += 2;               // a little room between one thing and the next
        text(x, y += LINE, STYLE_PLAIN, page.lines[i]);
    }
}

// --- The page with the world ---

#define WORLD_LEFT ((320 - WORLD_MAP_W) / 2)
#define WORLD_TOP (BOOK_PAGE + 11)
static struct { uint8_t dots[WORLD_MAP_H][WORLD_MAP_W / 2] __attribute__((aligned(16))); uint16_t colors[16] __attribute__((aligned(16))); int shows; bool shown; } world;       // shows: 1 for the world, and up: 1 + a menu's chart; 0 for nothing

// The picture is made when the page opens: nothing in it moves while it is open.
static void world_picture(const Menu *m, const Game *g)
{
    if (world.shows != 1 + m->chart) {
        if (m->chart) history_paint(g, m->chart - 1, world.dots);
        else world_map_paint(g, world.dots);
        data_cache_hit_writeback(world.dots, sizeof world.dots);
    }
    world.shows = 1 + m->chart;
    world.shown = true;
}

// The words around the chart. The chart itself is the picture.
static void draw_history(const Menu *m, const Game *g)
{
    int show = m->chart - 1, most = history_most(g, show), names = WORLD_LEFT + CHART_RIGHT + 10, y = WORLD_TOP + CHART_TOP + 4;
    char number[8];
    text(WORLD_LEFT + CHART_LEFT, WORLD_TOP + 3, STYLE_GOLD, m->title);
    for (int i = 0; i < 2; i++) {
        snprintf(number, sizeof number, "%d%s", i ? most / 2 : most, show == SHOW_LAND ? "%" : "");
        small(WORLD_LEFT + CHART_LEFT - 4 - small_width(number), WORLD_TOP + (i ? (CHART_TOP + CHART_BOTTOM) / 2 : CHART_TOP) + 3, STYLE_SOFT, number);
    }
    bool wars = false;
    for (int o = 0; o < g->player_count; o++) wars |= o != g->now && history_count(g, NOTE_WAR, o, g->now) + history_count(g, NOTE_WAR, g->now, o) > 0;
    if (wars) small(WORLD_LEFT + CHART_LEFT - 4 - small_width("War"), WORLD_TOP + CHART_WARS + 6, STYLE_SOFT, "War");
    for (int turn = history_step(g); turn <= g->turn; turn += history_step(g)) {
        snprintf(number, sizeof number, "%d", turn);
        small(WORLD_LEFT + history_x(g, turn) - small_width(number) / 2, WORLD_TOP + CHART_WARS + (MAX_PLAYERS - 1) * WAR_HIGH + 8, STYLE_SOFT, number);
    }
    for (int i = 0; i < m->count; i++, y += 2 * SMALL_LINE + 5) {
        const char *value = strchr(m->lines[i].text, '\t');
        char name[MENU_WIDTH + 2];
        snprintf(name, sizeof name, "%.*s", (int)(value - m->lines[i].text), m->lines[i].text);
        box(names, y - 7, names + 5, y + 10, PAL_INK);
        box(names + 1, y - 6, names + 4, y + 9, team(TEAM, m->lines[i].value));
        small(names + 9, y, STYLE_PLAIN, name);
        small(names + 9, y + SMALL_LINE, STYLE_SOFT, value + 1);
    }
}

static void draw_world(const Menu *m, const Game *g)
{
    world_picture(m, g);
    if (m->chart) { draw_history(m, g); return; }
    for (int i = 0; i < m->count; i++) {                        // one in each corner, where the slanted world leaves room
        const char *percent = strchr(m->lines[i].text, '\t');
        char name[MENU_WIDTH + 2];
        snprintf(name, sizeof name, "%.*s", (int)(percent - m->lines[i].text), m->lines[i].text);
        int player = m->lines[i].value, y = i < 2 ? BOOK_PAGE + 14 : BOOK_END - 17;
        bool right = i % 2;
        int x = right ? BOOK_RIGHT - 15 : BOOK_LEFT + 10;
        box(x, y - 7, x + 5, y + 10, PAL_INK);
        box(x + 1, y - 6, x + 4, y + 9, team(TEAM, player));
        small(right ? x - 4 - small_width(name) : x + 9, y, STYLE_PLAIN, name);
        small(right ? x - 4 - small_width(percent + 1) : x + 9, y + SMALL_LINE, STYLE_SOFT, percent + 1);
    }
}

// On top of the page: the picture, and a frame around what the big map shows.
static void show_world(Camera cam)
{
    if (!world.shown) { world.shows = 0; return; }
    world.shown = false;
    if (!world.colors[DOT_CITY]) {
        static const uint32_t DOTS_PAL[DOTS] = {[DOT_LAND + T_OCEAN] = PAL_OCEAN, [DOT_LAND + T_COAST] = PAL_SAND, [DOT_LAND + T_GRASS] = PAL_GRASS, [DOT_LAND + T_PLAINS] = PAL_PLAINS,
            [DOT_LAND + T_FOREST] = PAL_FOREST, [DOT_LAND + T_HILLS] = PAL_HILL, [DOT_LAND + T_MOUNTAIN] = PAL_ROCK, [DOT_TEAM] = PAL_TEAM0, PAL_TEAM1, PAL_TEAM2, PAL_TEAM3,
            [DOT_CITY] = PAL_SNOW, [DOT_CAPITAL] = PAL_MARK, [DOT_INK] = PAL_INK};
        for (int i = 1; i < DOTS; i++) world.colors[i] = color_to_packed16(RGB(DOTS_PAL[i]));
        data_cache_hit_writeback(world.colors, sizeof world.colors);
    }
    surface_t picture = surface_make_linear(world.dots, FMT_CI4, WORLD_MAP_W, WORLD_MAP_H);
    rdpq_set_mode_standard();
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_mode_alphacompare(1);
    rdpq_tex_upload_tlut(world.colors, 0, 16);
    rdpq_tex_blit(&picture, WORLD_LEFT, WORLD_TOP, NULL);
    rdpq_mode_tlut(TLUT_NONE);
    if (world.shows > 1) return;                // a chart
    int x, y, half = cam.close ? 10 : 20, high = cam.close ? 7 : 14;
    world_map_place(cam.x, cam.y, &x, &y);
    int x0 = WORLD_LEFT + x - half, x1 = x0 + 2 * half, y0 = WORLD_TOP + y - high, y1 = y0 + 2 * high;
    if (x0 < BOOK_LEFT + 4) x0 = BOOK_LEFT + 4;
    if (x1 > BOOK_RIGHT - 4) x1 = BOOK_RIGHT - 4;
    if (y0 < BOOK_PAGE + 2) y0 = BOOK_PAGE + 2;
    if (y1 > BOOK_END - 4) y1 = BOOK_END - 4;
    rdpq_set_mode_fill(RGB(PAL_CURSOR));
    rdpq_fill_rectangle(x0, y0, x1, y0 + 1);
    rdpq_fill_rectangle(x0, y1 - 1, x1, y1);
    rdpq_fill_rectangle(x0, y0, x0 + 1, y1);
    rdpq_fill_rectangle(x1 - 1, y0, x1, y1);
}

static void draw_book(const Menu *m, const Game *g)
{
    bool help = m->tab == BOOK_TABS;
    int x = BOOK_LEFT + 10, y = BOOK_PAGE + 2, right = help ? BOOK_LEFT + 2 + TOPICS_WIDE : BOOK_RIGHT - 6;
    frame(BOOK_LEFT, BOOK_TOP, BOOK_RIGHT, BOOK_END, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    draw_tabs(m, g->now);
    for (int i = 0; i < 2; i++) if (m->info[i][0]) text(x, (y += LINE) - 2, STYLE_PLAIN, m->info[i]);
    if (m->info[0][0] || m->info[1][0]) {
        box(x, y + 3, BOOK_RIGHT - 10, y + 4, PAL_STONE_DK);
        y += 8;
    }
    bool rivals = m->tab == RIVALS_TAB, map = m->tab == WORLD_TAB;
    int line = rivals ? RIVAL_HIGH : LINE;
    if (rivals) draw_rivals(m, g, y);
    else if (map) draw_world(m, g);
    else if (m->count) chosen_line(BOOK_LEFT + 6, y + (m->at - m->top) * LINE - 1, right);
    for (int i = m->top; !rivals && !map && i < m->count && i < m->top + MENU_ROWS; i++) list_line(m, i, x, y + (i - m->top) * LINE + 8);
    if (m->top > 0) text(right - 9, y + 8, STYLE_FAINT, "^");
    if (m->top + MENU_ROWS < m->count) text(right - 9, y + (MENU_ROWS - 1) * LINE + 8, STYLE_FAINT, "v");
    if (m->about[0][0]) {
        int rows = rivals && m->count < RIVAL_ROWS ? RIVAL_ROWS : m->count < MENU_ROWS ? m->count : MENU_ROWS, below = y + rows * line + 4;
        box(x, below, BOOK_RIGHT - 10, below + 1, PAL_STONE_DK);
        text(x, below + 13, STYLE_GOLD, m->about[0]);
        text(x, below + 13 + LINE, STYLE_PLAIN, m->about[1]);
        text(x, below + 13 + 2 * LINE, STYLE_PLAIN, m->about[2]);
    }
    if (help) draw_help(m, g);
    bottom_bar(BAR_TOP, 320, 0);
    text(MARGIN, BOTTOM_WORDS, STYLE_PLAIN, m->note);
    text(MARGIN, BOTTOM_WORDS + 11, STYLE_GOLD, m->foot);
    if (!map) text_right(BOTTOM_WORDS + 11, STYLE_FAINT, "Left, right: turn page");
}

static void draw_menu(const Menu *m)
{
    int infos = (m->info[0][0] != 0) + (m->info[1][0] != 0), rows = m->count < MENU_ROWS ? m->count : MENU_ROWS;
    int height = HEADING + (infos ? infos * LINE + 3 : 0) + rows * LINE + (m->note[0] ? LINE + 3 : 0) + 16;
    int y = 116 - height / 2, x0 = MARGIN + 2, x1 = 320 - MARGIN - 2, x = x0 + 7;
    frame(x0 - 4, y - 4, x1 + 4, y + height + 4, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    heading(x0 - 4, y - 4, x1 + 4, y - 4 + HEADING, m->team, NULL);
    text(x, y + 9, STYLE_GOLD, m->title);
    y += HEADING;
    for (int i = 0; i < 2; i++) if (m->info[i][0]) text(x, (y += LINE) - 2, STYLE_PLAIN, m->info[i]);
    if (infos) y += 3;
    if (m->at >= 0 && m->count) chosen_line(x0 + 2, y + (m->at - m->top) * LINE - 1, x1 - 2);
    int top = m->at < 0 ? 0 : m->top;
    for (int i = top; i < m->count && i < top + MENU_ROWS; i++)
        text(x, y + (i - top) * LINE + 8, m->at < 0 ? STYLE_PLAIN : !m->lines[i].on ? STYLE_FAINT : i == m->at ? STYLE_GOLD : STYLE_PLAIN, m->lines[i].text);
    if (top > 0) text(x1 - 12, y + 8, STYLE_FAINT, "^^");
    if (top + MENU_ROWS < m->count) text(x1 - 12, y + (MENU_ROWS - 1) * LINE + 8, STYLE_FAINT, "v");
    y += rows * LINE;
    if (m->note[0]) text(x, (y += LINE + 3) - 2, STYLE_PLAIN, m->note);
    text(x, y + 11, STYLE_GOLD, m->foot);
}

// --- The tree of technologies ---

#define TREE_LEFT 18
#define TREE_RIGHT 302
#define TREE_FRAME 24
#define TREE_TOP 44

static int tree_x(int tech, int scroll) { return TREE_LEFT + 6 + tree_place(tech).column * TREE_WIDE - scroll; }
static int tree_y(int tech) { return TREE_TOP + tree_place(tech).row * TREE_HIGH; }

static void tree_fill(int x0, int y0, int x1, int y1, uint32_t pal)
{
    if (x0 < TREE_LEFT) x0 = TREE_LEFT;
    if (x1 > TREE_RIGHT) x1 = TREE_RIGHT;
    if (x1 > x0) box(x0, y0, x1, y1, pal);
}

static void tree_line(int need, int tech, int scroll, uint32_t pal)
{
    TreePath p = tree_path(need, tech);
    int x = TREE_LEFT + 6 - scroll, top = p.y0 < p.y1 ? p.y0 : p.y1, end = p.y0 < p.y1 ? p.y1 : p.y0;
    tree_fill(x + p.x0, TREE_TOP + p.y0, x + p.turn + 1, TREE_TOP + p.y0 + 1, pal);
    tree_fill(x + p.turn, TREE_TOP + top, x + p.turn + 1, TREE_TOP + end + 1, pal);
    tree_fill(x + p.turn, TREE_TOP + p.y1, x + p.x1, TREE_TOP + p.y1 + 1, pal);
}

static struct { int tech, x, y; } drawing;                  // of a technology, after the shapes; or -1

static void draw_tree(const Menu *m, const Game *g)
{
    int at = m->at < 0 ? 0 : m->at, scroll = tree_place(at).column * TREE_WIDE - TREE_WIDE;
    int most = 6 + TREE_COLUMNS * TREE_WIDE - (TREE_RIGHT - TREE_LEFT) - 6;
    scroll = scroll < 0 ? 0 : scroll > most ? most : scroll;
    frame(TREE_LEFT - 4, TREE_FRAME, TREE_RIGHT + 4, 237, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    heading(TREE_LEFT - 4, TREE_FRAME, TREE_RIGHT + 4, TREE_FRAME + HEADING, g->now, NULL);
    text(TREE_LEFT + 5, TREE_FRAME + HEADING - 2, STYLE_GOLD, m->title);
    for (int chosen = 0; chosen < 2; chosen++)                  // the lines of the chosen one on top
        for (int t = 0; t < TECHS; t++)
            for (int n = 0; n < 2; n++) {
                int need = TECHNOLOGIES[t].needs[n];
                if (need == NO_TECH || (t == at || need == at) != chosen) continue;
                tree_line(need, t, scroll, chosen ? PAL_CURSOR : PAL_STONE_DK);
            }
    for (int t = 0; t < TECHS; t++) {
        int x = tree_x(t, scroll), y = tree_y(t);
        if (x + TREE_BOX <= TREE_LEFT || x >= TREE_RIGHT) continue;
        bool known = tech_known(g, g->now, t), open = tech_available(g, g->now, t), now = g->players[g->now].researching == t;
        if (t == at) tree_fill(x - 2, y - 2, x + TREE_BOX + 2, y + 15, PAL_CURSOR);
        else tree_fill(x - 1, y - 1, x + TREE_BOX + 1, y + 14, known || open ? PAL_STONE_DK : PAL_FOG_LT);
        tree_fill(x, y, x + TREE_BOX, y + 13, now ? PAL_WOOD_DK : known ? PAL_FOREST_DK : open ? PAL_TEAM1_DK : PAL_INK);
        // A name that would run over the edge is left out; the box still shows there is more.
        if (x >= TREE_LEFT && x + TREE_BOX <= TREE_RIGHT + 3) text(x + 3, y + 9, now ? STYLE_GOLD : known || open ? STYLE_PLAIN : STYLE_LOCKED, TECHNOLOGIES[t].name);
    }
    TreeText words;
    tree_describe(&words, g, at);
    int y = TREE_TOP + TREE_ROWS * TREE_HIGH;
    box(TREE_LEFT, y, TREE_RIGHT, y + 1, PAL_MARK);
    int px = TREE_RIGHT - PORTRAIT_SIZE - 6, py = y + 9;
    shape(FLAT, px - 3, py - 3, px + PORTRAIT_SIZE + 3, py + PORTRAIT_SIZE + 3, ALL_ROUND, 2, PAL_INK);
    shape(FLAT, px - 2, py - 2, px + PORTRAIT_SIZE + 2, py + PORTRAIT_SIZE + 2, ALL_ROUND, 1, PAL_MARK);
    drawing = (typeof(drawing)){at, px, py};
    y += 12;
    for (int i = 0; i < TREE_LINES; i++)
        for (const char *rest = words.lines[i]; *rest; y += LINE) {
            int inset = rest == words.lines[i] ? 0 : 2, n = wrap_words(rest, TREE_WORDS - inset);
            char line[TREE_WORDS + 1];
            snprintf(line, sizeof line, "%.*s", n, rest);
            int name = !i || inset ? 0 : strcspn(line, ":");        // what it brings stands out from what that does
            if (!name || !line[name]) name = 0;
            text(TREE_LEFT + 5 + (inset + name) * LETTER, y, i ? STYLE_SOFT : STYLE_GOLD, line + name);
            line[name] = 0;
            text(TREE_LEFT + 5, y, STYLE_PLAIN, line);
            rest += n + (rest[n] == ' ');
        }
    text(TREE_LEFT + 5, 229, STYLE_GOLD, m->foot);
}

// The land under the cursor, in the corner above the bottom bar. The colors are
// those of the dots on the map.
typedef struct { TileCard card; char parts[3][12], cover[20]; int x, y; } Corner;      // x, y: where its words start

static void measure_corner(Corner *k)
{
    const TileCard *c = &k->card;
    const struct { int amount; const char *name; } PARTS[] = {{c->gives.food, "food"}, {c->gives.production, "prod"}, {c->gives.trade, "trade"}};
    int yields = 0, wide = small_width(c->name);
    for (int i = 0; i < 3; i++) {
        k->parts[i][0] = 0;
        if (!PARTS[i].amount) continue;
        snprintf(k->parts[i], sizeof k->parts[i], "%d %s", PARTS[i].amount, PARTS[i].name);
        yields += small_width(k->parts[i]) + 5;
    }
    k->cover[0] = 0;
    if (c->cover) snprintf(k->cover, sizeof k->cover, "Defense +%d%%", c->cover);
    const int others[] = {small_width(c->built), small_width(c->user), yields - 5, small_width(k->cover)};
    for (int i = 0; i < 4; i++) if (others[i] > wide) wide = others[i];
    int rows = 1 + (c->built[0] != 0) + (c->user[0] != 0) + (yields > 0) + (k->cover[0] != 0);
    k->x = 320 - MARGIN - wide, k->y = BAR_TOP - rows * SMALL_LINE;
}

static void draw_corner(const Corner *k)
{
    const TileCard *c = &k->card;
    int x = k->x, y = k->y;
    bottom_bar(BAR_TOP, x - 10, y - 4);
    small(x, y += SMALL_LINE, STYLE_GOLD, c->name);
    if (c->built[0]) small(x, y += SMALL_LINE, STYLE_PLAIN, c->built);
    if (k->parts[0][0] || k->parts[1][0] || k->parts[2][0]) {
        y += SMALL_LINE;
        for (int i = 0, at = x; i < 3; i++) if (k->parts[i][0]) { small(at, y, STYLE_FOOD + i, k->parts[i]); at += small_width(k->parts[i]) + 5; }
    }
    if (k->cover[0]) small(x, y += SMALL_LINE, STYLE_PLAIN, k->cover);
    if (c->user[0]) small(x, y + SMALL_LINE, STYLE_PLAIN, c->user);
}

static void draw_top(const Game *g)
{
    char words[MENU_WIDTH + 2];
    const Player_State *p = &g->players[g->now];
    top_bar(g->now);
    snprintf(words, sizeof words, "Turn %d", g->turn);
    text(MARGIN, TOP_WORDS, STYLE_PLAIN, words);
    if (g->player_count < 1) return;
    snprintf(words, sizeof words, "Gold %d (%+d)", p->gold, p->gold_rate);
    text(MARGIN + 66, TOP_WORDS, STYLE_GOLD, words);
    bool learning = p->researching < TECHS;
    if (!research_words(g, words, sizeof words)) snprintf(words, sizeof words, "Land %d%%", p->land * 100 / (g->land ? g->land : 1));
    else if (learning) {                                        // how far along it is
        int width = (int)strlen(words) * LETTER, x = 320 - MARGIN - width;
        progress(x, TOP_END - 6, width, tech_progress(g, g->now), PAL_MARK);
    }
    text_right(TOP_WORDS, learning ? STYLE_PLAIN : STYLE_GOLD, words);
}

// --- The city screen: its land on the left, what to make on the right ---

#define LIST_X 168
#define LAND_END 177                // the land and the list above, numbers below

// What a list of things to make has lines between: units, buildings, and the rest.
static int item_kind(int item) { return item == ITEM_WEALTH ? 3 : ITEM_IS_UNIT(item) ? 0 : ITEM_IS_BUILDING(item) ? 1 : 2; }

static void city_tab(int x0, int x1, bool open, const char *words)
{
    if (open) {
        shape(FLAT, x0, TOP_END + 2, x1, TOP_END + 17, TOP_LEFT | TOP_RIGHT, 3, PAL_INK);
        shape(FLAT, x0 + 1, TOP_END + 3, x1 - 1, TOP_END + 17, TOP_LEFT | TOP_RIGHT, 2, PAL_MARK);
        shape(CLOTH, x0 + 2, TOP_END + 4, x1 - 2, TOP_END + 17, TOP_LEFT | TOP_RIGHT, 1, PAL_FOG);
    }
    text(x0 + 6, TOP_END + 13, open ? STYLE_GOLD : STYLE_PLAIN, words);
}

// A name, how far along it is, and what comes of it.
#define BAR_X 64
#define BAR_WIDE 58
#define BAR_WORDS 132
static void meter(int y, const char *name, int percent, uint32_t pal, int style, const char *words)
{
    text(MARGIN, y, STYLE_SOFT, name);
    shape(FLAT, BAR_X, y - 7, BAR_X + BAR_WIDE, y + 1, ALL_ROUND, 2, PAL_INK);
    if (percent) box(BAR_X + 2, y - 5, BAR_X + 2 + (BAR_WIDE - 4) * percent / 100, y - 1, pal);
    text(BAR_WORDS, y, style, words);
}

static void draw_city(const Menu *m, const Game *g, int city, int made, bool built)
{
    const Player_State *p = &g->players[g->now];
    char words[CITY_LINE + 2];
    CityCard card;
    city_card(g, city, &card);

    top_bar(m->team);
    text(MARGIN, TOP_WORDS, STYLE_PLAIN, card.name);
    int left = MARGIN + (int)strlen(card.name) * LETTER + 6, right = left + (int)strlen(card.size) * LETTER + 5;
    shape(FLAT, left - 1, TOP_WORDS - 10, right + 1, TOP_WORDS + 3, ALL_ROUND, 3, PAL_MARK);
    shape(FLAT, left, TOP_WORDS - 9, right, TOP_WORDS + 2, ALL_ROUND, 2, PAL_INK);
    text(left + 3, TOP_WORDS, STYLE_GOLD, card.size);
    snprintf(words, sizeof words, "Gold %d (%+d)", p->gold, p->gold_rate);
    text_right(TOP_WORDS, STYLE_GOLD, words);

    box(LIST_X - 2, TOP_END, LIST_X - 1, LAND_END, PAL_INK);
    box(LIST_X - 1, TOP_END, LIST_X, LAND_END, PAL_MARK);
    box(LIST_X, TOP_END, LIST_X + 1, LAND_END, PAL_INK);
    shape(CLOTH, LIST_X + 1, TOP_END, 320, TOP_END + 16, 0, 0, team(TEAM_DARK, m->team));
    box(LIST_X + 1, TOP_END + 16, 320, TOP_END + 17, PAL_MARK);
    shape(CLOTH, LIST_X + 1, TOP_END + 17, 320, LAND_END, 0, 0, PAL_FOG);
    city_tab(LIST_X + 6, LIST_X + 42, !built, "Make");
    city_tab(LIST_X + 44, LIST_X + 86, built, "Built");
    int x = LIST_X + 6, y = 42, end = x + CITY_LIST_WIDTH * LETTER;
    const char *column = built ? "room" : "turns";
    small(end - small_width(column), TOP_END + 13, STYLE_SOFT, column);
    chosen_line(LIST_X + 3, y + (m->at - m->top) * LINE - 1, 317 - 13);
    for (int i = m->top; i < m->count && i < m->top + MENU_ROWS; i++) {
        int row = y + (i - m->top) * LINE;
        if (!built && i > m->top && item_kind(m->lines[i].value) != item_kind(m->lines[i - 1].value)) box(x + LETTER, row - 1, end, row, PAL_FOG_LT);
        text(x, row + 8, !m->lines[i].on ? STYLE_FAINT : i == m->at ? STYLE_GOLD : STYLE_PLAIN, m->lines[i].text);
    }
    if (m->top > 0) text(308, y + 8, STYLE_FAINT, "^");
    if (m->top + MENU_ROWS < m->count) text(308, y + (MENU_ROWS - 1) * LINE + 8, STYLE_FAINT, "v");
    y = 152;
    const char *rest = m->note;
    for (int row = 0; row < 2 && *rest; row++) {
        int n = wrap_words(rest, CITY_LIST_WIDTH);
        snprintf(words, sizeof words, "%.*s", n, rest);
        text(x + LETTER, y += LINE, STYLE_SOFT, words);
        rest += n + (rest[n] == ' ');
    }

    if (made != ITEM_NONE) {                                    // why it is asking for new orders
        snprintf(words, sizeof words, "%s ready", item_name(g, g->cities[city].owner, made));
        shape(FLAT, 0, TOP_END, LIST_X - 2, TOP_END + 14, 0, 0, PAL_INK);
        text(MARGIN, TOP_END + 10, STYLE_GOLD, words);
    }
    shape(FLAT, 0, LAND_END - 14, LIST_X - 2, LAND_END, 0, 0, PAL_INK);
    text(MARGIN, LAND_END - 4, STYLE_GOLD, "C:pick where to grow");

    bottom_bar(LAND_END - 1, 320, 0);
    snprintf(words, sizeof words, "Food %+d", card.food);
    text(MARGIN, 191, STYLE_FOOD, words);
    snprintf(words, sizeof words, "Production %d", card.production);
    text(BAR_WORDS, 191, STYLE_PRODUCTION, words);
    snprintf(words, sizeof words, "Trade %d", card.trade);
    text_right(191, STYLE_TRADE, words);
    meter(203, "Growing", card.grown, PAL_FOOD, card.stuck ? STYLE_PRODUCTION : STYLE_PLAIN, card.growth);
    meter(214, "Making", card.made, PAL_PRODUCTION, STYLE_PLAIN, card.making);
    text(MARGIN, 229, STYLE_GOLD, built ? "B:back" : card.buttons);
    if (built) text_right(229, STYLE_FAINT, "Left, right: turn page");
}

// --- Orders: a narrow panel, so that the unit and the land around it stay in view ---

#define ORDERS_LEFT 172
#define ORDERS_RIGHT 314
#define ORDERS_TOP 24

static void wrapped(int x, int y, int style, const char *words, int width, int rows)
{
    char line[MENU_WIDTH + 2];
    for (int row = 0; row < rows && *words; row++, y += SMALL_LINE) {
        int n = wrap_words(words, width);
        snprintf(line, sizeof line, "%.*s", n, words);
        small(x, y, style, line);
        words += n + (words[n] == ' ');
    }
}

static void draw_orders(const Menu *m, const Game *g, int unit)
{
    UnitCard card;
    unit_card(g, unit, &card);
    int rows = m->count < MENU_ROWS ? m->count : MENU_ROWS, x = ORDERS_LEFT + PAD, y = ORDERS_TOP + HEADING + 5;
    frame(ORDERS_LEFT, ORDERS_TOP, ORDERS_RIGHT, y + PORTRAIT_SIZE + 9 + rows * LINE + 5, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    heading(ORDERS_LEFT, ORDERS_TOP, ORDERS_RIGHT, ORDERS_TOP + HEADING, m->team, m->title);
    box(x - 1, y - 1, x + PORTRAIT_SIZE + 1, y + PORTRAIT_SIZE + 1, PAL_INK);
    faces[face_count++] = (typeof(*faces)){g->units[unit].type, g->units[unit].owner, x, y};
    int right = x + PORTRAIT_SIZE + 6, wide = ORDERS_RIGHT - 10 - right;
    if (card.fights) {
        small(right, y + 6, STYLE_PLAIN, card.attack);
        small(right, y + 15, STYLE_PLAIN, card.defense);
        small(right, y + 24, STYLE_PLAIN, card.moves);
        box(right - 1, y + 27, right + wide + 1, y + 32, PAL_INK);
        box(right, y + 28, right + wide * card.health / HEALTH, y + 31, card.health > 6 ? PAL_FOOD : card.health > 3 ? PAL_MARK : PAL_BANNER);
        small(right, y + 41, STYLE_GOLD, card.rank);
        progress(right, y + 44, wide, card.learned, PAL_MARK);
    } else {
        small(right, y + 6, STYLE_GOLD, card.moves);
        wrapped(right, y + 16, STYLE_PLAIN, m->info[0], 15, 4);
    }
    y += PORTRAIT_SIZE + 5;
    box(x, y, ORDERS_RIGHT - PAD, y + 1, PAL_STONE_DK);
    y += 4;
    chosen_line(ORDERS_LEFT + 5, y + (m->at - m->top) * LINE - 1, ORDERS_RIGHT - 5);
    for (int i = m->top; i < m->count && i < m->top + MENU_ROWS; i++) list_line(m, i, x, y + (i - m->top) * LINE + 8);
    if (m->top > 0) text(ORDERS_RIGHT - 14, y + 8, STYLE_FAINT, "^");
    if (m->top + MENU_ROWS < m->count) text(ORDERS_RIGHT - 14, y + (MENU_ROWS - 1) * LINE + 8, STYLE_FAINT, "v");
}

// The news lies over the map, under the top bar.
#define NEWS_HIGH 11
static int news_top(int i) { return TOP_END + 2 + i * NEWS_HIGH; }
static int news_right(const Player *p, int i) { return MARGIN + small_width(p->news[i]) + (i == NEWS_SHOWN - 1 && p->news_count > NEWS_SHOWN ? 18 : 4); }

// A hint leaves free what it is about: the middle of the map, or the lists at the top of the screens.
#define TIP_LEFT 36
#define TIP_TOP 27
#define TIP_LOW 146             // there, from here to the end of the screen
static void draw_tip(const Player *p, int now)
{
    TipCard card;
    tip_card(&card, p->tip);
    bool map = p->screen == SCREEN_MAP;
    int left = map ? TIP_LEFT : 8, right = 320 - left, top = map ? TIP_TOP : TIP_LOW, x = left + PAD + 2, y = top + HEADING + 4;
    frame(left, top, right, map ? y + card.count * LINE + 20 : 236, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    heading(left, top, right, top + HEADING, now, NULL);
    text(x, top + HEADING - 2, STYLE_GOLD, card.title);
    for (int i = 0; i < card.count; i++) text(x, y += LINE, STYLE_PLAIN, card.lines[i]);
    text(x, y + 14, STYLE_GOLD, "A:go on  Z:no more hints");
}

static void draw_screen(const Game *shown, const Player *p, const Game *now, Camera cam, const char *busy)
{
    char words[64];
    if (!busy && p->screen == SCREEN_CITY && player_menu(p)) { draw_city(player_menu(p), now, p->city, player_made(p, now), p->built); return; }
    const Menu *menu = busy ? NULL : player_menu(p);
    bool asks = !busy && player_asks(p);
    static Corner corner;
    bool cornered = !busy && !menu && !asks && player_card(p, now, &corner.card);
    labels_start((Area){6, TOP_END + 1, 314, BAR_TOP});
    if (cornered) {
        measure_corner(&corner);
        labels_avoid((Area){corner.x - 10, corner.y - 4, 320, BAR_TOP});
    }
    for (int i = 0; !menu && i < p->news_count && i < NEWS_SHOWN; i++) labels_avoid((Area){0, news_top(i), news_right(p, i), news_top(i) + NEWS_HIGH});
    draw_cities(shown, cam);
    draw_top(shown);
    if (menu && menu->tab) { draw_book(menu, now); return; }
    if (menu && p->screen == SCREEN_ORDERS) {
        bottom_bar(BAR_TOP, 320, 0);
        text(MARGIN, BOTTOM_WORDS, STYLE_PLAIN, menu->note);
        text(MARGIN, BOTTOM_WORDS + 11, STYLE_GOLD, menu->foot);
        draw_orders(menu, now, p->selected);
        return;
    }
    if (asks) bottom_bar_of(BAR_TOP, 320, 0, team(TEAM, now->now), team(TEAM_DARK, now->now));        // the whole bar asks
    else if (cornered) draw_corner(&corner);
    else bottom_bar(BAR_TOP, 320, 0);
    if (busy) text(MARGIN, BOTTOM_WORDS, STYLE_PLAIN, busy);
    else {
        player_info(p, now, words, sizeof words);
        text(MARGIN, BOTTOM_WORDS, asks ? STYLE_GOLD : STYLE_PLAIN, words);
        if (!menu) text(MARGIN, BOTTOM_WORDS + 11, asks ? STYLE_PLAIN : STYLE_GOLD, player_hint(p, now));
    }
    if (menu && p->screen == SCREEN_TALK) { draw_talk(menu, now, p->talk, false); return; }
    if (menu && p->screen == SCREEN_LETTER && p->speaker >= 0) { draw_talk(menu, now, p->speaker, true); return; }
    if (menu && p->screen == SCREEN_RESEARCH) { draw_tree(menu, now); return; }
    if (menu) { draw_menu(menu); return; }
    if (p->tip) return;                             // the news waits
    int more = p->news_count - NEWS_SHOWN;
    for (int i = 0; i < p->news_count && i < NEWS_SHOWN; i++) {
        bool last = i == NEWS_SHOWN - 1 && more > 0;
        int right = news_right(p, i), y = news_top(i);
        shape(FLAT, MARGIN - 8, y, right, y + NEWS_HIGH, ALL_ROUND, 3, PAL_INK);
        shape(FLAT, MARGIN - 7, y + 1, MARGIN - 4, y + 10, TOP_LEFT | BOTTOM_LEFT, 2, team(TEAM, shown->now));
        small(MARGIN, y + 8, STYLE_PLAIN, p->news[i]);
        if (!last) continue;
        char rest[12];
        snprintf(rest, sizeof rest, "+%d", more);
        small(right - 12, y + 8, STYLE_GOLD, rest);
    }
}

void hud_draw_pass(const Game *g, bool working, bool own_controller)
{
    char title[MENU_WIDTH + 2], leader[MENU_WIDTH + 2], turn[MENU_WIDTH + 2], number[MENU_WIDTH + 2], what[MENU_WIDTH + 2];
    int people = g->players[g->now].people ? g->players[g->now].people - 1 : ANYONE, x = 92, y = 92;
    snprintf(leader, sizeof leader, "%s %s", people < PEOPLES ? LEADERS[people].title : "", people < PEOPLES ? LEADERS[people].name : "");
    snprintf(title, sizeof title, "%s, your turn", people_name(g, g->now));
    snprintf(turn, sizeof turn, "Player %d", g->now + 1);
    snprintf(number, sizeof number, "Turn %d", g->turn);
    if (own_controller && g->now) snprintf(what, sizeof what, "Controller %d or 1: press A when ready", g->now + 1);
    else if (own_controller) snprintf(what, sizeof what, "Controller 1: press A when ready");
    else snprintf(what, sizeof what, "Pass the controller, then press A");
    shape(CLOTH, 0, 0, 320, 240, 0, 0, team(TEAM_DARK, g->now));
    if (working) { text(160 - 18 * LETTER / 2, 122, STYLE_PLAIN, "The world moves..."); show_items(); return; }
    frame(22, 60, 298, 172, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    heading(22, 60, 298, 81, g->now, NULL);
    text(160 - (int)strlen(title) * LETTER / 2, 76, STYLE_GOLD, title);
    shape(FLAT, x - 3, y - 3, x + PORTRAIT_SIZE + 3, y + PORTRAIT_SIZE + 3, ALL_ROUND, 2, PAL_INK);
    shape(FLAT, x - 2, y - 2, x + PORTRAIT_SIZE + 2, y + PORTRAIT_SIZE + 2, ALL_ROUND, 1, team(TEAM, g->now));
    text(x + PORTRAIT_SIZE + 12, y + 14, STYLE_GOLD, leader);
    text(x + PORTRAIT_SIZE + 12, y + 28, STYLE_PLAIN, turn);
    text(x + PORTRAIT_SIZE + 12, y + 40, STYLE_PLAIN, number);
    text(160 - (int)strlen(what) * LETTER / 2, 160, STYLE_GOLD, what);
    show_items();
    portrait_leader(people, x, y);
}

// --- The title. art/make_title.py draws its pictures. ---

#define TITLE_LETTER 7
#define TITLE_LINE 13
#define TITLE_MIDDLE 154            // the border takes some room on the right

static void picture(sprite_t *s, int x, int y)
{
    show_items();                                   // what it lies on comes first
    rdpq_set_mode_standard();
    rdpq_mode_alphacompare(1);
    rdpq_sprite_blit(s, x, y, NULL);
}

static void title_text(int x, int y, uint32_t color, const char *words)
{
    rdpq_set_prim_color(RGB(color));
    for (; *words; words++, x += TITLE_LETTER) {
        int at = *words - ' ';
        if (at > 0 && at < 96) rdpq_sprite_blit(title_letters, x, y, &(rdpq_blitparms_t){.s0 = at % 16 * 8, .t0 = at / 16 * 12, .width = 8, .height = 12});
    }
}

// --- Setting up a game: the choices on the left, the chosen people on the right ---

#define SETUP_LEFT 12
#define SETUP_RIGHT 308
#define SETUP_TOP 12
#define SETUP_END 229
#define SETUP_LINE 12
#define CARD_LEFT 193               // of the people
#define ABOUT_TOP 170
#define PEOPLE_LEFT 118             // the same, on the page about the peoples

// Some of their land, with their own kind of unit and one more that shows what they are good at.
static void people_scene(int who, int color, int x, int y)
{
    static const uint8_t WITH[PEOPLES + 1] = {[ASHFOLK] = U_SWORDSMAN, [TIDEWARDENS] = U_WORKER, [OAKHOLDERS] = U_GREAT, [STONEKIN] = U_WORKER, [SUNFIELDERS] = U_WORKER,
                                              [FROSTMERE] = U_PIKEMAN, [REEDFOLK] = U_SPEARMAN, [DUSKMARCH] = U_SPEARMAN,
                                              [LAMPWRIGHTS] = U_GREAT, [FARSTEPPE] = U_HORSEMAN, [BRASSHAVEN] = U_WORKER, [HIGHTERRACE] = U_WORKER, [PEOPLES] = U_WARRIOR};
    int people = who < PEOPLES ? who : PEOPLES;
    map_view_scene(color, people, WITH[people], false, x, y);
}

// The list, with the color on the map of whoever a line is about.
static void setup_list(const Title *t, int right, int x, int y)
{
    const Menu *m = &t->menu;
    int top = y + m->at * SETUP_LINE;
    shape(FLAT, SETUP_LEFT + 6, top, right, top + SETUP_LINE, ALL_ROUND, 2, PAL_CHOSEN_LT);
    shape(FLAT, SETUP_LEFT + 7, top + 1, right - 1, top + SETUP_LINE - 1, ALL_ROUND, 1, PAL_CHOSEN);
    for (int i = 0; i < m->count; i++) {
        int line = y + i * SETUP_LINE, player = title_seat(t, i);
        list_line(m, i, x, line + 10);
        if (player < 0) continue;
        shape(FLAT, x - 11, line + 1, x - 2, line + 10, ALL_ROUND, 2, PAL_INK);
        shape(FLAT, x - 10, line + 2, x - 3, line + 9, ALL_ROUND, 1, team(TEAM, player));
    }
}

// Their leader. The picture itself has to come after everything else.
static void setup_leader(int who, int color, int x, int y)
{
    int beside = x + PORTRAIT_SIZE + 4;
    shape(FLAT, x - 3, y - 3, x + PORTRAIT_SIZE + 3, y + PORTRAIT_SIZE + 3, ALL_ROUND, 2, PAL_INK);
    shape(FLAT, x - 2, y - 2, x + PORTRAIT_SIZE + 2, y + PORTRAIT_SIZE + 2, ALL_ROUND, 1, team(TEAM, color));
    small(beside, y + 10, STYLE_GOLD, who < PEOPLES ? PEOPLE[who].name : "Anyone");
    if (who >= PEOPLES) return;
    small(beside, y + 24, STYLE_SOFT, LEADERS[who].title);
    small(beside, y + 34, STYLE_PLAIN, LEADERS[who].name);
}

static void draw_setup(const Title *t)
{
    const Menu *m = &t->menu;
    int who = title_shown(t), seat = title_seat(t, m->at), color = seat < 0 ? 0 : seat, x = SETUP_LEFT + 20, y = SETUP_TOP + 21;
    frame(SETUP_LEFT, SETUP_TOP, SETUP_RIGHT, SETUP_END, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    heading(SETUP_LEFT, SETUP_TOP, SETUP_RIGHT, SETUP_TOP + HEADING, color, "New game");
    setup_list(t, CARD_LEFT - 5, x, y);
    const char *value = strchr(m->lines[m->at].text, '\t');
    if (value && m->lines[m->at].on) {
        text(x + (SETUP_VALUE - 1) * LETTER - 3, y + m->at * SETUP_LINE + 10, STYLE_GOLD, "<");
        text(x + (SETUP_VALUE + (int)strlen(value + 1)) * LETTER + 2, y + m->at * SETUP_LINE + 10, STYLE_GOLD, ">");
    }

    box(CARD_LEFT - 1, SETUP_TOP + HEADING + 4, CARD_LEFT, ABOUT_TOP - 4, PAL_STONE_DK);
    x = CARD_LEFT + 5, y = SETUP_TOP + 24;
    setup_leader(who, color, x, y);
    if (who < PEOPLES) {
        for (int i = 0; i < 2; i++) small(x - 2, y + PORTRAIT_SIZE + 13 + i * 9, STYLE_GOLD, TRAIT[PEOPLE[who].traits[i]].name);
        small(x - 2, y + PORTRAIT_SIZE + 33, STYLE_PLAIN, OWN_UNIT[who].info.name);
        small(x - 2, y + PORTRAIT_SIZE + 42, STYLE_PLAIN, OWN_BUILDING[who].info.name);
    }
    box(SETUP_LEFT + 8, ABOUT_TOP - 4, SETUP_RIGHT - 8, ABOUT_TOP - 3, PAL_STONE_DK);
    for (int i = 0; i < 2; i++) text(SETUP_LEFT + PAD, ABOUT_TOP + 10 + i * 11, STYLE_PLAIN, m->about[i]);
    text(SETUP_LEFT + PAD, SETUP_END - 7, STYLE_GOLD, m->foot);
    show_items();
    portrait_leader(who, x, y);
    people_scene(who, color, CARD_LEFT + 7, ABOUT_TOP - 45);
}

// All the peoples on the left, and what the chosen one is good at on the right.
static void draw_peoples(const Title *t)
{
    const Menu *m = &t->menu;
    int who = title_shown(t), x = PEOPLE_LEFT + 8, y = SETUP_TOP + 24;
    frame(SETUP_LEFT, SETUP_TOP, SETUP_RIGHT, SETUP_END, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    heading(SETUP_LEFT, SETUP_TOP, SETUP_RIGHT, SETUP_TOP + HEADING, t->chooser, m->title);
    setup_list(t, PEOPLE_LEFT - 5, SETUP_LEFT + 20, SETUP_TOP + 21);
    box(PEOPLE_LEFT - 1, SETUP_TOP + HEADING + 4, PEOPLE_LEFT, SETUP_END - 20, PAL_STONE_DK);
    setup_leader(who, t->chooser, x, y);
    if (m->note[0]) wrapped(x + PORTRAIT_SIZE + 48, y + 24, STYLE_SOFT, m->note, 15, 3);
    if (who >= PEOPLES) wrapped(x - 2, y + PORTRAIT_SIZE + 14, STYLE_PLAIN, "Whoever comes along. You will find out when you meet.", 34, 3);
    for (int i = 0; i < 4 && m->about[i][0]; i++) {
        char name[MENU_WIDTH + 2];
        int tab = strcspn(m->about[i], "\t"), line = y + PORTRAIT_SIZE + 14 + i * 21;
        snprintf(name, sizeof name, "%.*s", tab, m->about[i]);
        small(x - 2, line, STYLE_GOLD, name);
        small(x - 2, line + SMALL_LINE, STYLE_PLAIN, m->about[i] + tab + 1);
    }
    text(SETUP_LEFT + PAD, SETUP_END - 7, STYLE_GOLD, m->foot);
    show_items();
    portrait_leader(who, x, y);
    people_scene(who, t->chooser, SETUP_RIGHT - 106, SETUP_END - 54);
}

void hud_draw_title(const Title *t)
{
    if (t->page == PAGE_SETUP) { draw_setup(t); return; }
    if (t->page == PAGE_PEOPLES) { draw_peoples(t); return; }
    int rows = t->menu.count + (t->page == PAGE_GAMES && t->newest >= 0);       // one more for what the buttons do
    int y = 222 - rows * TITLE_LINE;
    int left = TITLE_MIDDLE - TITLE_WIDTH * TITLE_LETTER / 2, right = left + TITLE_WIDTH * TITLE_LETTER, bottom = y + rows * TITLE_LINE;
    picture(title_corner, 320 - title_corner->width, 0);
    picture(title_side, 320 - title_side->width, title_corner->height);
    picture(title_logo, TITLE_MIDDLE - 14 - title_logo->width / 2, 18);
    int sticker = y - 8 - title_sticker->height;    // three saved games push it up, as far as the logo
    sticker = sticker > 54 ? 54 : sticker < 47 ? 47 : sticker;
    picture(title_sticker, TITLE_MIDDLE - 14 - title_sticker->width / 2, sticker);
    frame(left - 12, y - 8, right + 12, bottom + 6, ALL_ROUND, PAL_FOG_LT, PAL_FOG);
    shape(CLOTH, left - 6, y + t->menu.at * TITLE_LINE - 2, right + 6, y + t->menu.at * TITLE_LINE + 11, ALL_ROUND, 2, PAL_TEAM0_DK);
    show_items();
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_TEX_FLAT);
    rdpq_mode_alphacompare(1);
    for (int i = 0; i < t->menu.count; i++)
        title_text(left, y + i * TITLE_LINE, !t->menu.lines[i].on ? PAL_STONE : i == t->menu.at ? PAL_CURSOR : PAL_SNOW, t->menu.lines[i].text);
    title_text(left, bottom - TITLE_LINE + 1, PAL_STONE, rows > t->menu.count ? t->menu.foot : "");
}

void hud_draw(const Game *shown, const Player *p, const Game *now, Camera cam, const char *busy)
{
    face_count = 0, drawing.tech = -1;
    draw_screen(shown, p, now, cam, busy);
    if (p->tip && !busy) { draw_tip(p, now->now); drawing.tech = -1; }         // its picture would lie on top
    show_items();
    for (int i = 0; i < face_count; i++) {
        if (faces[i].type == FACE_LEADER) portrait_leader(faces[i].team, faces[i].x, faces[i].y);
        else portrait_unit(now, faces[i].type, faces[i].team, faces[i].x, faces[i].y);
    }
    show_world(cam);
    if (drawing.tech >= 0) portrait_tech(drawing.tech, drawing.x, drawing.y);
}
