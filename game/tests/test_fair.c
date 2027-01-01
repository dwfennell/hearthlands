// Rivals may use only what a person in their place could see or look up. Here one thing at a time that they cannot
// know is changed in the middle of real games, and they must go on doing exactly the same until they can see it.
#include "world.h"
#include "../src/rules/ai_parts.h"
#include "../src/rules/air.h"

typedef enum { SAME, THEIR_GOLD, THEIR_SCIENCE, THEIR_STUDY, THEIR_ORDERS, THEIR_STORES, THEIR_PLANS, THEIR_SIGHT, THEIR_TECHS, HIDDEN_SOLDIERS, HIDDEN_CIVILIANS, HIDDEN_BOATS, HIDDEN_WOUNDS, HIDDEN_DAMAGE, SECRETS } Secret;

static struct { Point from, to; } moved[MAX_UNITS];
static int moved_count;
static uint32_t dice;

static bool in_sight(const Game *at, int me, Point p) { return at->tiles[p.y][p.x].visible >> me & 1; }

static bool hidden(const Game *at, int me, int unit)
{
    const Unit *u = &at->units[unit];
    return u->active && u->owner < MAX_PLAYERS && u->owner != me && !in_sight(at, me, u->at);
}

// Somewhere near that it cannot see either, where such a unit could stand and nobody does.
static bool elsewhere(const Game *at, int me, int unit, Point *to)
{
    const Unit *u = &at->units[unit];
    for (int tries = 0; tries < 100; tries++) {
        Point p = {u->at.x + (int)(rng_next(&dice) % 13) - 6, u->at.y + (int)(rng_next(&dice) % 13) - 6};
        if (!map_inside(p.x, p.y) || in_sight(at, me, p) || unit_at(at, p) >= 0) continue;
        const Tile *t = &at->tiles[p.y][p.x];
        if (t->density || t->hut || t->camp || t->sea != unit_is_boat(u->type) || (!t->sea && !map_buildable(at, p.x, p.y))) continue;
        *to = p;
        return true;
    }
    return false;
}

// How strong everyone is can be looked up, and wounds count in that: so two of a kind trade theirs.
static void trade_wounds(Game *at, int me, int unit)
{
    Unit *u = &at->units[unit];
    for (int i = unit + 1; i < at->unit_count; i++) {
        Unit *v = &at->units[i];
        if (!hidden(at, me, i) || v->owner != u->owner || v->type != u->type || v->squad != u->squad || v->damage == u->damage) continue;
        int damage = u->damage;
        u->damage = v->damage, v->damage = damage;
        return;
    }
}

static bool sees_city_of(const Game *at, int me, int player)
{
    for (int i = 0; i < at->city_count; i++) if (at->cities[i].owner == player && in_sight(at, me, at->cities[i].center)) return true;
    return false;
}

static bool change(Game *at, int me, Secret secret)
{
    int count = 0;
    moved_count = 0;
    for (int p = 0; p < at->player_count; p++) {
        Player_State *o = &at->players[p];
        if (p == me || !o->alive) continue;
        if (secret == THEIR_GOLD) o->gold = o->gold > 150 ? 10 : o->gold + 400, count++;
        if (secret == THEIR_SCIENCE) o->science = o->science / 2 + 7, count++;
        if (secret == THEIR_STUDY) o->researching = NO_TECH, count++;
        if (secret == THEIR_TECHS && !sees_city_of(at, me, p)) {        // how well a city defends itself shows, where it is in sight
            // Not the one that closes borders: that shows at the border.
            o->techs ^= 1u << K_GUNPOWDER | 1u << K_RIFLING | 1u << K_FLIGHT;
            count++;
        }
        if (secret == THEIR_PLANS) o->stance = (o->stance + 2) % 5, o->rally = (Point){5, 5}, count++;
    }
    for (int i = 0; i < at->city_count; i++) {
        City *c = &at->cities[i];
        if (c->owner == me) continue;
        if (secret == THEIR_ORDERS) c->item = c->item == ITEM_WEALTH ? ITEM_NONE : ITEM_WEALTH, count++;
        if (secret == THEIR_STORES) c->build_store = c->build_store / 2 + 11, c->food_store = c->food_store / 2 + 3, count++;
        if (secret == HIDDEN_DAMAGE && !in_sight(at, me, c->center)) c->damage = c->damage ? 0 : 5, moved[moved_count].from = moved[moved_count].to = c->center, moved_count++, count++;
    }
    if (secret == THEIR_SIGHT) for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) at->tiles[y][x].seen |= 15 & ~(1 << me), count++;
    for (int i = 0; secret >= HIDDEN_SOLDIERS && secret <= HIDDEN_WOUNDS && i < at->unit_count; i++) {
        Unit *u = &at->units[i];
        if (!hidden(at, me, i)) continue;
        Secret kind = unit_is_boat(u->type) ? HIDDEN_BOATS : unit_is_soldier(u->type) ? HIDDEN_SOLDIERS : HIDDEN_CIVILIANS;
        Point from = u->at, to = u->at;
        if (secret == HIDDEN_WOUNDS) {
            if (u->type == U_FIGHTER) continue;             // it shoots back, seen or not: see the test of bombers
            u->order = u->order == ORDER_FORTIFY ? ORDER_NONE : ORDER_FORTIFY;
            if (kind != HIDDEN_SOLDIERS) u->damage = u->damage ? 0 : 3;
            else trade_wounds(at, me, i);
        }
        else {
            if (kind != secret || unit_aboard(at, i) || unit_is_plane(u->type) || (kind == HIDDEN_BOATS && unit_cargo_count(at, i)) || !elsewhere(at, me, i, &to)) continue;
            u->at = to;
        }
        moved[moved_count].from = from;
        moved[moved_count++].to = to;
        count++;
    }
    return count > 0;
}

// It sees something of it, or has met somebody by it.
static bool found_out(const Game *at, const Game *before, int me)
{
    for (int p = 0; p < at->player_count; p++) if (before->players[me].relation[p] == UNMET && at->players[me].relation[p] != UNMET) return true;
    for (int i = 0; i < moved_count; i++) if (in_sight(at, me, moved[i].from) || in_sight(at, me, moved[i].to)) return true;
    return false;
}

// Has it done anything else in one of them?
static const char *unlike(const Game *a, const Game *b, int me)
{
    const Player_State *p = &a->players[me], *q = &b->players[me];
    if (p->stance != q->stance) return "its stance";
    if (p->target_city != q->target_city || p->marching != q->marching) return "its target";
    if (memcmp(p->relation, q->relation, sizeof p->relation)) return "war and peace";
    if (memcmp(&p->rally, &q->rally, sizeof p->rally)) return "where it gathers";
    if (p->gold != q->gold || p->focus != q->focus) return "its gold";
    if (p->researching != q->researching || p->becoming != q->becoming || p->aim != q->aim) return "its studies";
    for (int o = 0; o < MAX_PLAYERS; o++) if (a->players[o].offers != b->players[o].offers) return "what it offers";
    for (int i = 0; i < a->city_count; i++) if (a->cities[i].owner == me && (a->cities[i].item != b->cities[i].item || a->cities[i].tall != b->cities[i].tall)) return "a city's orders";
    if (a->unit_count != b->unit_count) return "its units";
    for (int i = 0; i < a->unit_count; i++) {
        const Unit *u = &a->units[i], *v = &b->units[i];
        if (u->owner == me && (u->active != v->active || u->at.x != v->at.x || u->at.y != v->at.y || u->moves != v->moves || u->order != v->order)) return UNITS[u->type].name;
    }
    return NULL;
}

// How it plays its turn, step by step. One game after the other, as what it has in mind is kept in one place only.
#define STEPS 6000
static void begin(Game *at, int me) { known_forget(); ai_workers_start(); ai_start(at, me); }

// A treaty sends soldiers home, to the nearest place where nobody happens to stand.
static bool made_peace(const Game *at, const Game *before, int me)
{
    for (int p = 0; p < at->player_count; p++) if (at_war(before, me, p) && !at_war(at, me, p)) return true;
    return false;
}

static int turns[SECRETS], wrong[SECRETS];
static void compare(const Game *now, int me, Game *steps)
{
    static Game copy;
    int count = 0;
    copy = *now;
    for (begin(&copy, me); count < STEPS && ai_step(&copy); count++) steps[count] = copy;
    for (int s = SAME; s < SECRETS; s++) {
        copy = *now;
        if (!change(&copy, me, s) && s) continue;
        turns[s]++;
        begin(&copy, me);
        for (int i = 0; i < count; i++) {
            int phase = ai_phase();
            ai_step(&copy);
            // Those who walk can come upon it on the way, and then do something else.
            if (phase == AI_UNITS && (found_out(&steps[i], now, me) || found_out(&copy, now, me))) break;
            if (made_peace(&steps[i], now, me) && made_peace(&copy, now, me)) break;
            if (s == THEIR_TECHS && phase == AI_UNITS) break;        // those who walk come to see their cities
            if (s == THEIR_GOLD && player_cities(&steps[i], me) != player_cities(now, me)) break;       // it takes some with a city
            const char *what = unlike(&steps[i], &copy, me);
            if (what) {
                wrong[s]++;
                CHECK_MSG(false, "secret %d, seed %d, turn %d, player %d, phase %d: %s", s, (int)now->seed, now->turn, me, phase, what);
                if (getenv("TELL")) printf("SECRET %d phase %d %s\n", s, phase, what);
                break;
            }
            if (steps[i].rng != copy.rng) break;            // from here on they have different luck
        }
    }
}

static void test_they_do_not_peek(void)
{
    Game *steps = malloc(sizeof(Game) * STEPS);
    int from = getenv("FIRST") ? atoi(getenv("FIRST")) : 1, games = getenv("GAMES") ? atoi(getenv("GAMES")) : 3;
    static const int WORLDS[] = {WORLD_ISLANDS, WORLD_CONTINENTS, 0};
    for (int seed = from; seed < from + games; seed++) {
        dice = seed;
        game_setup_with(&g, &(GameSetup){.seed = seed, .players = 4, .difficulty = 2, .world = WORLDS[seed % 3], .people = {ANYONE, ANYONE, ANYONE, ANYONE}});
        g.players[0].human = 0;
        while (!g.win_kind) {
            game_end_turn(&g);
            int me = 1 + g.turn / 7 % 3;
            if (g.win_kind || g.turn % 7 || !g.players[me].alive) continue;
            g.players[0].human = g.turn / 21 % 2;           // rivals ask people for things, and pay each other
            compare(&g, me, steps);
            g.players[0].human = 0;
        }
    }
    free(steps);
    for (int s = HIDDEN_SOLDIERS; s < SECRETS; s++) CHECK_MSG(turns[s] || s == HIDDEN_BOATS, "secret %d was never tried", s);
    if (getenv("TELL")) for (int s = 0; s < SECRETS; s++) printf("TOTAL %d turns %d wrong %d\n", s, turns[s], wrong[s]);
}

// Another save can be loaded in the middle of a game: its workers have land of their own to look at.
static void test_a_new_turn_lists_the_land_again(void)
{
    world();
    int city = settle_at(1, 20, 20);
    crowd(city, 6);
    ai_workers_start();
    ai_list_idle_land(&g, 1);
    int before = ai.chores;
    CHECK(before > 0);
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) if (!g.tiles[y][x].density) g.tiles[y][x].improved = 1;
    ai_workers_start();
    ai_list_idle_land(&g, 1);
    CHECK_MSG(!ai.chores, "%d places to improve, and there were %d before", ai.chores, before);
}

// Fighters it cannot see are a surprise.
static void test_bombers_do_not_know_of_hidden_fighters(void)
{
    world();
    int bomber = put(U_BOMBER, 0, 20, 20), at = put(U_TANK, 1, 24, 20), fighter = put(U_FIGHTER, 1, 27, 20);
    Point goal = g.units[at].at;
    for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) g.tiles[y][x].visible = x < 26;
    int unseen = air_danger(&g, bomber, goal);
    g.tiles[20][27].visible = 1;
    int seen = air_danger(&g, bomber, goal);
    g.units[fighter].active = false;
    units_index_end();
    CHECK_MSG(seen > unseen && unseen == air_danger(&g, bomber, goal), "%d unseen, %d seen", unseen, seen);
}

// It asks for gold without knowing how much there is, and bears no grudge if there is none.
static void test_an_empty_purse_is_no_insult(void)
{
    for (int gold = 0; gold <= 100; gold += 100) {
        world();
        g.players[0].relation[1] = g.players[1].relation[0] = PEACE;
        g.players[0].gold = gold;
        int felt = ties_feeling(&g, 1, 0);
        ties_demand(&g, 1, 0);
        ties_demand_answer(&g, 1, 0, false);
        CHECK_MSG((ties_feeling(&g, 1, 0) < felt) == (gold > 0) && g.players[1].patience && !ties_demands(&g, 1, 0), "with %d gold", gold);
    }
}

int main(void)
{
    RUN(test_an_empty_purse_is_no_insult);
    RUN(test_a_new_turn_lists_the_land_again);
    RUN(test_bombers_do_not_know_of_hidden_fighters);
    RUN(test_they_do_not_peek);
    return FINISH();
}
