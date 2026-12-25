#include "hud.h"

#include <libdragon.h>
#include <string.h>
#include "city_card.h"
#include "map_view.h"
#include "names.h"
#include "tree.h"
#include "../n64/replay.h"
#include "../rules/players.h"
#include "../palette.h"
#include "../rules/map.h"
#include "../rules/rules.h"

#define FONT_ID 1
#define MARGIN 16           // TVs can hide the edges of the picture
#define LETTER 6
#define LINE 10
#define RGB(pal) RGBA32((pal) >> 16 & 255, (pal) >> 8 & 255, (pal) & 255, 255)

enum { STYLE_PLAIN, STYLE_FAINT, STYLE_GOLD, STYLE_FOOD, STYLE_PRODUCTION, STYLE_TRADE, STYLES };
static const uint32_t TEAM[] = {PAL_TEAM0, PAL_TEAM1, PAL_TEAM2, PAL_TEAM3};
static const uint32_t TEAM_DARK[] = {PAL_TEAM0_DK, PAL_TEAM1_DK, PAL_TEAM2_DK, PAL_TEAM3_DK};

static sprite_t *title_logo, *title_letters, *title_corner, *title_side, *title_sticker;

void hud_init(void)
{
    static const uint32_t COLORS[] = {PAL_SNOW, PAL_FAINT, PAL_CURSOR, PAL_FOOD, PAL_PRODUCTION, PAL_TRADE};
    rdpq_font_t *font = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO);
    for (int i = 0; i < STYLES; i++)
        rdpq_font_style(font, i, &(rdpq_fontstyle_t){.color = RGB(COLORS[i]), .outline_color = RGB(PAL_INK)});
    rdpq_text_register_font(FONT_ID, font);
    title_logo = sprite_load("rom:/title_logo.ci4.sprite");
    title_letters = sprite_load("rom:/title_letters.ci4.sprite");
    title_corner = sprite_load("rom:/title_corner.ci4.sprite");
    title_side = sprite_load("rom:/title_side.ci4.sprite");
    title_sticker = sprite_load("rom:/title_sticker.ci8.sprite");
}

// Laying out letters is slow, and most frames say the same as the last. So the boxes and
// words of a frame are listed first, and only drawn anew if something in the list changed.
#define ITEMS 160
#define WORDS 4096
typedef struct { int16_t x0, y0, x1, y1, words; uint8_t style; color_t color; } Item;     // words: place in `said`, or -1 for a box
static Item items[ITEMS];
static char said[WORDS];
static int item_count, said_count;

static void show_items(void)
{
    static Replay replay;
    if (!item_count) return;
    uint32_t key = item_count;
    for (int i = 0; i < item_count; i++) {
        const Item *t = &items[i];
        key = replay_mix(replay_mix(key, (uint32_t)t->x0 << 16 | (uint16_t)t->y0), t->style);
        if (t->words < 0) key = replay_mix(replay_mix(key, (uint32_t)t->x1 << 16 | (uint16_t)t->y1), color_to_packed32(t->color));
        else for (const char *c = &said[t->words]; *c; c++) key = replay_mix(key, *c);
    }
    if (!replay_run(&replay, key)) {
        for (int i = 0; i < item_count; i++) {
            const Item *t = &items[i];
            if (t->words < 0) {
                rdpq_set_mode_fill(t->color);
                rdpq_fill_rectangle(t->x0, t->y0, t->x1, t->y1);
            } else rdpq_text_printn(&(rdpq_textparms_t){.style_id = t->style}, FONT_ID, t->x0, t->y0, &said[t->words], strlen(&said[t->words]));
        }
        replay_end(&replay);
    }
    item_count = said_count = 0;
}

static void box(int x0, int y0, int x1, int y1, color_t color)
{
    if (item_count == ITEMS) show_items();
    items[item_count++] = (Item){x0 < 0 ? 0 : x0, y0 < 0 ? 0 : y0, x1 > 320 ? 320 : x1, y1 > 240 ? 240 : y1, -1, 0, color};
}

static void text(int x, int y, int style, const char *words)
{
    int bytes = strlen(words) + 1;
    if (item_count == ITEMS || said_count + bytes > WORDS) show_items();
    if (bytes > WORDS) return;
    memcpy(&said[said_count], words, bytes);
    items[item_count++] = (Item){.x0 = x, .y0 = y, .words = said_count, .style = style};
    said_count += bytes;
}

static void text_right(int y, int style, const char *words) { text(320 - MARGIN - (int)strlen(words) * LETTER, y, style, words); }

void hud_draw_cities(const Game *g, Camera cam)
{
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (!(g->tiles[c->center.y][c->center.x].seen >> g->now & 1) || !motion_in_view(cam, c->center.x, c->center.y)) continue;
        if (g->tiles[c->center.y][c->center.x].density == 0) continue;
        char label[32];
        int x, y, width = snprintf(label, sizeof label, "%s%s %d", player_capital(g, c->name / 16) == i ? "*" : "", city_name(g, i), c->population) * LETTER;
        map_view_place(cam, c->center.x, c->center.y, &x, &y);
        x += 16 - width / 2;
        y += 15;
        box(x - 3, y, x + width + 3, y + 10, RGB(TEAM_DARK[c->owner]));
        if (c->damage) box(x - 3, y + 10, x - 3 + (width + 6) * (HEALTH - c->damage) / HEALTH, y + 12, RGB(PAL_BANNER));
        text(x, y + 8, STYLE_PLAIN, label);
    }
}

static void draw_menu(const Menu *m)
{
    int infos = (m->info[0][0] != 0) + (m->info[1][0] != 0), rows = m->count < MENU_ROWS ? m->count : MENU_ROWS;
    int height = 17 + (infos ? infos * LINE + 3 : 0) + rows * LINE + (m->note[0] ? LINE + 3 : 0) + 16;
    int y = 116 - height / 2, x0 = MARGIN + 2, x1 = 320 - MARGIN - 2, x = x0 + 7;
    box(x0 - 2, y - 2, x1 + 2, y + height + 2, RGB(PAL_INK));
    box(x0, y, x1, y + height, RGB(PAL_FOG));
    box(x0, y, x1, y + 14, RGB(TEAM_DARK[m->team % MAX_PLAYERS]));
    box(x0, y + 14, x1, y + 15, RGB(TEAM[m->team % MAX_PLAYERS]));
    text(x, y + 10, STYLE_PLAIN, m->title);
    y += 17;
    for (int i = 0; i < 2; i++) if (m->info[i][0]) text(x, (y += LINE) - 2, STYLE_PLAIN, m->info[i]);
    if (infos) y += 3;
    if (m->at >= 0 && m->count) box(x0 + 2, y + (m->at - m->top) * LINE, x1 - 2, y + (m->at - m->top + 1) * LINE, RGB(PAL_FOREST_DK));
    int top = m->at < 0 ? 0 : m->top;
    for (int i = top; i < m->count && i < top + MENU_ROWS; i++)
        text(x, y + (i - top) * LINE + 8, m->at < 0 ? STYLE_PLAIN : !m->lines[i].on ? STYLE_FAINT : i == m->at ? STYLE_GOLD : STYLE_PLAIN, m->lines[i].text);
    if (top > 0) text(x1 - 12, y + 8, STYLE_FAINT, "^^");
    if (top + MENU_ROWS < m->count) text(x1 - 12, y + (MENU_ROWS - 1) * LINE + 8, STYLE_FAINT, "v");
    y += rows * LINE;
    if (m->note[0]) text(x, (y += LINE + 3) - 2, STYLE_PLAIN, m->note);
    text(x, y + 11, STYLE_FAINT, m->foot);
}

// --- The tree of technologies ---

#define TREE_WIDE 90                // from one column to the next
#define TREE_HIGH 17
#define TREE_BOX 72
#define TREE_LEFT 18
#define TREE_RIGHT 302
#define TREE_TOP 44

static int tree_x(int tech, int scroll) { return TREE_LEFT + 6 + tree_place(tech).column * TREE_WIDE - scroll; }
static int tree_y(int tech) { return TREE_TOP + tree_place(tech).row * TREE_HIGH; }

static void tree_fill(int x0, int y0, int x1, int y1, uint32_t pal)
{
    if (x0 < TREE_LEFT) x0 = TREE_LEFT;
    if (x1 > TREE_RIGHT) x1 = TREE_RIGHT;
    if (x1 > x0) box(x0, y0, x1, y1, RGB(pal));
}

// Along the row of what is needed, then up or down just before the box it leads to.
static void tree_line(int from, int to, int scroll, uint32_t pal)
{
    int x0 = tree_x(from, scroll) + TREE_BOX, y0 = tree_y(from) + 6, x1 = tree_x(to, scroll), y1 = tree_y(to) + 6;
    int turn = x1 - 15 + tree_place(from).row * 2;              // lines from different rows keep apart
    tree_fill(x0, y0, turn + 1, y0 + 1, pal);
    tree_fill(turn, y0 < y1 ? y0 : y1, turn + 1, (y0 < y1 ? y1 : y0) + 1, pal);
    tree_fill(turn, y1, x1, y1 + 1, pal);
}

static void draw_tree(const Menu *m, const Game *g)
{
    int at = m->at < 0 ? 0 : m->at, scroll = tree_place(at).column * TREE_WIDE - TREE_WIDE;
    int most = 6 + TREE_COLUMNS * TREE_WIDE - (TREE_RIGHT - TREE_LEFT) - 6;
    scroll = scroll < 0 ? 0 : scroll > most ? most : scroll;
    box(TREE_LEFT - 2, 25, TREE_RIGHT + 2, 235, RGB(PAL_INK));
    box(TREE_LEFT, 27, TREE_RIGHT, 233, RGB(PAL_FOG));
    box(TREE_LEFT, 27, TREE_RIGHT, 40, RGB(TEAM_DARK[g->now]));
    text(TREE_LEFT + 7, 37, STYLE_PLAIN, m->title);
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
        tree_fill(x, y, x + TREE_BOX, y + 13, now ? PAL_WOOD_DK : known ? PAL_FOREST_DK : open ? PAL_TEAM1_DK : PAL_INK);
        // A name that would run over the edge is left out; the box still shows there is more.
        if (x >= TREE_LEFT && x + TREE_BOX <= TREE_RIGHT + 3) text(x + 3, y + 9, now ? STYLE_GOLD : known || open ? STYLE_PLAIN : STYLE_FAINT, TECHNOLOGIES[t].name);
    }
    TreeText words;
    tree_describe(&words, g, at);
    int y = TREE_TOP + TREE_ROWS * TREE_HIGH;
    box(TREE_LEFT, y, TREE_RIGHT, y + 1, RGB(PAL_STONE_DK));
    for (int i = 0; i < TREE_LINES; i++) text(TREE_LEFT + 5, y + 12 + i * LINE, i ? STYLE_PLAIN : STYLE_GOLD, words.lines[i]);
    text(TREE_LEFT + 5, 229, STYLE_FAINT, m->foot);
}

// The land under the cursor, in the corner above the bottom bar. The colors are
// those of the dots on the map.
static void draw_card(const TileCard *c, uint32_t edge)
{
    const struct { int amount; const char *name; } PARTS[] = {{c->gives.food, "food"}, {c->gives.production, "prod"}, {c->gives.trade, "trade"}};
    char parts[3][12] = {"", "", ""}, cover[20] = "";
    int yields = 0, letters = strlen(c->name), rows = 1;
    for (int i = 0; i < 3; i++) if (PARTS[i].amount) yields += snprintf(parts[i], sizeof parts[i], "%d %s", PARTS[i].amount, PARTS[i].name) + 1;
    if (c->cover) snprintf(cover, sizeof cover, "Defense +%d%%", c->cover);
    if ((int)strlen(c->built) > letters) letters = strlen(c->built);
    if (yields - 1 > letters) letters = yields - 1;
    if ((int)strlen(cover) > letters) letters = strlen(cover);
    rows += (c->built[0] != 0) + (yields > 0) + (cover[0] != 0);
    int x = 320 - MARGIN - letters * LETTER, y = 203 - 4 - rows * LINE;
    box(x - 6, y - 1, 320, y, RGB(edge));
    box(x - 6, y, x - 5, 203, RGB(edge));
    box(x - 5, y, 320, 203, RGB(PAL_FOG));
    text(x, y += LINE, STYLE_GOLD, c->name);
    if (c->built[0]) text(x, y += LINE, STYLE_PLAIN, c->built);
    if (yields) {
        y += LINE;
        for (int i = 0, at = x; i < 3; i++) if (parts[i][0]) { text(at, y, STYLE_FOOD + i, parts[i]); at += ((int)strlen(parts[i]) + 1) * LETTER; }
    }
    if (cover[0]) text(x, y + LINE, STYLE_PLAIN, cover);
}

static void draw_top(const Game *g)
{
    char words[MENU_WIDTH + 2];
    const Player_State *p = &g->players[g->now];
    box(0, 0, 320, 24, RGB(PAL_FOG));
    box(0, 24, 320, 25, RGB(TEAM_DARK[g->now % MAX_PLAYERS]));
    snprintf(words, sizeof words, "Turn %d", g->turn);
    text(MARGIN, 19, STYLE_PLAIN, words);
    if (g->player_count < 1) return;
    snprintf(words, sizeof words, "Gold %d (%+d)", p->gold, p->gold_rate);
    text(MARGIN + 66, 19, STYLE_GOLD, words);
    bool learning = p->researching < TECHS;
    if (!research_words(g, words, sizeof words)) snprintf(words, sizeof words, "Land %d%%", p->land * 100 / (g->land ? g->land : 1));
    else if (learning) {                                        // how far along it is
        int width = (int)strlen(words) * LETTER, x = 320 - MARGIN - width;
        box(x, 22, x + width, 23, RGB(PAL_STONE_DK));
        box(x, 22, x + width * tech_progress(g, g->now) / 100, 23, RGB(PAL_CURSOR));
    }
    text_right(19, learning ? STYLE_PLAIN : STYLE_GOLD, words);
}

// --- The city screen: its land on the left, what to make on the right ---

#define LIST_X 168
#define LAND_END 177                // the land and the list above, numbers below

static void draw_tab(int x, bool on, const char *words)
{
    if (on) box(x, 28, x + 62, 40, RGB(PAL_MARK));
    if (on) box(x + 1, 29, x + 61, 39, RGB(PAL_TEAM0_DK));
    text(x + 31 - (int)strlen(words) * LETTER / 2, 37, on ? STYLE_GOLD : STYLE_FAINT, words);
}

static void draw_city(const Menu *m, const Game *g, int city)
{
    const City *c = &g->cities[city];
    const Player_State *p = &g->players[g->now];
    uint32_t dark = TEAM_DARK[m->team % MAX_PLAYERS];
    char words[CITY_LINE + 2];
    CityCard card;
    city_card(g, city, &card);

    box(0, 0, 320, 24, RGB(dark));
    box(0, 24, 320, 25, RGB(TEAM[m->team % MAX_PLAYERS]));
    text(MARGIN, 19, STYLE_PLAIN, card.name);
    snprintf(words, sizeof words, "Turn %d  Gold %d (%+d)", g->turn, p->gold, p->gold_rate);
    text_right(19, STYLE_GOLD, words);

    box(LIST_X, 25, LIST_X + 1, LAND_END, RGB(dark));
    box(LIST_X + 1, 25, 320, LAND_END, RGB(PAL_FOG));
    text(LIST_X + 4, 37, STYLE_GOLD, "<");
    draw_tab(LIST_X + 11, !c->tall, "Wide");
    draw_tab(LIST_X + 74, c->tall, "Up");
    text(LIST_X + 138, 37, STYLE_GOLD, ">");
    int x = LIST_X + 6, y = 53;
    text(x + LETTER, 51, STYLE_FAINT, "To make       turns");
    box(LIST_X + 3, y + (m->at - m->top) * LINE, 317 - 13, y + (m->at - m->top + 1) * LINE, RGB(PAL_FOREST_DK));
    for (int i = m->top; i < m->count && i < m->top + MENU_ROWS; i++)
        text(x, y + (i - m->top) * LINE + 8, !m->lines[i].on ? STYLE_FAINT : i == m->at ? STYLE_GOLD : STYLE_PLAIN, m->lines[i].text);
    if (m->top > 0) text(308, y + 8, STYLE_FAINT, "^");
    if (m->top + MENU_ROWS < m->count) text(308, y + (MENU_ROWS - 1) * LINE + 8, STYLE_FAINT, "v");
    y = 154;
    const char *rest = m->note;
    for (int row = 0; row < 2 && *rest; row++) {
        int n = wrap_words(rest, CITY_LIST_WIDTH);
        snprintf(words, sizeof words, "%.*s", n, rest);
        text(x, y += LINE, STYLE_FAINT, words);
        rest += n + (rest[n] == ' ');
    }

    box(0, LAND_END, 320, LAND_END + 1, RGB(dark));
    box(0, LAND_END + 1, 320, 240, RGB(PAL_FOG));
    snprintf(words, sizeof words, "Food %+d", card.food);
    text(MARGIN, 188, STYLE_FOOD, words);
    snprintf(words, sizeof words, "Production %d", card.production);
    text(MARGIN + 66, 188, STYLE_PRODUCTION, words);
    snprintf(words, sizeof words, "Trade %d", card.trade);
    text(MARGIN + 168, 188, STYLE_TRADE, words);
    text(MARGIN, 199, STYLE_PLAIN, card.people);
    text(MARGIN, 210, card.stuck ? STYLE_PRODUCTION : STYLE_PLAIN, card.growth);
    text_right(210, STYLE_GOLD, "C:where");
    int width = (int)strlen(card.growth) * LETTER;
    box(MARGIN, 212, MARGIN + width, 213, RGB(PAL_STONE_DK));
    box(MARGIN, 212, MARGIN + width * card.grown / 100, 213, RGB(PAL_FOOD));
    text(MARGIN, 224, STYLE_GOLD, card.buttons);
}

static void draw_screen(const Game *shown, const Player *p, const Game *now, Camera cam, const char *busy)
{
    char words[64];
    if (!busy && p->screen == SCREEN_CITY && player_menu(p)) { draw_city(player_menu(p), now, p->city); return; }
    hud_draw_cities(shown, cam);
    draw_top(shown);
    box(0, 203, 320, 204, RGB(TEAM_DARK[shown->now % MAX_PLAYERS]));
    box(0, 204, 320, 240, RGB(PAL_FOG));
    if (busy) text(MARGIN, 214, STYLE_PLAIN, busy);
    else {
        player_info(p, now, words, sizeof words);
        text(MARGIN, 214, STYLE_PLAIN, words);
        if (!player_menu(p)) text(MARGIN, 225, STYLE_GOLD, player_hint(p, now));
    }
    const Menu *menu = busy ? NULL : player_menu(p);
    if (menu && p->screen == SCREEN_RESEARCH) { draw_tree(menu, now); return; }
    if (menu) { draw_menu(menu); return; }
    TileCard card;
    if (!busy && player_card(p, now, &card)) draw_card(&card, TEAM_DARK[now->now % MAX_PLAYERS]);
    int more = p->news_count - NEWS_SHOWN;
    for (int i = 0; i < p->news_count && i < NEWS_SHOWN; i++) {
        int width = (int)strlen(p->news[i]) * LETTER;
        box(MARGIN - 4, 28 + i * 12, MARGIN + width + 4, 39 + i * 12, RGB(PAL_INK));
        text(MARGIN, 37 + i * 12, STYLE_PLAIN, p->news[i]);
        if (i < NEWS_SHOWN - 1 || more <= 0) continue;
        char rest[12];
        snprintf(rest, sizeof rest, "+%d", more);
        box(MARGIN + width + 4, 28 + i * 12, MARGIN + width + 8 + 2 * LETTER, 39 + i * 12, RGB(PAL_INK));
        text(MARGIN + width + 6, 37 + i * 12, STYLE_GOLD, rest);
    }
}

void hud_draw_pass(const Game *g, bool working, bool own_controller)
{
    char title[MENU_WIDTH + 2], turn[MENU_WIDTH + 2], what[MENU_WIDTH + 2];
    snprintf(title, sizeof title, "%s, your turn", people_name(g, g->now));
    snprintf(turn, sizeof turn, "Player %d   Turn %d", g->now + 1, g->turn);
    if (own_controller && g->now) snprintf(what, sizeof what, "Controller %d or 1: press A when ready", g->now + 1);
    else if (own_controller) snprintf(what, sizeof what, "Controller 1: press A when ready");
    else snprintf(what, sizeof what, "Pass the controller, then press A");
    box(0, 0, 320, 240, RGB(PAL_INK));
    if (working) { text(160 - 18 * LETTER / 2, 122, STYLE_PLAIN, "The world moves..."); return; }
    box(24, 84, 296, 156, RGB(TEAM[g->now]));
    box(26, 86, 294, 154, RGB(PAL_FOG));
    box(26, 86, 294, 104, RGB(TEAM_DARK[g->now]));
    text(160 - (int)strlen(title) * LETTER / 2, 98, STYLE_PLAIN, title);
    text(160 - (int)strlen(turn) * LETTER / 2, 122, STYLE_PLAIN, turn);
    text(160 - (int)strlen(what) * LETTER / 2, 142, STYLE_GOLD, what);
    show_items();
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

void hud_draw_title(const Title *t)
{
    bool setup = t->page == PAGE_SETUP;             // a long list, with no room for the sticker
    int y = 222 - t->menu.count * TITLE_LINE;
    if (setup && y > 116) y = 116;
    int left = TITLE_MIDDLE - TITLE_WIDTH * TITLE_LETTER / 2, right = left + TITLE_WIDTH * TITLE_LETTER, bottom = y + t->menu.count * TITLE_LINE;
    picture(title_corner, 320 - title_corner->width, 0);
    picture(title_side, 320 - title_side->width, title_corner->height);
    picture(title_logo, TITLE_MIDDLE - 14 - title_logo->width / 2, 18);
    if (!setup) picture(title_sticker, TITLE_MIDDLE - 14 - title_sticker->width / 2, 54);
    box(left - 10, y - 6, right + 10, bottom + 4, RGB(PAL_INK));
    box(left - 9, y - 5, right + 9, bottom + 3, RGB(PAL_MARK));
    box(left - 8, y - 4, right + 8, bottom + 2, RGB(PAL_FOG));
    box(left - 6, y + t->menu.at * TITLE_LINE - 2, right + 6, y + t->menu.at * TITLE_LINE + 10, RGB(PAL_TEAM0_DK));
    show_items();
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_TEX_FLAT);
    rdpq_mode_alphacompare(1);
    for (int i = 0; i < t->menu.count; i++)
        title_text(left, y + i * TITLE_LINE, !t->menu.lines[i].on ? PAL_STONE : i == t->menu.at ? PAL_CURSOR : PAL_SNOW, t->menu.lines[i].text);
}

void hud_draw(const Game *shown, const Player *p, const Game *now, Camera cam, const char *busy)
{
    draw_screen(shown, p, now, cam, busy);
    show_items();
}
