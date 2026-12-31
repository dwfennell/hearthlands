#include "battle.h"

#include "combat.h"
#include "players.h"
#include "rules.h"
#include "units.h"

#define FINE 16                     // worths are counted in parts this small
#define SURE 32768                  // a chance of 1
#define ROUNDS (HEALTH / WOUND)     // most that either side can lose before it falls
#define STATES (2 * HEALTH + 1)     // the soldier with each damage, then the people of the city, then taken
#define TAKEN (2 * HEALTH)
#define SWAP_ROUNDS 2               // times it goes through the best order to look for a better one

// What one attack can lead to from each state: the place falls, or the attacker does and leaves it so hurt.
typedef struct { uint16_t win, lost[ROUNDS]; int16_t cost; } Chances;
typedef struct { uint16_t less, more; uint8_t hurt; } Shot;        // it does `hurt`, `hurt` + 1 or, for the rest, + 2
typedef struct {
    int16_t unit;
    uint8_t shoots, type, damage, table;
    int full, loss;
} Fighter;

static struct {
    Point at;
    int16_t foe;                    // the soldier there, or -1
    uint8_t city_damage, count;
    bool center;
    int loss, tried, hoped;
    int32_t worth[STATES];
    Fighter who[FIGHTERS];
    union { Chances fight; Shot shot; } table[FIGHTERS][2 * HEALTH];
} b;

// Ways to win so many rounds and lose so many, the last one being decided: [others][lost]
static const uint8_t WAYS_TO[ROUNDS][ROUNDS] = {{1, 1, 1, 1, 1}, {1, 2, 3, 4, 5}, {1, 3, 6, 10, 15}, {1, 4, 10, 20, 35}, {1, 5, 15, 35, 70}};

void battle_begin(const Game *g, Point at, int prize, int loss)
{
    int center = combat_center_at(g, at);
    b.at = at;
    b.foe = unit_soldier_at(g, at);
    b.center = center >= 0;
    b.city_damage = b.center ? g->cities[center].damage : 0;
    b.count = 0;
    b.loss = loss;
    int foe = b.foe >= 0 ? unit_of(g, &g->units[b.foe])->cost * unit_men(&g->units[b.foe]) * FINE : 0;
    prize *= FINE;
    for (int d = 0; d < HEALTH; d++) {
        b.worth[d] = foe * d * HURT_WORTH / (100 * HEALTH);
        b.worth[HEALTH + d] = foe + prize * d * TOWN_WORTH / (100 * HEALTH);
    }
    b.worth[TAKEN] = foe + prize;
}

int battle_size(void) { return b.count; }
int battle_worth(void) { return b.hoped / FINE; }
int battle_tried(void) { return b.tried; }

static void work_out(const Game *g, int n, int state)
{
    const Fighter *f = &b.who[n];
    int hurt = state % HEALTH;
    int full = combat_defense_full(g, f->type, b.at, state < HEALTH ? b.foe : -1);
    int attack = combat_worn(f->full, f->damage), defense = combat_worn(full, hurt);
    if (f->shoots) {
        Shot *s = &b.table[n][state].shot;
        int tenths = combat_shot(&g->units[f->unit], attack, defense);
        s->hurt = tenths / 10;
        s->less = (10 - tenths % 10) * SURE / SHOT_LUCK;
        s->more = 10 * SURE / SHOT_LUCK;
        return;
    }
    Chances *c = &b.table[n][state].fight;
    int p = combat_round_chance(attack, defense) * SURE / 1000, q = SURE - p;
    int win = combat_rounds(hurt), lose = combat_rounds(f->damage), sure = SURE, wounds = 0;
    int all_p = SURE, all_q = SURE;
    for (int i = 0; i < win; i++) all_p = all_p * p >> 15;
    for (int i = 0; i < lose; i++) all_q = all_q * q >> 15;
    for (int w = 0, t = all_q; w < ROUNDS; w++, t = t * p >> 15) {
        c->lost[w] = w < win ? t * WAYS_TO[lose - 1][w] : 0;
        sure -= c->lost[w];
    }
    for (int l = 0, t = all_p; l < lose; l++, t = t * q >> 15) wounds += t * WAYS_TO[win - 1][l] * l >> 8;
    c->win = sure > 0 ? sure : 0;
    // Beaten, it is gone; the wounds of a winner count for less.
    c->cost = (int)(((int64_t)(SURE - c->win) * f->loss >> 15) + ((int64_t)wounds * WOUND * f->loss * HURT_WORTH / (100 * HEALTH) >> 7));
}

static int state_now(const Game *g)
{
    int soldier = unit_soldier_at(g, b.at), center = combat_center_at(g, b.at);
    if (soldier >= 0) return soldier == b.foe && g->units[soldier].damage < HEALTH ? g->units[soldier].damage : TAKEN;
    return b.center && center >= 0 && g->cities[center].damage < HEALTH ? HEALTH + g->cities[center].damage : TAKEN;
}

bool battle_join(const Game *g, int unit)
{
    if (b.count >= FIGHTERS) return false;
    const Unit *u = &g->units[unit];
    int n = b.count++;
    b.who[n] = (Fighter){.unit = unit, .shoots = unit_of(g, u)->range > 1, .type = u->type, .damage = u->damage, .table = n,
                         .full = combat_attack_full(g, unit, b.at), .loss = unit_of(g, u)->cost * unit_men(u) * FINE * b.loss / 100};
    // Two alike have the same chances.
    for (int i = 0; i < n; i++) {
        const Fighter *o = &b.who[i];
        if (o->type == u->type && o->damage == u->damage && o->full == b.who[n].full && o->loss == b.who[n].loss) { b.who[n].table = o->table; return true; }
    }
    for (int s = b.foe >= 0 ? 0 : HEALTH; s < (b.center ? TAKEN : HEALTH); s++) work_out(g, n, s);
    return true;
}

void battle_leave(int unit)
{
    for (int i = 0; i < b.count; i++) if (b.who[i].unit == unit) b.who[i].unit = -1;
}

// Worths stay below 65536, so this fits.
static int32_t part(int chance, int32_t worth) { return chance * worth >> 15; }

// How things stand once a state has fallen: the people of the city still hold the middle.
static int after(int state) { return state < HEALTH && b.center ? HEALTH + b.city_damage : TAKEN; }

static int32_t attack_worth(const Fighter *f, int state, const int32_t *then)
{
    int hurt = state % HEALTH, base = state - hurt;
    if (!f->shoots) {
        const Chances *c = &b.table[f->table][state].fight;
        int32_t sum = part(c->win, then[after(state)]) - c->cost;
        for (int w = 0, d = hurt; d < HEALTH; w++, d += WOUND) sum += part(c->lost[w], then[base + d]);
        return sum;
    }
    const Shot *s = &b.table[f->table][state].shot;
    int32_t sum = 0;
    for (int i = 0; i < 3; i++) {
        int d = hurt + s->hurt + i, chance = !i ? s->less : i == 1 ? s->more : SURE - s->less - s->more;
        // A city is never taken from afar.
        int to = d < HEALTH ? base + d : state < HEALTH ? after(state) : base + HEALTH - 1;
        sum += part(chance, then[to]);
    }
    return sum;
}

// What an order of attacks is worth from here on, if each of them only goes when that is better
// than leaving it to the ones after. first: who goes first, or -1.
static int32_t try_order(const uint8_t *order, int count, int from, int *first)
{
    static int32_t worth[STATES];
    int low = from < HEALTH ? 0 : HEALTH;
    for (int s = 0; s < STATES; s++) worth[s] = b.worth[s];
    *first = -1;
    for (int k = count - 1; k >= 0; k--) {
        const Fighter *f = &b.who[order[k]];
        b.tried++;
        // Attacks only lead to later states, so in this direction each one still finds the old worths.
        for (int s = low; s < (b.center ? TAKEN : HEALTH); s++) {
            if (s % HEALTH < from % HEALTH && s / HEALTH == from / HEALTH) continue;
            if (s >= HEALTH && from < HEALTH && s % HEALTH < b.city_damage) continue;
            int32_t w = attack_worth(f, s, worth);
            if (w <= worth[s]) continue;
            worth[s] = w;
            if (s == from) *first = order[k];
        }
    }
    return worth[from];
}

static int strength(int n) { return b.who[n].full * (100 - HURT_PERCENT * b.who[n].damage) / 100; }

int battle_next(const Game *g)
{
    enum { STRONG, WEAK, CHEAP, ORDERS };
    uint8_t ready[FIGHTERS], order[FIGHTERS], best[FIGHTERS];
    int count = 0, from = state_now(g), first, who = -1;
    int32_t most = b.worth[from];
    b.hoped = 0;
    if (from == TAKEN) return -1;
    for (int i = 0; i < b.count; i++) {
        if (b.who[i].unit < 0) continue;
        const Unit *u = &g->units[b.who[i].unit];
        if (u->active && u->moves && u->damage == b.who[i].damage) ready[count++] = i;
    }
    if (!count) return -1;
    // Those who shoot first, and then the others: strongest, weakest or cheapest first.
    for (int way = 0; way < ORDERS; way++) {
        int key[FIGHTERS];
        for (int i = 0; i < count; i++) {
            const Fighter *f = &b.who[ready[i]];
            int k = (f->shoots ? 1 << 24 : 0) + (way == STRONG ? strength(ready[i]) : way == WEAK ? -strength(ready[i]) : -f->loss), at = i;
            for (; at > 0 && key[at - 1] < k; at--) key[at] = key[at - 1], order[at] = order[at - 1];
            key[at] = k, order[at] = ready[i];
        }
        int32_t w = try_order(order, count, from, &first);
        if (w <= most) continue;
        most = w, who = first;
        for (int i = 0; i < count; i++) best[i] = order[i];
    }
    for (int round = 0, better = who >= 0; round < SWAP_ROUNDS && better; round++) {
        better = 0;
        for (int i = 0; i + 1 < count; i++) {
            if (b.who[best[i]].table == b.who[best[i + 1]].table) continue;
            for (int k = 0; k < count; k++) order[k] = best[k];
            order[i] = best[i + 1], order[i + 1] = best[i];
            int32_t w = try_order(order, count, from, &first);
            if (w <= most) continue;
            most = w, who = first, better = 1;
            best[i] = order[i], best[i + 1] = order[i + 1];
        }
    }
    b.hoped = most - b.worth[from];
    return who >= 0 ? b.who[who].unit : -1;
}
