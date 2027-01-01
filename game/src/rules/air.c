#include "air.h"

#include <stdlib.h>
#include "city.h"
#include "map.h"
#include "players.h"
#include "rules.h"
#include "units.h"

static int apart(Point a, Point b)
{
    int dx = abs(a.x - b.x), dy = abs(a.y - b.y);
    return dx > dy ? dx : dy;
}

bool air_base(const Game *g, int player, Point at, Point *base)
{
    if (!map_inside(at.x, at.y)) return false;
    const Tile *t = &g->tiles[at.y][at.x];
    if (t->density && g->cities[t->city].owner == player) { *base = g->cities[t->city].center; return true; }
    int boat = t->sea ? unit_soldier_at(g, at) : -1;
    if (boat < 0 || g->units[boat].owner != player || g->units[boat].type != U_CARRIER) return false;
    *base = at;
    return true;
}

int air_count(const Game *g, Point base)
{
    int count = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        count += u->active && unit_is_plane(u->type) && u->at.x == base.x && u->at.y == base.y;
    }
    return count;
}

int air_room(const Game *g, Point base) { return g->tiles[base.y][base.x].sea ? CARRIER_ROOM : CITY_PLANES; }

AirTrip air_trip(const Game *g, int unit, Point to)
{
    const Unit *u = &g->units[unit];
    Point base;
    if (!u->active || !unit_is_plane(u->type) || !map_inside(to.x, to.y) || !apart(u->at, to)) return AIR_NO;
    bool home = air_base(g, u->owner, to, &base);
    if (home && !apart(u->at, base)) return AIR_NO;
    if (apart(u->at, home ? base : to) > unit_of(g, u)->range) return AIR_FAR;
    if (!u->moves) return AIR_TIRED;
    if (home) return air_count(g, base) < air_room(g, base) ? AIR_LAND : AIR_FULL;
    if (combat_can_attack(g, unit, to)) return AIR_STRIKE;
    const Tile *t = &g->tiles[to.y][to.x];
    int other = t->visible >> u->owner & 1 ? unit_soldier_at(g, to) : -1;
    int owner = t->density && t->visible >> u->owner & 1 ? g->cities[t->city].owner : other >= 0 ? g->units[other].owner : u->owner;
    return owner == u->owner || at_war(g, u->owner, owner) ? AIR_LOOK : AIR_PEACE;
}

FightResult air_fly(Game *g, int unit, Point to)
{
    AirTrip trip = air_trip(g, unit, to);
    Unit *u = &g->units[unit];
    Point base;
    if (trip == AIR_STRIKE) return combat_attack(g, unit, to);
    if (trip != AIR_LAND && trip != AIR_LOOK) return FIGHT_NONE;
    if (trip == AIR_LAND && air_base(g, u->owner, to, &base)) {
        unit_place(g, unit, base);
        unit_look(g, unit);
    } else unit_reveal(g, u->owner, to, AIR_SIGHT);
    u->moves = 0;
    u->acted = 1;
    u->order = ORDER_NONE;
    return FIGHT_NONE;
}

// What a unit on the ground or at sea can do against a plane right above it.
static int skyward(int type)
{
    return type == U_DESTROYER ? DESTROYER_GUNS : type == U_BATTLESHIP || type == U_CARRIER ? SHIP_GUNS : type == U_RIFLEMAN || type == U_TANK ? FIELD_GUNS : 0;
}

// viewer: whose eyes it is seen with, or NOBODY for how things are
static int guns_over(const Game *g, int player, Point at, int viewer, int *shooter)
{
    int best = 0, under = unit_soldier_at(g, at);
    *shooter = -1;
    if (under >= 0 && g->units[under].owner == player) best = skyward(g->units[under].type), *shooter = best ? under : -1;
    for (int i = 0; i < g->city_count; i++) {
        const City *c = &g->cities[i];
        if (c->owner == player && city_has(c, B_FLAK) && best < FLAK_GUNS && apart(c->center, at) <= FLAK_REACH) best = FLAK_GUNS, *shooter = -1;
    }
    // Fighters rise from nearby, whether or not they flew in their own turn.
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || u->owner != player || u->type != U_FIGHTER || apart(u->at, at) > FIGHTER_GUARDS) continue;
        if (viewer != NOBODY && !(g->tiles[u->at.y][u->at.x].visible >> viewer & 1)) continue;
        int guns = UNITS[U_FIGHTER].defense * (100 + unit_rank_percent(u)) * (100 - HURT_PERCENT * u->damage) / 10000;
        if (guns > best) best = guns, *shooter = i;
    }
    return best;
}

int air_guns(const Game *g, int player, Point at, int *shooter) { return guns_over(g, player, at, NOBODY, shooter); }

int air_danger(const Game *g, int unit, Point at)
{
    const Unit *u = &g->units[unit];
    const Tile *t = &g->tiles[at.y][at.x];
    int foe = unit_soldier_at(g, at), shooter;
    if (foe < 0 && !t->density) return 0;
    int guns = guns_over(g, foe >= 0 ? g->units[foe].owner : g->cities[t->city].owner, at, u->owner, &shooter);
    if (!guns) return 0;
    int hurt = guns * AIR_SHOT / (guns + unit_of(g, u)->defense) + 1;
    return u->damage + hurt < HEALTH ? hurt : HEALTH;
}

void air_shot_back(Game *g, int unit, int player, Point at)
{
    int shooter, guns = air_guns(g, player, at, &shooter);
    Unit *u = &g->units[unit];
    if (!guns) return;
    int hurt = (guns * AIR_SHOT * 10 / (guns + unit_of(g, u)->defense) + (int)(rng_next(&g->rng) % 20)) / 10;
    u->damage = u->damage + hurt > HEALTH ? HEALTH : u->damage + hurt;
    if (u->damage < HEALTH) return;
    event_add(g, (Event){.kind = EVENT_SHOT_DOWN, .who = player, .other = u->owner, .what = u->type, .foe = shooter >= 0 ? g->units[shooter].type : NOBODY, .from = u->at, .at = at});
    if (shooter >= 0) unit_won(g, shooter);
    unit_remove(g, unit);
}

void air_ground(Game *g)
{
    Point base;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->active && unit_is_plane(u->type) && !air_base(g, u->owner, u->at, &base)) unit_remove(g, i);
    }
}
