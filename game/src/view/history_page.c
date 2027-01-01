#include "history_page.h"

#include <string.h>
#include "names.h"
#include "say.h"
#include "../rules/history.h"
#include "../rules/players.h"

static const char *NAMES[SHOWS] = {"land", "people", "science", "soldiers"};

static int value_of(const Moment *m, int show)
{
    const int VALUES[SHOWS] = {m->land / 2, m->people, m->science, m->soldiers};
    return VALUES[show];
}

bool history_shown(const Game *g, int player, int show)
{
    if (player == g->now || g->win_kind != WIN_NONE) return true;
    return show == SHOW_LAND && g->players[player].relation[g->now] != UNMET;
}

// The next number that is easy to read: 1, 2 or 5 and noughts.
int history_most(const Game *g, int show)
{
    static const int TIMES[] = {1, 2, 5};
    int most = 0;
    for (int p = 0; p < g->player_count; p++) {
        if (!history_shown(g, p, show)) continue;
        for (int i = 0; i <= HISTORY_MOMENTS; i++) {
            Moment m = i < HISTORY_MOMENTS ? g->moments[i][p] : history_now(g, p);
            if (value_of(&m, show) > most) most = value_of(&m, show);
        }
    }
    for (int ten = 1;; ten *= 10) for (int i = 0; i < 3; i++) if (TIMES[i] * ten >= most && TIMES[i] * ten >= 10) return TIMES[i] * ten;
}

static int last_turn(const Game *g) { return g->turn > HISTORY_EVERY ? g->turn : HISTORY_EVERY; }

int history_x(const Game *g, int turn) { return CHART_LEFT + turn * (CHART_RIGHT - CHART_LEFT) / last_turn(g); }

int history_step(const Game *g)
{
    int turns = last_turn(g);
    return turns > 100 ? 50 : turns > 40 ? 20 : 10;
}

static void dot(uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2], int x, int y, int color)
{
    if (x < 0 || x >= WORLD_MAP_W || y < 0 || y >= WORLD_MAP_H) return;
    uint8_t *two = &out[y][x / 2];
    *two = x % 2 ? (*two & 0xF0) | color : (*two & 0x0F) | color << 4;
}

static void fill(uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2], int x0, int y0, int x1, int y1, int color)
{
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) dot(out, x, y, color);
}

// Two dots thick, with no gaps however steep it is.
static void line(uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2], int x0, int y0, int x1, int y1, int color)
{
    int before = y0;
    for (int x = x0; x <= x1; x++) {
        int y = x1 > x0 ? y0 + (y1 - y0) * (x - x0) / (x1 - x0) : y1, top = y < before ? y : before, low = y > before ? y : before;
        fill(out, x, top - 1, x + 1, low + 1, color);
        before = y;
    }
}

static void draw_player(const Game *g, int player, int show, int most, uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2])
{
    int from_x = CHART_LEFT, from_y = CHART_BOTTOM;
    bool begun = true;
    for (int i = 0; i <= HISTORY_MOMENTS; i++) {
        int turn = (i + 1) * HISTORY_EVERY;
        bool now = i == HISTORY_MOMENTS || turn > g->turn;
        if (!now && !history_has(g, i)) { begun = false; continue; }        // saved before there was a history: it starts later
        Moment m = now ? history_now(g, player) : g->moments[i][player];
        int x = history_x(g, now ? g->turn : turn), y = CHART_BOTTOM - value_of(&m, show) * (CHART_BOTTOM - CHART_TOP) / most;
        if (!begun) from_x = x - 1, from_y = y;
        line(out, from_x, from_y, x, y, DOT_TEAM + player);
        from_x = x, from_y = y, begun = true;
        if (now) break;
    }
}

static void draw_wars(const Game *g, uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2])
{
    for (int p = 0, row = 0; p < g->player_count; p++) {
        int since = -1, y = CHART_WARS + row * WAR_HIGH;
        bool any = false;
        if (p == g->now) continue;
        for (int i = 0; i < HISTORY_NOTES && g->notes[i].kind != NOTE_NONE; i++) {
            const Note *n = &g->notes[i];
            bool us = (NOTE_WHO(n) == p && NOTE_OTHER(n) == g->now) || (NOTE_WHO(n) == g->now && NOTE_OTHER(n) == p);
            bool ends = (us && n->kind == NOTE_PEACE) || (n->kind == NOTE_GONE && NOTE_WHO(n) == p);
            if (us && n->kind == NOTE_WAR && since < 0) since = n->turn;
            if (!ends || since < 0) continue;
            fill(out, history_x(g, since), y, history_x(g, n->turn) + 2, y + WAR_HIGH - 1, DOT_TEAM + p);
            any = true, since = -1;
        }
        if (since >= 0) { fill(out, history_x(g, since), y, CHART_RIGHT + 1, y + WAR_HIGH - 1, DOT_TEAM + p); any = true; }
        row += any;
    }
}

void history_paint(const Game *g, int show, uint8_t out[WORLD_MAP_H][WORLD_MAP_W / 2])
{
    int most = history_most(g, show), middle = (CHART_TOP + CHART_BOTTOM) / 2;
    memset(out, 0, WORLD_MAP_H * (WORLD_MAP_W / 2));
    for (int x = CHART_LEFT; x < CHART_RIGHT; x += 4) fill(out, x, CHART_TOP, x + 1, CHART_TOP + 1, DOT_CITY), fill(out, x, middle, x + 1, middle + 1, DOT_CITY);
    fill(out, CHART_LEFT - 1, CHART_TOP, CHART_LEFT, CHART_BOTTOM + 1, DOT_INK);
    fill(out, CHART_LEFT - 1, CHART_BOTTOM + 1, CHART_RIGHT + 1, CHART_BOTTOM + 2, DOT_INK);
    for (int p = 0; p < g->player_count; p++) if (p != g->now && history_shown(g, p, show)) draw_player(g, p, show, most, out);
    draw_player(g, g->now, show, most, out);            // theirs is on top
    draw_wars(g, out);
}

void menu_history(Menu *m, const Game *g, int show)
{
    static const char *TITLES[SHOWS] = {"Share of the land", "People in all cities", "Science each turn", "Soldiers"};
    int others = 0, wars = 0, won = 0, lost = 0;
    menu_clear(m, TITLES[show]);
    m->chart = 1 + show;
    for (int p = 0; p < g->player_count; p++) {
        Moment now = history_now(g, p);
        if (p != g->now) {
            wars += history_count(g, NOTE_WAR, p, g->now) + history_count(g, NOTE_WAR, g->now, p);
            won += history_count(g, NOTE_CITY, g->now, p);
            lost += history_count(g, NOTE_CITY, p, g->now);
        }
        if (!history_shown(g, p, show)) {
            if (g->players[p].relation[g->now] != UNMET) menu_add(m, p, false, "%s\t?", player_name(g, p));       // the wars have their color
            others++;
            continue;
        }
        menu_add(m, p, false, "%s\t%d%s", player_name(g, p), value_of(&now, show), show == SHOW_LAND ? "%" : "");
    }
    if (others && show != SHOW_LAND) SAY(m->note, "You will see the others when the game is over.");
    else if (wars + won + lost) SAY(m->note, "Wars: %d. Cities taken: %d, lost: %d.", wars, won, lost);
    else SAY(m->note, "You have had no wars.");
    m->at = -1;
    SAY(m->foot, "Up, down:%s  Z:map  B:close", NAMES[(show + 1) % SHOWS]);
}
