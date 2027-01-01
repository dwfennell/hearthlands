#include "combat.h"

#include <stdlib.h>
#include "air.h"
#include "city.h"
#include "government.h"
#include "map.h"
#include "players.h"
#include "rules.h"
#include "space.h"
#include "ties.h"
#include "units.h"

int combat_center_at(const Game *g, Point at)
{
    const Tile *t = &g->tiles[at.y][at.x];
    if (!t->density) return -1;
    Point c = g->cities[t->city].center;
    return c.x == at.x && c.y == at.y ? t->city : -1;
}

static bool is_rider(int type) { return type == U_HORSEMAN || type == U_KNIGHT || type == U_CAVALRY; }
static bool is_siege(int type) { return type == U_CATAPULT || type == U_CANNON || type == U_ARTILLERY || type == U_BOMBER; }

// How much stronger one kind is when another attacks it, in percent.
int combat_against(int attacker_type, int defender_type)
{
    return (defender_type == U_SPEARMAN || defender_type == U_PIKEMAN) && is_rider(attacker_type) ? SPEAR_PERCENT : 0;
}

// Who has to be beaten at a tile: a player, or NOBODY if it is not held.
static int holder(const Game *g, Point at)
{
    int soldier = unit_soldier_at(g, at), city = combat_center_at(g, at);
    if (soldier >= 0) return g->units[soldier].owner;
    return city >= 0 ? g->cities[city].owner : NOBODY;
}

bool combat_can_attack(const Game *g, int unit, Point at)
{
    const Unit *u = &g->units[unit];
    if (!u->active || !u->moves || unit_is_civilian(u->type) || !map_inside(at.x, at.y)) return false;
    int dx = abs(at.x - u->at.x), dy = abs(at.y - u->at.y), distance = dx > dy ? dx : dy;
    if (!distance || distance > unit_of(g, u)->range || (unit_aboard(g, unit) && !unit_is_plane(u->type))) return false;
    // Boats and soldiers only reach each other by shooting.
    if (unit_of(g, u)->range < 2 && g->tiles[at.y][at.x].sea != unit_is_boat(u->type)) return false;
    int who = holder(g, at);
    return who != NOBODY && at_war(g, u->owner, who) && (u->owner == WILD || (g->tiles[at.y][at.x].visible >> u->owner & 1));
}

static int health_percent(int damage) { return 100 - HURT_PERCENT * damage; }

int combat_worn(int full, int damage)
{
    int strength = full * health_percent(damage) / 100;
    return strength > 0 ? strength : 1;
}

int combat_attack_full(const Game *g, int unit, Point at)
{
    const Unit *u = &g->units[unit];
    int bonus = 100 + unit_rank_percent(u) + (u->squad ? SQUAD_PERCENT : 0) + player_trait(g, u->owner, FIERCE) +
                government_percent(g, u->owner, EFFECT_FIGHT) +
                (wonder_holder(g, W_ARCH) == u->owner ? ARCH_PERCENT : 0);
    if (is_siege(u->type) && (combat_center_at(g, at) >= 0 || g->tiles[at.y][at.x].fort)) bonus += SIEGE_PERCENT;
    return unit_of(g, u)->attack * bonus;
}

int combat_attack_strength(const Game *g, int unit, Point at)
{
    return combat_attack_full(g, unit, at) * health_percent(g->units[unit].damage) / 100;
}

int combat_cover(const Tile *t)
{
    int walls = t->castle ? CASTLE_PERCENT : t->fort ? FORT_PERCENT : 0;
    return walls + (t->terrain == T_FOREST || t->terrain == T_HILLS ? COVER_PERCENT : t->river ? RIVER_PERCENT : 0);
}

// How well the people of a city fight when no soldier stands in front of them.
// maker: who made their weapons, which is their owner unless somebody has to guess
static int militia(const Game *g, const City *c, int maker)
{
    static const uint8_t FOOT[] = {U_RIFLEMAN, U_MUSKETEER, U_PIKEMAN, U_SPEARMAN};
    int arms = UNITS[U_WARRIOR].defense;
    for (int i = 0; maker < MAX_PLAYERS && i < (int)sizeof FOOT; i++)
        if (tech_known(g, maker, UNITS[FOOT[i]].tech)) { arms = UNITS[FOOT[i]].defense; break; }
    return arms * MILITIA_ARMS / 100 + c->population / MILITIA_PEOPLE;
}

int combat_defense_full(const Game *g, int attacker_type, Point at, int soldier)
{
    const Tile *t = &g->tiles[at.y][at.x];
    int center = combat_center_at(g, at);
    int bonus = 100 + combat_cover(t), base;
    if (center >= 0 && city_has(&g->cities[center], B_WALLS)) bonus += WALLS_PERCENT + building_more(g, g->cities[center].owner, B_WALLS);
    if (center >= 0 && wonder_holder(g, W_WALL) == g->cities[center].owner) bonus += GREAT_WALL_PERCENT;
    if (soldier >= 0) {
        const Unit *u = &g->units[soldier];
        base = unit_of(g, u)->defense;
        if (t->density && g->cities[t->city].owner == u->owner) bonus += HOUSES_PERCENT;
        if (u->order == ORDER_FORTIFY && !unit_is_boat(u->type)) bonus += FORTIFY_PERCENT;
        bonus += unit_rank_percent(u) + (u->squad ? SQUAD_PERCENT : 0) + player_trait(g, u->owner, STEADFAST) + government_percent(g, u->owner, EFFECT_FIGHT);
        bonus += combat_against(attacker_type, u->type);
    } else if (center >= 0) base = militia(g, &g->cities[center], g->cities[center].owner);
    else return 0;
    return base * bonus;
}

int combat_town_guess(const Game *g, int city, int player)
{
    const City *c = &g->cities[city];
    return combat_defense_full(g, U_SWORDSMAN, c->center, -1) / militia(g, c, c->owner) * militia(g, c, player);
}

static int defender_damage(const Game *g, Point at);

int combat_defense_strength(const Game *g, int attacker_type, Point at)
{
    int full = combat_defense_full(g, attacker_type, at, unit_soldier_at(g, at));
    return full ? combat_worn(full, defender_damage(g, at)) : 0;
}

static int defender_damage(const Game *g, Point at)
{
    int soldier = unit_soldier_at(g, at), center = combat_center_at(g, at);
    return soldier >= 0 ? g->units[soldier].damage : center >= 0 ? g->cities[center].damage : 0;
}

int combat_rounds(int damage) { return (HEALTH - damage + WOUND - 1) / WOUND; }

// Squared, so that a clearly stronger unit rarely loses.
int combat_round_chance(int attack, int defense)
{
    int64_t a = (int64_t)attack * attack, d = (int64_t)defense * defense;
    return a + d ? (int)(a * 1000 / (a + d)) : 500;
}

int combat_shot(const Unit *u, int attack, int defense)
{
    int d = attack * SHOT_MAX * 10 / (attack + defense) * (u->squad ? SQUAD_SHOTS : 1);
    return d < 10 ? 10 : d;
}

int combat_odds(const Game *g, int unit, Point at)
{
    int attack = combat_attack_strength(g, unit, at);
    int defense = combat_defense_strength(g, g->units[unit].type, at);
    if (unit_of(g, &g->units[unit])->range > 1) return combat_shot(&g->units[unit], attack, defense);
    int win = combat_rounds(defender_damage(g, at)), lose = combat_rounds(g->units[unit].damage);
    int p = combat_round_chance(attack, defense);
    int chance[HEALTH + 1][HEALTH + 1];             // [rounds to win][rounds to lose], in 1/1000
    for (int w = 0; w <= win; w++)
        for (int l = 0; l <= lose; l++)
            chance[w][l] = !w ? 1000 : !l ? 0 : (chance[w - 1][l] * p + chance[w][l - 1] * (1000 - p)) / 1000;
    return (chance[win][lose] + 5) / 10;
}

static void city_capture(Game *g, int city, int by)
{
    City *c = &g->cities[city];
    int from = c->owner;
    event_add(g, (Event){.kind = EVENT_CAPTURE, .who = by, .other = from, .what = city, .at = c->center});
    if (c->name / 16 != by) ties_remember(g, from, by, DEED_CITY);        // taking back what they founded is no crime
    int loot = g->players[from].gold / (player_cities(g, from) + 1);
    g->players[from].gold -= loot;
    g->players[by].gold += loot;
    c->owner = by;
    c->damage = HEALTH / 2;
    c->item = ITEM_NONE;
    c->build_store = 0;
    c->automatic = !g->players[by].human;
    city_lose(c, B_WALLS);
    c->offices = 0;
    if (city_has(c, B_LAUNCH)) { city_lose(c, B_LAUNCH); space_lost(g, from); }
    for (int b = 0; b < BUILDING_TYPES; b++)
        if ((int)(rng_next(&g->rng) % 100) >= CAPTURE_KEEPS) city_lose(c, b);
    for (int lost = c->population / 4; lost > 0; lost--) city_shrink(g, city, true);
    // Anyone left in the streets has to go.
    for (int i = 0; i < g->unit_count; i++) {
        Unit *u = &g->units[i];
        const Tile *t = &g->tiles[u->at.y][u->at.x];
        if (u->active && u->owner == from && t->density && t->city == city) u->active = false;
    }
    city_assign_workers(g);
    players_check_alive(g);
}

// Raiders cannot rule a city. They take what they can carry, and are gone.
static void sack(Game *g, int city, int raider)
{
    City *c = &g->cities[city];
    Player_State *p = &g->players[c->owner];
    int loot = SACK_GOLD + p->gold / 4;
    if (loot > p->gold) loot = p->gold > 0 ? p->gold : 0;
    p->gold -= loot;
    event_add(g, (Event){.kind = EVENT_SACKED, .who = WILD, .other = c->owner, .what = city, .extra = loot > 255 ? 255 : loot, .at = c->center});
    for (int i = 0; i < SACK_PEOPLE; i++) city_shrink(g, city, true);
    c->damage = HEALTH / 2;
    unit_remove(g, raider);
}

FightResult combat_attack(Game *g, int unit, Point at)
{
    if (!combat_can_attack(g, unit, at)) return FIGHT_NONE;
    Unit *u = &g->units[unit];
    int soldier = unit_soldier_at(g, at), center = combat_center_at(g, at);
    uint8_t *hurt = soldier >= 0 ? &g->units[soldier].damage : &g->cities[center].damage;
    int attack = combat_attack_strength(g, unit, at), defense = combat_defense_strength(g, u->type, at);
    int other = holder(g, at);
    Event e = {.who = u->owner, .other = other, .what = u->type, .from = u->at, .at = at,
               .foe = soldier >= 0 ? g->units[soldier].type : NOBODY};
    u->moves = 0;
    u->acted = 1;
    u->order = ORDER_NONE;
    if (soldier >= 0) g->units[soldier].acted = 1;

    if (unit_of(g, u)->range > 1) {
        int damage = (combat_shot(u, attack, defense) + (int)(rng_next(&g->rng) % SHOT_LUCK)) / 10;
        // A city is never taken from afar; someone has to walk in.
        int most = soldier >= 0 ? HEALTH : HEALTH - 1;
        *hurt = *hurt + damage > most ? most : *hurt + damage;
        e.kind = EVENT_SHOT;
        if (soldier >= 0 && *hurt >= HEALTH) { unit_remove(g, soldier); e.extra = 1; }
        event_add(g, e);
        if (e.extra) unit_won(g, unit);
        if (unit_is_plane(u->type)) air_shot_back(g, unit, other, at);
        return FIGHT_SHOT;
    }

    int p = combat_round_chance(attack, defense);
    while (u->damage < HEALTH && *hurt < HEALTH) {
        if ((int)(rng_next(&g->rng) % 1000) < p) *hurt += WOUND;
        else u->damage += WOUND;
    }
    e.kind = EVENT_FIGHT;
    e.extra = u->damage < HEALTH;
    event_add(g, e);
    if (u->damage >= HEALTH) {
        unit_remove(g, unit);
        *hurt = *hurt > HEALTH ? HEALTH : *hurt;
        if (soldier >= 0) unit_won(g, soldier);
        players_check_alive(g);
        return FIGHT_LOST;
    }
    unit_won(g, unit);
    if (soldier >= 0) {
        unit_remove(g, soldier);
        if (center >= 0) return FIGHT_WON;          // the militia still holds the center
    }
    if (center >= 0 && u->owner == WILD) sack(g, center, unit);
    else if (center >= 0) {
        city_capture(g, center, u->owner);
        unit_place(g, unit, at);
        unit_look(g, unit);
    } else if (unit_can_step(g, unit, at)) {
        u->moves = unit_step_cost(g, unit, at);          // follow up, then stop
        unit_move(g, unit, at.x - u->at.x, at.y - u->at.y);
        u->moves = 0;
    }
    return FIGHT_WON;
}

void combat_burn(Game *g)
{
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        const Tile *t = &g->tiles[u->at.y][u->at.x];
        if (!u->active || !unit_is_soldier(u->type) || !t->density) continue;
        int city = t->city, owner = g->cities[city].owner;
        if (!at_war(g, u->owner, owner) || combat_center_at(g, u->at) >= 0) continue;
        city_shrink_at(g, city, u->at, true);
        int loot = g->players[owner].gold < PLUNDER_GOLD ? g->players[owner].gold : PLUNDER_GOLD;
        g->players[owner].gold -= loot;
        if (u->owner != WILD) g->players[u->owner].gold += PLUNDER_GOLD;
    }
}
