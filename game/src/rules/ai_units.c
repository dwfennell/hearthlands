// Settlers, scouts and soldiers, one at a time.
#include "ai_parts.h"
#include "air.h"

#include <string.h>
#include "city.h"
#include "known.h"

#define SITE_REACH 40               // moves that settlers would walk
#define SITE_LOOK 5                 // and how many further they look each time
#define TIGHT_MIN 16                // and how good such a place must be
#define SEARCHERS 6                 // most soldiers of one player that look for an enemy
#define FRONT_WAIT 5

static bool near_city(const Game *g, Point p, int range)
{
    for (int i = 0; i < ai.taken_count; i++) if (far(ai.taken[i], p) < range) return true;
    for (int i = 0; i < g->city_count; i++) if (far(g->cities[i].center, p) < range) return true;
    return false;
}

// Settlers that nobody has land for go back to live in the nearest city.
static bool give_up(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (!player_cities(g, ai.player)) { unit_found(g, unit); return false; }        // the first city may stand anywhere
    if (ai.far_sites && ai_galleys_making(g, ai.player)) return false;   // a boat is coming
    const Tile *t = &g->tiles[u->at.y][u->at.x];
    if (t->density && mine(g, t->city)) { city_join(g, t->city, unit); return false; }
    return ai_go_home(g, unit) && u->moves;
}

// The best site for the walk, looking a little further at a time until nothing out there could be better.
static bool best_site(const Game *g, Point from, Point *out)
{
    static struct { Point at; int16_t score; bool tight; } open[MAP_MAX * MAP_MAX];
    int count = 0, most = -1000, best = -1000, winner = 0, seen = -1;
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            bool tight = ai.site[y][x] < 0;
            int worth = tight ? ai.tight[y][x] : ai.site[y][x];
            if (worth < (tight ? TIGHT_MIN : 0) || ai.danger[y][x]) continue;
            int score = worth * 2 - (tight || worth < SITE_MIN ? 40 : 0);       // for one right here
            if (score > most) most = score;
            open[count].at = (Point){x, y};
            open[count].score = score;
            open[count++].tight = tight;
        }
    path_begin(g, ai.player, false, &from, 1, SITE_REACH);
    for (int look = SITE_LOOK; count && seen < SITE_REACH * PATH_MOVE && most - (seen + 1) * 3 / PATH_MOVE >= best; look += SITE_LOOK) {
        int edge = look < SITE_REACH ? look * PATH_MOVE : PATH_FAR - 1;
        path_reach(look);
        for (int i = 0; i < count; i++) {
            int away = path_away(open[i].at), score = open[i].score - away * 3 / PATH_MOVE;
            if (away <= seen || away > edge || score < best || (score == best && i > winner)) continue;
            if (near_city(g, open[i].at, open[i].tight ? TIGHT_SPACING : SITE_SPACING)) continue;
            best = score;
            winner = i;
        }
        seen = edge;
    }
    if (best > -1000) *out = open[winner].at;
    return best > -1000;
}

bool ai_settle(Game *g, int unit)
{
    static Point best;
    const Unit *u = &g->units[unit];
    bool moved = ai_go_on(g, unit);
    if (!moved) {
        if (ai_wants_ride(g, unit) && ai.boats) return ai_ride(g, unit);
        if (!best_site(g, u->at, &best)) return give_up(g, unit);
        if (best.x == u->at.x && best.y == u->at.y) { unit_found(g, unit); return false; }
        moved = ai_set_out_for(g, unit, &best, 1, 60);
    }
    bool there = u->at.x == best.x && u->at.y == best.y;
    if (there) { unit_found(g, unit); return false; }
    if ((!moved || !u->moves) && ai.taken_count < MAX_CITIES) ai.taken[ai.taken_count++] = best;
    return moved && u->moves;
}

// Every village and camp there is, listed once a turn. New ones never come, but old ones go.
static Point finds[FINDS];
static int find_count;

void ai_list_finds(const Game *g)
{
    find_count = ai_stand_count = 0;
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++)
            {
                const Tile *t = &g->tiles[y][x];
                if ((t->hut || t->camp) && find_count < FINDS) finds[find_count++] = (Point){x, y};
                if (t->fort && ai_stand_count < FINDS) ai_stands[ai_stand_count++] = (Point){x, y};
            }
}

// Toward the nearest village or, for soldiers, a camp they could take.
static bool go_find(Game *g, int unit, bool camps, int range)
{
    static PathField field;
    Point goals[FINDS], from = g->units[unit].at;
    int count = 0;
    for (int i = 0; i < find_count; i++) {
        Point at = finds[i];
        const Tile *t = &g->tiles[at.y][at.x];
        if (far(from, at) > range || !(camps ? t->camp : t->hut) || !knows(g, ai.player, at) || !path_open(g, ai.player, at.x, at.y)) continue;
        int guard = camps ? unit_soldier_at(g, at) : -1;
        if (guard < 0 || UNITS[g->units[unit].type].attack > UNITS[g->units[guard].type].defense) goals[count++] = at;
    }
    if (!count) return false;
    path_for(g, unit, goals, count, range * 2, field);
    return ai_walk(g, unit, field);
}

bool ai_explore(Game *g, int unit)
{
    static Point goals[MAP_MAX * MAP_MAX];
    if (!unit_is_boat(g->units[unit].type) && go_find(g, unit, false, 8)) return true;
    int count = 0;
    int edges;
    const Point *edge = known_edge(g, ai.player, &edges);
    for (int i = 0; i < edges; i++) if (path_open(g, ai.player, edge[i].x, edge[i].y)) goals[count++] = edge[i];
    return ai_go_look(g, unit, goals, count, 80, true);
}

void ai_scout(Game *g, int unit)
{
    ai.player = g->units[unit].owner;
    ai.threatened = -1;                             // what the last rival feared is not for this one to know
    ai.foe_planes = 0;
    memset(ai.worry, 0, sizeof ai.worry);
    ai_list_finds(g);
    ai_list_foes(g, ai.player);
    known_forget();
    memset(ai.post, NO_CITY, sizeof ai.post);
    for (int i = 0; i < UNIT_STEPS && g->units[unit].moves; i++)
        if (!(unit_is_boat(g->units[unit].type) ? ai_explore_sea(g, unit) : ai_explore(g, unit))) break;
}

// The best target in reach, or false if nothing is worth it.
bool ai_find_attack(const Game *g, int unit, Point *out)
{
    const Unit *u = &g->units[unit];
    int range = UNITS[u->type].range, best = 0;
    for (int y = u->at.y - range; y <= u->at.y + range; y++)
        for (int x = u->at.x - range; x <= u->at.x + range; x++) {
            Point at = {x, y};
            if (!combat_can_attack(g, unit, at)) continue;
            int soldier = unit_soldier_at(g, at), odds = combat_odds(g, unit, at), score;
            const Tile *t = &g->tiles[y][x];
            if (range < 2 && ai_stay_away(at)) continue;
            bool in_city = t->density && g->cities[t->city].center.x == x && g->cities[t->city].center.y == y;
            int prize = soldier >= 0 ? UNITS[g->units[soldier].type].cost : 0;
            if (in_city) prize += soldier >= 0 ? 30 : 60 + g->cities[t->city].population * 3;
            // Driving off someone who is burning houses is worth more.
            if (t->density && mine(g, t->city)) prize += 30;
            if (range > 1) {
                int hurt = soldier >= 0 ? g->units[soldier].damage : g->cities[t->city].damage;
                if (soldier < 0 && hurt >= HEALTH - 1) continue;        // nothing left to shoot at
                score = prize + odds * 2;
                if (unit_is_plane(u->type)) {
                    int risk = air_danger(g, unit, at);
                    score -= UNITS[u->type].cost * risk / HEALTH;
                    if (risk == HEALTH) continue;
                }
            } else {
                int nerve = 45 + nature_of(g, ai.player)->war * 2;
                // Together they wear a city down, even if the first of them fall.
                if (ai.charge && in_city && t->city == g->players[ai.player].target_city) nerve += CHARGE_NERVE;
                score = odds * prize - (100 - odds) * UNITS[u->type].cost * unit_men(u) * 100 / (nerve + 60);
            }
            if (score > best) { best = score; *out = at; }
        }
    return best > 0;
}

// The soldier in the middle of a city is what keeps it. It only goes out to fight when that
// leaves nobody near who could walk in.
bool ai_holds_city(const Game *g, int unit)
{
    Point at = g->units[unit].at;
    const Tile *t = &g->tiles[at.y][at.x];
    return t->density && mine(g, t->city) && !far(at, g->cities[t->city].center) && ai.danger[at.y][at.x] > 0;
}

bool ai_safe_to_leave(const Game *g, int unit, Point enemy)
{
    if (!ai_holds_city(g, unit) || UNITS[g->units[unit].type].range > 1) return true;
    int foe = unit_soldier_at(g, enemy), danger = ai.danger[g->units[unit].at.y][g->units[unit].at.x];
    return foe >= 0 && danger <= UNITS[g->units[foe].type].attack * (HEALTH - g->units[foe].damage / 2) / HEALTH;
}

// With two of its kind beside it. A guard may take in others, but never leaves its post for them.
static bool join_up(Game *g, int unit)
{
    int mates[SQUAD_MATES];
    if (!unit_can_join(g, unit)) return false;
    unit_mates(g, unit, mates);
    for (int i = 0; i < SQUAD_MATES; i++) if (!ai_is_army(g, mates[i])) return false;
    return unit_join(g, unit);
}

#define MATES_REACH 8               // tiles an idle soldier walks to form a squad

// Idle soldiers of a kind gather around the first of them. True while this one is still on its way.
static bool find_mates(Game *g, int unit)
{
    static PathField field;
    const Unit *u = &g->units[unit];
    if (u->squad || !tech_known(g, u->owner, SQUAD_TECH)) return false;
    int first = NO_UNIT, count = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *o = &g->units[i];
        if (!o->active || o->type != u->type || o->owner != u->owner || o->squad || far(o->at, u->at) > MATES_REACH) continue;
        if (!ai_is_army(g, i) || region_at(o->at) != region_at(u->at)) continue;
        if (first == NO_UNIT) first = i;
        count++;
    }
    if (count < SQUAD || first == unit || far(g->units[first].at, u->at) <= 1) return false;
    path_for(g, unit, &g->units[first].at, 1, 40, field);
    return ai_walk(g, unit, field);
}

#define RAID_LOOK 5                 // tiles from its middle
#define RAID_RISK 40                // most enemy strength in reach of a place to raid
// Riders sit down on the fields of a city that is too strong for now: nobody works there, and somebody may come out.
static bool raid_fields(Game *g, int unit, bool *moved)
{
    static PathField field;
    Point goals[(2 * RAID_LOOK + 1) * (2 * RAID_LOOK + 1)];
    const City *c = &g->cities[g->players[ai.player].target_city];
    int count = 0;
    for (int y = c->center.y - RAID_LOOK; y <= c->center.y + RAID_LOOK; y++)
        for (int x = c->center.x - RAID_LOOK; x <= c->center.x + RAID_LOOK; x++) {
            Point at = {x, y};
            if (!map_inside(x, y) || !sees(g, at)) continue;
            const Tile *t = &g->tiles[y][x];
            if (t->density || t->city == NO_CITY || !(t->worked || unit_civilian_at(g, at) >= 0) || g->cities[t->city].owner != c->owner) continue;
            int there = unit_soldier_at(g, at);
            if (ai.danger[y][x] > RAID_RISK || (there >= 0 && there != unit)) continue;
            goals[count++] = at;
        }
    if (!count) return false;
    path_for(g, unit, goals, count, 30, field);
    *moved = field[g->units[unit].at.y][g->units[unit].at.x] && ai_walk(g, unit, field);
    return *moved || !field[g->units[unit].at.y][g->units[unit].at.x];
}

#define DOORS_REACH 8               // moves
// Engines can empty a city, but somebody has to walk in before new soldiers come: whoever is near does,
// even a guard whose own city is in no danger. They look once a turn, after the engines have shot.
static bool go_in(Game *g, int unit)
{
    const Unit *u = &g->units[unit];
    if (UNITS[u->type].range > 1 || ai.round != ROUND_MOVE || u->damage >= 5 || gentle(g)) return false;
    if (ai.door_count < 0) {
        Point open[MAX_CITIES];
        ai.door_count = 0;
        for (int i = 0; i < g->city_count; i++) {
            Point c = g->cities[i].center;
            if (at_war(g, ai.player, g->cities[i].owner) && sees(g, c) && unit_soldier_at(g, c) < 0) open[ai.door_count++] = c;
        }
        if (ai.door_count) path_field(g, ai.player, open, ai.door_count, DOORS_REACH, ai.doors);
    }
    return ai.door_count && ai.doors[u->at.y][u->at.x] != PATH_FAR && ai.doors[u->at.y][u->at.x] > PATH_MOVE && ai_walk(g, unit, ai.doors);
}

// Returns true while the unit may still do something this turn.
bool ai_fight(Game *g, int unit)
{
    Unit *u = &g->units[unit];
    Player_State *p = &g->players[ai.player];
    Point at;
    if (ai_find_attack(g, unit, &at) && ai_safe_to_leave(g, unit, at)) { combat_attack(g, unit, at); return false; }
    if (ai_holds_city(g, unit)) { unit_order(g, unit, ORDER_FORTIFY); ai_new_arms(g, unit); return false; }

    if (join_up(g, unit)) return false;
    if (ai_new_arms(g, unit)) return false;

    const Tile *t = &g->tiles[u->at.y][u->at.x];
    bool in_fort = ai_own_fort(g, u->at), home = in_fort || (t->density && mine(g, t->city));
    if (u->damage >= 5 && !home) return ai_go_home(g, unit);
    if (u->damage >= 3 && home && !p->marching) return false;

    if (go_in(g, unit)) return true;
    int post = ai.post[unit];
    if (post != NO_CITY) {
        static PathField field;
        Point center = g->cities[post].center;
        if (far(u->at, center) == 0 || (far(u->at, center) == 1 && unit_soldier_at(g, center) >= 0)) {
            unit_order(g, unit, ORDER_FORTIFY);
            return false;
        }
        path_for(g, unit, &center, 1, 40, field);
        return ai_walk(g, unit, field);
    }
    if (ai_wants_ride(g, unit) && !(p->stance == STANCE_ATTACK && !ai.overseas)) return ai_ride(g, unit);
    // At war with someone it cannot find: a few go and look, and the rest guard what there is.
    if (p->stance == STANCE_DEFEND && ai.threatened < 0 && p->target_city == NO_CITY) {
        if (!ai.steps) ai.searchers++;
        return ai.searchers <= SEARCHERS ? ai_explore(g, unit) : !home && ai_go_home(g, unit);
    }
    if (p->stance == STANCE_ATTACK || p->stance == STANCE_DEFEND) {
        bool moved;
        if (!p->marching && p->stance == STANCE_ATTACK && !ai.overseas && UNITS[u->type].moves > 2 && u->damage < 3 && raid_fields(g, unit, &moved)) return moved;
        bool gathering = !p->marching && !ai.overseas && ai.route[u->at.y][u->at.x] <= 3 * PATH_MOVE;
        // The first to come wait for the rest.
        if (p->stance == STANCE_ATTACK && p->marching && !ai.overseas && !ai.charge && !ai_raiding(g) && ai.route[u->at.y][u->at.x] <= FRONT_WAIT * PATH_MOVE) return false;
        // Shooters stop at range rather than walking up to the walls.
        bool in_place = (p->marching || ai.overseas) && UNITS[u->type].range > 1 && ai.route[u->at.y][u->at.x] <= 2 * PATH_MOVE;
        if (gathering || in_place) return false;
        if (ai_walk(g, unit, ai.route)) return true;
        if (ai.round >= ROUND_AGAIN) ai_walk_around(g, unit, ai.route);
        return false;
    }
    if (ai.muster && ai.gather[u->at.y][u->at.x] > NEAR * PATH_MOVE && ai.gather[u->at.y][u->at.x] != PATH_FAR) return ai_walk(g, unit, ai.gather);
    if (ai.wary >= 0 && ai.route[u->at.y][u->at.x] > 2 * PATH_MOVE) return ai_walk(g, unit, ai.route);       // to where strangers gather
    if (u->damage < 3 && (go_find(g, unit, false, 6) || go_find(g, unit, true, 8))) return true;
    if (!in_fort && ai_man_fort(g, unit)) return true;
    if (find_mates(g, unit)) return true;
    if (!home) return ai_go_home(g, unit);
    unit_order(g, unit, ORDER_FORTIFY);
    return false;
}
