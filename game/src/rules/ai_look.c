// What a rival sees: dangers, lands, and good places for a city.
#include "ai_parts.h"

#include <string.h>
#include "city.h"
#include "wild.h"

int ai_center_defense(const Game *g, int city)
{
    Point c = g->cities[city].center;
    if (sees(g, c)) return combat_defense_strength(g, U_SWORDSMAN, c) / 100;
    int owner = g->cities[city].owner, guess = combat_town_guess(g, city, ai.player) * UNSEEN_GUARD;
    int known = owner < MAX_PLAYERS ? ai.best_guard[owner] : NO_UNIT;
    if (known != NO_UNIT && g->units[known].active && g->units[known].owner == owner) {
        int such = combat_defense_full(g, U_SWORDSMAN, c, known);
        if (such > guess) guess = such;
    }
    return guess / 100;
}

// Strangers' soldiers near its cities, even in peace. Those at home in their own towns do not count.
void ai_look_for_gathering(Game *g)
{
    Player_State *me = &g->players[ai.player];
    int seen = 0;
    memset(ai.worry, 0, sizeof ai.worry);
    ai.wary = -1;
    static int from[MAX_CITIES][MAX_PLAYERS];
    memset(from, 0, sizeof from);
    memset(ai.seen_men, 0, sizeof ai.seen_men);
    memset(ai.open_guns, 0, sizeof ai.open_guns);
    for (int p = 0; p < MAX_PLAYERS; p++) ai.best_guard[p] = NO_UNIT;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner == ai.player || unit_is_civilian(u->type) || !sees(g, u->at) || unit_aboard(g, i) || wild_guard(g, u)) continue;
        ai.seen_men[u->owner][u->type] += unit_men(u);
        if (u->owner >= MAX_PLAYERS || !unit_is_soldier(u->type)) continue;
        int16_t *guard = &ai.best_guard[u->owner];
        if (unit_of(g, u)->range < 2 && (*guard == NO_UNIT || unit_of(g, u)->defense > unit_of(g, &g->units[*guard])->defense)) *guard = i;
        const Tile *t = &g->tiles[u->at.y][u->at.x];
        if (t->density && g->cities[t->city].owner == u->owner) continue;
        if (unit_of(g, u)->range > 1) ai.open_guns[u->owner] += unit_men(u);
        for (int c = 0; c < g->city_count; c++)
            if (mine(g, c) && far(g->cities[c].center, u->at) <= WARY_REACH) from[c][u->owner] += unit_of(g, u)->attack * unit_men(u) * (HEALTH - u->damage / 2) / HEALTH;
    }
    int worst = 0;
    for (int c = 0; c < g->city_count; c++) {
        if (!mine(g, c)) continue;
        int defense = center_defense(g, c);
        for (int p = 0; p < g->player_count; p++) {
            if (me->wary >> p & 1 && from[c][p] >= WARY_LEAST / 2) seen |= 1 << p;      // it takes less to stay so
            if (from[c][p] < WARY_LEAST || from[c][p] <= defense) continue;
            ai.worry[c] += from[c][p];
            seen |= 1 << p;
        }
        if (ai.worry[c] > worst) { worst = ai.worry[c]; ai.wary = c; }
    }
    for (int p = 0; p < g->player_count; p++)
        if ((seen & ~me->wary) >> p & 1 && g->players[p].human && !at_war(g, ai.player, p)) event_add(g, (Event){.kind = EVENT_WARY, .who = ai.player, .other = p});
    me->wary = (me->wary & 0xF0) | seen;             // the upper half: allies
}

void ai_look(const Game *g)
{
    memset(ai.danger, 0, sizeof ai.danger);
    ai.sea_foes = false;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || !at_war(g, ai.player, u->owner) || unit_is_civilian(u->type) || !sees(g, u->at) || unit_aboard(g, i) || wild_guard(g, u)) continue;
        // A galley may be full of soldiers.
        int power = unit_capacity(u->type) ? 10 : unit_of(g, u)->attack * (u->squad ? 2 : 1);
        ai.sea_foes |= unit_is_boat(u->type);
        int reach = unit_full_moves(g, u->type, u->owner) + 1, attack = power * (HEALTH - u->damage / 2) / HEALTH;
        for (int y = u->at.y - reach; y <= u->at.y + reach; y++)
            for (int x = u->at.x - reach; x <= u->at.x + reach; x++)
                if (map_inside(x, y)) ai.danger[y][x] += attack;
    }
    ai.threatened = -1;
    int worst = 0;
    for (int i = 0; i < g->city_count; i++) {
        Point c = g->cities[i].center;
        if (!mine(g, i) || ai.danger[c.y][c.x] <= worst) continue;
        worst = ai.danger[c.y][c.x];
        ai.threatened = i;
    }
}

// Which lands are its own. Before the first city, wherever its people stand.
void ai_look_at_lands(const Game *g)
{
    path_regions(g, ai.player, ai.region);
    memset(ai.home, 0, sizeof ai.home);
    ai.boats = 0;
    bool any = false;
    for (int i = 0; i < g->city_count; i++) if (mine(g, i)) any = ai.home[region_at(g->cities[i].center)] = true;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner != ai.player) continue;
        ai.boats += unit_is_boat(u->type);
        if (!any && !unit_is_boat(u->type)) ai.home[region_at(u->at)] = true;
    }
    ai.home[0] = false;
}

// tight: is it nearer to a city than a site should be?
static int site_worth(const Game *g, int x, int y, bool *tight)
{
    // Workers can make farms almost anywhere, but only woods and hills make much: a city without them stays slow.
    static const int8_t WORTH[] = {[T_OCEAN] = 0, [T_COAST] = 2, [T_GRASS] = 2, [T_PLAINS] = 2, [T_FOREST] = 3, [T_HILLS] = 3, [T_MOUNTAIN] = 0};
    if (g->city_count >= MAX_CITIES - CITIES_LEFT) return -1;
    if (!map_buildable(g, x, y) || !knows(g, ai.player, (Point){x, y}) || g->tiles[y][x].density) return -1;
    int holder = land_holder(g, x, y);
    if (holder != NOBODY && holder != ai.player) return -1;
    *tight = false;
    for (int i = 0; i < g->city_count; i++) {
        int d = far(g->cities[i].center, (Point){x, y});
        if (d < TIGHT_SPACING) return -1;
        *tight |= d < SITE_SPACING;
    }
    int total = 0;
    for (int v = -3; v <= 3; v++)
        for (int u = -3; u <= 3; u++) {
            if (!map_inside(x + u, y + v)) continue;
            const Tile *t = &g->tiles[y + v][x + u];
            if (t->density || t->worked) continue;
            total += WORTH[t->terrain] + (t->river ? 1 : 0) + (good_seen(g, ai.player, t) ? 4 : 0);
        }
    total = total * 2 / 3 + (g->tiles[y][x].river ? 5 : 0);
    return total > 127 ? 127 : total;
}

// One more place where a city would fit, if it is not too near those found already.
static void add_apart(Point *places, int *count, Point at, int spacing)
{
    if (*count == MAX_CITIES) return;
    for (int i = 0; i < *count; i++) if (far(places[i], at) < spacing) return;
    places[(*count)++] = at;
}

void ai_weigh_sites(const Game *g, int row)
{
    if (row == 0) {
        ai.best_site = ai.sites = ai.rooms = ai.far_sites = ai.far_worth = 0;
        memset(ai.region_sites, 0, sizeof ai.region_sites);
    }
    int capital = player_capital(g, ai.player);
    for (int y = row; y < row + SITE_ROWS && y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            bool tight = false;
            int worth = site_worth(g, x, y, &tight);
            ai.site[y][x] = tight ? -1 : worth;
            ai.tight[y][x] = tight ? worth : -1;
            if (tight || worth <= 0) continue;
            int region = ai.region[y][x];
            if (ai.region_sites[region] < 255) ai.region_sites[region]++;
            if (!ai.home[region]) {
                int nice = worth * 2 - (capital >= 0 ? far(g->cities[capital].center, (Point){x, y}) : 0);
                ai.far_sites++;
                if (nice > ai.far_worth) { ai.far_worth = nice; ai.far_site = (Point){x, y}; }
                continue;
            }
            ai.sites++;
            add_apart(ai.room, &ai.rooms, (Point){x, y}, SITE_SPACING);
            if (worth > ai.best_site) ai.best_site = worth;
        }
}

bool ai_sails(const Unit *u) { return u->order == ORDER_GOTO; }     // a rival's galley that is under way

// Starts on a field that covers the whole map; ai_step goes on with it.
void ai_seek(const Game *g, bool sea, const Point *goals, int count, int limit, PathField *out)
{
    path_begin(g, ai.player, sea, goals, count, limit);
    ai.seeking = out;
}

// Boats that lie still are in the way of all others.
void ai_seek_at_sea(const Game *g, const Point *goals, int count, PathField *out)
{
    ai_seek(g, true, goals, count, 120, out);
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->active && unit_is_boat(u->type) && (u->owner == ai.player ? !ai_sails(u) : sees(g, u->at))) path_crowded(u->at);
    }
}
