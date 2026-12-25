#include "wild.h"

#include <stdlib.h>
#include "combat.h"
#include "map.h"
#include "path.h"
#include "players.h"
#include "rules.h"
#include "units.h"

static int far(Point a, Point b)
{
    int dx = abs(a.x - b.x), dy = abs(a.y - b.y);
    return dx > dy ? dx : dy;
}

static int nearest(Point at, const Point *list, int count)
{
    int best = map_size;
    for (int i = 0; i < count; i++) if (far(at, list[i]) < best) best = far(at, list[i]);
    return best;
}

bool wild_guard(const Game *g, const Unit *u) { return u->owner == WILD && g->tiles[u->at.y][u->at.x].camp; }

// Better armed as time goes by, but always behind what players can make.
static int raider_type(const Game *g)
{
    static const uint8_t TYPES[] = {U_WARRIOR, U_HORSEMAN, U_SWORDSMAN, U_KNIGHT};
    int age = g->turn / RAIDER_AGE;
    return TYPES[age > 3 ? 3 : age];
}

static int guard_type(const Game *g) { return g->turn < RAIDER_AGE ? U_ARCHER : g->turn < 2 * RAIDER_AGE ? U_SPEARMAN : U_PIKEMAN; }

// --- A new map ---

// Has its own random numbers, like map_place_goods. Every open tile is as likely as the next.
static void scatter(Game *g, uint32_t *rng, bool camps, int wanted, int apart, const Point *starts, int count, int away)
{
    static Point put[64];
    int placed = 0;
    for (int tries = 0; tries < 4000 && placed < wanted && placed < 64; tries++) {
        Point at = {rng_next(rng) % map_size, rng_next(rng) % map_size};
        Tile *t = &g->tiles[at.y][at.x];
        if (!map_buildable(g, at.x, at.y) || t->good || t->hut || t->camp || t->river || unit_at(g, at) >= 0) continue;
        if (nearest(at, starts, count) < away || nearest(at, put, placed) < apart) continue;
        if (camps) {
            t->camp = 1;
            unit_add(g, guard_type(g), WILD, at);
        } else t->hut = 1;
        put[placed++] = at;
    }
}

void wild_place(Game *g, const Point *starts, int count)
{
    uint32_t rng = g->seed ^ 0x3A1D;
    scatter(g, &rng, true, g->land / CAMP_LAND, CAMP_APART, starts, count, CAMP_AWAY);
    scatter(g, &rng, false, g->land / VILLAGE_LAND, VILLAGE_APART, starts, count, VILLAGE_AWAY);
}

// --- Whoever comes by ---

static void give(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    int player = u->owner, gift = rng_next(&g->rng) % GIFTS, amount = 0;
    Point at = u->at, beside = at;
    if (gift == GIFT_SOLDIERS) {
        for (int y = at.y - 1; y <= at.y + 1; y++)
            for (int x = at.x - 1; x <= at.x + 1; x++)
                if (unit_move_cost(g, (Point){x, y}) && !g->tiles[y][x].density && !g->tiles[y][x].camp && !g->tiles[y][x].hut && unit_at(g, (Point){x, y}) < 0) beside = (Point){x, y};
        if (far(at, beside) == 0 || unit_add(g, g->turn < RAIDER_AGE ? U_WARRIOR : U_HORSEMAN, player, beside) < 0) gift = GIFT_GOLD;
    }
    if (gift == GIFT_GOLD) g->players[player].gold += amount = VILLAGE_GOLD;
    if (gift == GIFT_IDEAS) g->players[player].science += amount = VILLAGE_SCIENCE;
    if (gift == GIFT_MAP) unit_reveal(g, player, at, VILLAGE_MAP);
    event_add(g, (Event){.kind = EVENT_VILLAGE, .who = player, .other = NOBODY, .what = gift, .extra = amount, .at = at});
}

void wild_enter(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    Tile *t = &g->tiles[u->at.y][u->at.x];
    if (u->owner >= MAX_PLAYERS || (!t->hut && !t->camp)) return;
    if (t->hut) {
        t->hut = 0;
        give(g, unit);
    }
    if (t->camp) {
        t->camp = 0;
        g->players[u->owner].gold += CAMP_GOLD;
        event_add(g, (Event){.kind = EVENT_CAMP, .who = u->owner, .other = NOBODY, .extra = CAMP_GOLD, .at = u->at});
    }
}

// --- Raiders ---

static void send_raiders(Game *g)
{
    static const uint8_t QUIET[3] = RAID_QUIET;
    int count = 0, camp = 0;
    for (int i = 0; i < g->unit_count; i++) count += g->units[i].active && g->units[i].owner == WILD;
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            if (!g->tiles[y][x].camp) continue;
            Point at = {x, y};
            if ((g->turn + camp++ * 5) % RAID_TURNS) continue;          // they take turns
            int guard = unit_soldier_at(g, at);
            if (guard < 0) { unit_add(g, guard_type(g), WILD, at); continue; }
            if (g->units[guard].owner == WILD) g->units[guard].type = guard_type(g);
            if (g->turn < QUIET[g->difficulty % 3] || count >= WILD_LIMIT) continue;
            for (int d = 0; d < 9; d++) {
                Point to = {x + d % 3 - 1, y + d / 3 - 1};
                if (!unit_move_cost(g, to) || g->tiles[to.y][to.x].density || unit_at(g, to) >= 0) continue;
                count += unit_add(g, raider_type(g), WILD, to) >= 0;
                break;
            }
        }
}

// The easiest fight beside it, if it is not a hopeless one.
static bool pick_fight(const Game *g, int unit, Point *out)
{
    int best = RAIDER_NERVE;
    Point at = g->units[unit].at;
    for (int y = at.y - 1; y <= at.y + 1; y++)
        for (int x = at.x - 1; x <= at.x + 1; x++) {
            Point to = {x, y};
            if (!combat_can_attack(g, unit, to)) continue;
            int odds = combat_odds(g, unit, to);
            if (odds > best) best = odds, *out = to;
        }
    return best > RAIDER_NERVE;
}

bool wild_step(Game *g, bool *ready, uint16_t *index)
{
    static PathField field;
    if (!*ready) {
        Point goals[MAX_CITIES];
        send_raiders(g);
        for (int i = 0; i < g->city_count; i++) goals[i] = g->cities[i].center;
        path_field(g, WILD, goals, g->city_count, RAID_REACH, field);
        *ready = true;
    }
    while (*index < g->unit_count && (!g->units[*index].active || g->units[*index].owner != WILD)) ++*index;
    if (*index >= g->unit_count) return false;
    int unit = (*index)++;
    for (int steps = 0; steps < 4 && g->units[unit].active && g->units[unit].moves && !wild_guard(g, &g->units[unit]); steps++) {
        Point at = g->units[unit].at, to;
        if (pick_fight(g, unit, &to)) { combat_attack(g, unit, to); break; }
        if (g->tiles[at.y][at.x].density) break;                    // busy burning it
        if (!path_next(g, unit, field, &to) || !unit_move(g, unit, to.x - at.x, to.y - at.y)) break;
    }
    return true;
}
