// Several who can reach the same enemy attack it together.
#include "ai_parts.h"
#include "air.h"

#include "battle.h"
#include "wild.h"

#define BATTLE_REACH 5              // moves from which someone may still join in
#define PLACES 12                   // most battles in one turn
#define TAKE_PRIZE 90               // for taking a city, and
#define TAKE_PEOPLE 3               // for each of its people
#define PLANE_RISKS 6               // damage; for more than this it joins no battle, unless the army is at the gate
#define TRIES 1200                  // attacks worked out in one turn, and then everybody fights as they like

static struct {
    Point place[PLACES];
    int prize[PLACES], count, at, tried;
    int next;                       // who attacks in the next step, or -1
    bool ready;
    Point left[PLACES];             // where they found it better to wait
    int left_count;
    PathField way;                  // to the place they fight over now
} battles;

bool ai_stay_away(Point at)
{
    for (int i = 0; i < battles.left_count; i++) if (battles.left[i].x == at.x && battles.left[i].y == at.y) return true;
    return false;
}

static bool may_fight(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    return u->active && u->owner == ai.player && u->moves && (unit_is_soldier(u->type) ? !unit_aboard(g, unit) : UNITS[u->type].range > 1 && !(unit_is_plane(u->type) && u->damage >= PLANE_HURT));
}

static void add_place(const Game *g, const int16_t *own, int count, Point at)
{
    const Tile *t = &g->tiles[at.y][at.x];
    int near = 0, city = combat_center_at(g, at), soldier = unit_soldier_at(g, at);
    if (!sees(g, at) || t->sea) return;
    for (int i = 0; i < count && near < 2; i++) {
        const Unit *u = &g->units[own[i]];
        near += far(u->at, at) < UNITS[u->type].range + (ai_is_army(g, own[i]) ? u->moves : 1);
    }
    if (near < 2) return;
    int prize = city >= 0 ? TAKE_PRIZE + g->cities[city].population * TAKE_PEOPLE : t->density && mine(g, t->city) ? 30 : 0;
    int order = prize + (soldier >= 0 ? UNITS[g->units[soldier].type].cost : 0), n = battles.count;
    static int key[PLACES];
    if (n == PLACES && key[--n] >= order) return;
    for (; n > 0 && key[n - 1] < order; n--) key[n] = key[n - 1], battles.place[n] = battles.place[n - 1], battles.prize[n] = battles.prize[n - 1];
    key[n] = order, battles.place[n] = at, battles.prize[n] = prize;
    if (battles.count < PLACES) battles.count++;
}

// Enemies that two or more could attack this turn, cities first.
static void find_battles(const Game *g)
{
    static int16_t own[MAX_UNITS];
    int count = 0;
    battles.count = battles.at = battles.left_count = 0;
    battles.ready = false;
    battles.next = -1;
    battles.tried = battle_tried();
    for (int i = 0; i < g->unit_count; i++) if (may_fight(g, i)) own[count++] = i;
    if (count < 2) return;
    for (int i = 0; i < g->city_count; i++) if (at_war(g, ai.player, g->cities[i].owner)) add_place(g, own, count, g->cities[i].center);
    for (int f = 0; f < ai_foe_count; f++) {
        const Unit *u = &g->units[ai_foes[f]];
        if (u->active && combat_center_at(g, u->at) < 0 && !wild_guard(g, u)) add_place(g, own, count, u->at);
    }
}

// The best tile one step away to attack from.
static bool step_beside(const Game *g, int unit, Point at, Point *out)
{
    const Unit *u = &g->units[unit];
    int best = -30000, range = UNITS[u->type].range;
    for (int y = u->at.y - 1; y <= u->at.y + 1; y++)
        for (int x = u->at.x - 1; x <= u->at.x + 1; x++) {
            Point to = {x, y};
            int away = far(to, at);
            if (!away || away > range || !map_inside(x, y) || g->tiles[y][x].sea || unit_step_cost(g, unit, to) >= u->moves || !unit_can_step(g, unit, to)) continue;
            int score = combat_cover(&g->tiles[y][x]) + away * 20 - ai.danger[y][x];
            if (score > best) best = score, *out = to;
        }
    return best > -30000;
}

// A rider, or anybody on a road, may have moves for more than one step.
static bool on_the_way(const Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    int left = battles.way[u->at.y][u->at.x];
    return left != PATH_FAR && left <= (u->moves + UNITS[u->type].range - 1) * PATH_MOVE;
}

static void gather_for(const Game *g, Point at, int prize)
{
    const Player_State *p = &g->players[ai.player];
    int city = combat_center_at(g, at), room = 0;
    int nerve = 45 + nature_of(g, ai.player)->war * 2;
    if (ai.charge && city >= 0 && city == p->target_city) nerve += CHARGE_NERVE;
    battle_begin(g, at, prize, 10000 / (nerve + 60));
    for (int y = at.y - 1; y <= at.y + 1; y++)
        for (int x = at.x - 1; x <= at.x + 1; x++) room += map_buildable(g, x, y) && unit_soldier_at(g, (Point){x, y}) < 0;
    // Those who shoot, those who stand beside it, and those who have to walk there, as far as there is room.
    for (int round = 0; round < 3; round++)
        for (int i = 0; i < g->unit_count; i++) {
            const Unit *u = &g->units[i];
            Point to;
            if (!may_fight(g, i) || (UNITS[u->type].range > 1) != !round || far(u->at, at) >= UNITS[u->type].range + u->moves) continue;
            if (unit_is_plane(u->type) && air_danger(g, i, at) > (ai.charge ? HEALTH - 1 : PLANE_RISKS)) continue;
            bool there = combat_can_attack(g, i, at);
            if (there ? round == 2 || !ai_safe_to_leave(g, i, at) : round == 1 || !ai_is_army(g, i) || ai_holds_city(g, i) || (!step_beside(g, i, at, &to) && !on_the_way(g, i))) continue;
            if (round == 2 && room-- <= 0) return;
            if (!battle_join(g, i)) return;
        }
}

// Up to the enemy, and then at it.
static bool charge_at(Game *g, int unit, Point at)
{
    Point to;
    for (int i = 0; i < UNIT_STEPS && !combat_can_attack(g, unit, at); i++) {
        const Unit *u = &g->units[unit];
        if (step_beside(g, unit, at, &to)) { if (!unit_move(g, unit, to.x - u->at.x, to.y - u->at.y)) return false; }
        else if (!on_the_way(g, unit) || !ai_walk(g, unit, battles.way)) return false;
        if (!g->units[unit].active || !g->units[unit].moves) return false;
    }
    return combat_attack(g, unit, at) != FIGHT_NONE;
}

// One battle at a time, and a step for each thought and each attack: after a fight they think again. False when all are done.
bool ai_fight_together(Game *g)
{
    if (!ai.index) {
        find_battles(g);
        if (ai_forgets(g, ai.player, SLIP_BATTLE, 0)) battles.count = 0;        // each for itself
        ai.index = 1;
        return true;
    }
    if (battles.next >= 0) {
        if (!charge_at(g, battles.next, battles.place[battles.at])) battle_leave(battles.next);
        battles.next = -1;
        return true;
    }
    if (battles.at >= battles.count || battle_tried() - battles.tried > TRIES) return false;
    Point at = battles.place[battles.at];
    if (!battles.ready) {
        path_field(g, ai.player, &at, 1, BATTLE_REACH, battles.way);
        gather_for(g, at, battles.prize[battles.at]);
        battles.ready = battle_size() > 1;
        if (!battles.ready) battles.at++;
        return true;
    }
    battles.next = battle_next(g);
    if (battles.next >= 0) return true;
    battles.ready = false;
    battles.at++;
    if (combat_defense_strength(g, U_SWORDSMAN, at)) battles.left[battles.left_count++] = at;
    return true;
}
