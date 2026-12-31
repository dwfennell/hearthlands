// The next turns of a siege, played forward in a small model of it: who comes when, who falls, who mends.
// It counts on neither luck nor cleverness, and knows only the enemies in sight.
#include "ai_parts.h"

#define OURS 16                     // most soldiers that are followed on each side, the soonest first
#define THEIRS 10
#define FIELD 6                     // tiles from which others come to help a city
#define WHOLE (HEALTH * 10)         // wounds are counted in tenths
#define TIRED 50                    // with this many, a soldier goes home
#define TOWN_MENDS 20
#define SOLDIER_MENDS 30

typedef struct { int16_t unit, attack, defense; uint8_t type, when, hurt; } Man;     // strengths are in hundredths, before wounds

static int join(Man *side, int count, int most, Man m)
{
    if (count == most && side[count - 1].when <= m.when) return count;
    int at = count < most ? count++ : count - 1;
    for (; at > 0 && side[at - 1].when > m.when; at--) side[at] = side[at - 1];
    side[at] = m;
    return count;
}

// Turns before the one in which it can strike there.
static int turns_away(const Game *g, int unit, Point to)
{
    const Unit *u = &g->units[unit];
    int away = far(u->at, to) - UNITS[u->type].range, moves = unit_full_moves(g, u->type, u->owner);
    return away <= 0 ? 0 : away * 5 / (4 * moves);          // no way is quite straight
}

static int worn(int full, int hurt) { return combat_worn(full, hurt / 10); }

// Wounds in tenths that the winner of a fight takes, or -1 if the attacker is likely to lose.
static int fight(int attack, int hurt, int defense, int foe_hurt)
{
    int64_t a = (int64_t)attack * attack, d = (int64_t)defense * defense;
    int wounds = (int)((WHOLE - foe_hurt) * d / (a + 1));
    return wounds < WHOLE - hurt ? wounds : -1;
}

static void drop(Man *side, int *count, int i)
{
    for (--*count; i < *count; i++) side[i] = side[i + 1];
}

// The turn in which an enemy's city falls to its army, from 1 for this one, or 0 if it holds out for AHEAD turns.
int ai_ahead(const Game *g, int city)
{
    static Man ours[OURS], foes[THEIRS];
    const City *c = &g->cities[city];
    Point at = c->center;
    bool seen = sees(g, at);
    int here = region_at(at), count = 0, foe_count = 0, town_hurt = seen ? c->damage * 10 : 0;
    int inside = seen ? unit_soldier_at(g, at) : -1, holder = -1;
    if (inside >= 0) {
        const Unit *u = &g->units[inside];
        foes[holder = foe_count++] = (Man){inside, combat_attack_full(g, inside, at), combat_defense_full(g, U_SWORDSMAN, at, inside), u->type, 0, u->damage * 10};
    }
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (!u->active || i == inside || !unit_is_soldier(u->type)) continue;
        int when = turns_away(g, i, at);
        if (when >= AHEAD) continue;
        if (ai_is_army(g, i)) {
            if (u->damage * 10 < TIRED && region_at(u->at) == here) count = join(ours, count, OURS, (Man){i, combat_attack_full(g, i, at), UNITS[u->type].defense * 100, u->type, when, u->damage * 10});
        } else if (at_war(g, ai.player, u->owner) && u->owner < MAX_PLAYERS && far(u->at, at) <= FIELD && sees(g, u->at) && !unit_aboard(g, i)) {
            foe_count = join(foes, foe_count, THEIRS, (Man){i, combat_attack_full(g, i, u->at), combat_defense_full(g, U_SWORDSMAN, at, i), u->type, when, u->damage * 10});
        }
    }
    int town = combat_defense_full(g, U_SWORDSMAN, at, -1);
    // Behind walls nobody has looked over lately, somebody stands. New ones come sooner to a large town.
    Man fresh = {-1, 0, town * 2, U_SPEARMAN, 0, 0};
    for (int i = 0; i < foe_count; i++) if (UNITS[foes[i].type].range < 2 && foes[i].defense > fresh.defense) fresh.defense = foes[i].defense, fresh.type = foes[i].type;
    int every = 2 + UNITS[fresh.type].cost / (c->population + 5);
    if (!seen) foes[holder = foe_count < THEIRS ? foe_count++ : foe_count - 1] = fresh;
    for (int t = 0; t < AHEAD; t++) {
        bool hit = false;
        for (int round = 0; round < 2; round++)
            for (int i = 0; i < count && ours[i].when <= t; i++) {
                Man *m = &ours[i];
                if ((UNITS[m->type].range > 1) == round || m->hurt >= TIRED) continue;
                uint8_t *hurt = holder >= 0 ? &foes[holder].hurt : NULL;
                int wound = hurt ? *hurt : town_hurt, attack = worn(m->attack, m->hurt), defense = worn(hurt ? foes[holder].defense : town, wound);
                if (!round) wound += combat_shot(&g->units[m->unit], attack, defense) + 5;
                else {
                    int taken = fight(attack, m->hurt, defense, wound);
                    if (taken < 0) continue;
                    m->hurt += taken;
                    if (!hurt) return t + 1;
                    wound = WHOLE;
                }
                hit = true;
                if (!hurt) { town_hurt = wound > WHOLE - 10 ? WHOLE - 10 : wound; continue; }
                *hurt = wound > WHOLE ? WHOLE : wound;
                if (wound < WHOLE) continue;
                drop(foes, &foe_count, holder);
                holder = -1;
            }
        // Their turn: those outside strike whom they can beat, and one goes in where nobody stands.
        if (t % every == every - 1 && foe_count < THEIRS) { fresh.when = t; foes[foe_count++] = fresh; }
        for (int i = 0; i < foe_count; i++) {
            Man *f = &foes[i];
            if (f->when > t) continue;
            if (holder < 0) { holder = i; continue; }
            if (i == holder || !f->attack) continue;
            int prey = -1, weakest = 0;
            for (int k = 0; k < count && ours[k].when <= t; k++) {
                int d = worn(ours[k].defense, ours[k].hurt);
                if (prey < 0 || d < weakest) prey = k, weakest = d;
            }
            if (prey < 0) break;
            Man *m = &ours[prey];
            if (UNITS[f->type].range > 1) m->hurt += combat_shot(&g->units[f->unit], worn(f->attack, f->hurt), weakest) + 5;
            else {
                int taken = fight(worn(f->attack, f->hurt), f->hurt, weakest, m->hurt);
                if (taken < 0) continue;
                f->hurt += taken;
                m->hurt = WHOLE;
            }
            if (m->hurt >= WHOLE) drop(ours, &count, prey);
        }
        town_hurt = town_hurt > TOWN_MENDS ? town_hurt - TOWN_MENDS : 0;
        if (holder >= 0 && !hit) foes[holder].hurt = foes[holder].hurt > SOLDIER_MENDS ? foes[holder].hurt - SOLDIER_MENDS : 0;
    }
    return 0;
}
