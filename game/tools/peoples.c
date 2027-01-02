// One line of numbers for each seat of each game: peoples [games] [first] [world] [level]
#include "worlds.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ai.h"
#include "city.h"
#include "game.h"
#include "map.h"
#include "players.h"
#include "rules.h"
#include "units.h"
#include "league.h"
#include "ties.h"
#include "combat.h"
#define S 3
static const int AT[S] = {30, 60, 100};
typedef struct { int cities, folk, men, gold, land, house, boats, caravans, workers; } Snap;
typedef struct {
    Snap at[S];
    int wars, first_war, wars100, weak, near, pile, man, hear, peaces, war_turns, trades, trade_gold, helps, offices, wonders, boats, caps, lost, fights, shots, gov100, gov60, allied, founded, gold_sum, turns, built[256], tech[TECHS], order[TECHS], techs, techs60, techs100, farms, mines, causes[CAUSES], feeling, gifts, founded_late, burnt;
    double siege_men, sieges, farm, mine, riders, guns, hold, posts, improved, forts, castles, space, coast, walls, squads, roads, out, dens, own100, inland_ring, standing;
} Row;
static int far2(Point a, Point b) { int x = abs(a.x - b.x), y = abs(a.y - b.y); return x > y ? x : y; }
static int gap(const Game *g, int a, int b) { int best = 999; for (int i = 0; i < g->city_count; i++) for (int j = 0; j < g->city_count; j++) if (g->cities[i].owner == a && g->cities[j].owner == b) { int d = far2(g->cities[i].center, g->cities[j].center); if (d < best) best = d; } return best; }
int main(int argc, char **argv)
{
    static Game g; static Row r[4];
    int games = atoi(argv[1]), first = atoi(argv[2]), world = atoi(argv[3]), level = atoi(argv[4]);
    for (int n = 0; n < games; n++) {
        game_setup_with(&g, &(GameSetup){first + n, 4, level, tool_world(world), {ANYONE, ANYONE, ANYONE, ANYONE}, 1, tool_size(world)});
        g.players[0].human = 0;
        memset(r, 0, sizeof r);
        for (int p = 0; p < 4; p++) r[p].first_war = 200, r[p].gov60 = r[p].gov100 = 0;
        while (!g.win_kind) {
            int str[4]; for (int p = 0; p < 4; p++) str[p] = player_strength(&g, p);
            game_end_turn(&g);
            for (int i = 0; i < g.event_count; i++) {
                const Event *e = &g.events[i];
                if (e->kind == EVENT_CAPTURE && e->other < 4) r[e->other].lost++;
                if (e->who >= 4) continue;
                Row *q = &r[e->who];
                switch (e->kind) {
                case EVENT_WAR: if (e->extra || e->other >= 4) break;
                    q->wars++; if (g.turn <= 100) q->wars100++; if (g.turn < q->first_war) q->first_war = g.turn; q->causes[e->what]++;
                    { int weak = 1, near = 1; for (int o = 0; o < 4; o++) if (o != e->who && o != e->other && g.players[o].alive && g.players[e->who].relation[o] != UNMET) { weak &= str[o] >= str[e->other]; near &= gap(&g, e->who, o) >= gap(&g, e->who, e->other); } { int pile = 0; for (int o = 0; o < 4; o++) pile |= o != e->who && o != e->other && g.players[o].alive && at_war(&g, o, e->other); q->pile += pile; } q->weak += weak; q->near += near; } break;
                case EVENT_PEACE: q->peaces++; if (e->other < 4) r[e->other].peaces++; break;
                case EVENT_CARAVAN: if (e->foe == NOBODY) q->trades++, q->trade_gold += e->extra; else q->helps++; break;
                case EVENT_OFFICE: q->offices++; break;
                case EVENT_CAPTURE: q->caps++; break;
                case EVENT_FIGHT: q->fights++; break;
                case EVENT_SHOT: q->shots++; break;
                case EVENT_FOUNDED: q->founded++; break;
                case EVENT_ALLIED: q->allied++; r[e->other].allied++; break;
                case EVENT_BUILT: q->built[e->what]++; if (ITEM_IS_WONDER(e->what)) q->wonders++; if (ITEM_IS_UNIT(e->what) && unit_is_boat(e->what - 1)) q->boats++; break;
                case EVENT_TECH: if (!q->tech[e->what]) q->tech[e->what] = g.turn, q->order[e->what] = ++q->techs; break;
                }
            }
            for (int i = 0; i < g.change_count; i++) if (g.changes[i].kind == CHANGE_SHRINK && g.changes[i].city < g.city_count && g.cities[g.changes[i].city].owner < 4) r[g.cities[g.changes[i].city].owner].burnt++;
            for (int p = 0; p < 4; p++) { if (!g.players[p].alive) continue; r[p].turns++; r[p].gold_sum += g.players[p].gold; for (int o = 0; o < 4; o++) if (o != p && g.players[o].alive && at_war(&g, p, o)) { r[p].war_turns++; break; } }
            for (int c = 0; c < g.city_count; c++) { int m[4] = {0}, o = g.cities[c].owner; if (o >= 4) continue; for (int i = 0; i < g.unit_count; i++) { const Unit *u = &g.units[i]; if (u->active && u->owner < 4 && unit_is_soldier(u->type) && u->type != U_SCOUT && far2(u->at, g.cities[c].center) <= 4 && at_war(&g, o, u->owner)) m[u->owner] += unit_men(u); } for (int p = 0; p < 4; p++) if (m[p] > 2) r[p].siege_men += m[p], r[p].sieges++; }
            for (int s = 0; s < S; s++) if (g.turn == AT[s]) for (int p = 0; p < 4; p++) {
                Snap *x = &r[p].at[s]; Row *q = &r[p];
                x->gold = g.players[p].gold; x->land = g.players[p].land;
                int men = 0, riders = 0, guns = 0, hold = 0, squads = 0, out = 0;
                for (int i = 0; i < g.unit_count; i++) { const Unit *u = &g.units[i]; if (!u->active || u->owner != p) continue;
                    if (unit_is_boat(u->type)) x->boats++; if (u->type == U_CARAVAN) x->caravans++; if (u->type == U_WORKER) x->workers++;
                    if (unit_is_soldier(u->type) && u->type != U_SCOUT) { const UnitInfo *t = unit_of(&g, u); int m = unit_men(u); men += m; riders += t->moves > 2 ? m : 0; guns += t->range > 1 ? m : 0; hold += t->defense > t->attack ? m : 0; squads += !!u->squad; const Tile *l = &g.tiles[u->at.y][u->at.x]; out += !(l->density && g.cities[l->city].owner == p) ? m : 0; } }
                x->men = men;
                double space = 0; int nc = 0, coast = 0, walls = 0; double ring = 0; int cap = player_capital(&g, p);
                for (int i = 0; i < g.city_count; i++) { const City *c = &g.cities[i]; if (c->owner != p) continue; nc++; x->folk += c->population; x->house += c->tiles; Point d; coast += city_dock(&g, i, false, &d); walls += city_has(c, B_WALLS);
                    int least = 99; for (int j = 0; j < g.city_count; j++) if (j != i && g.cities[j].owner == p) { int dd = far2(c->center, g.cities[j].center); if (dd < least) least = dd; } if (least < 99) space += least; if (cap >= 0) ring += far2(c->center, g.cities[cap].center); }
                x->cities = nc;
                if (AT[s] == 60) q->techs60 = tech_count(&g, p); else if (AT[s] == 100) q->techs100 = tech_count(&g, p);
                if (AT[s] == 60) q->gov60 = g.players[p].government;
                if (AT[s] == 100) { double m = men ? men : 1, c = nc ? nc : 1; q->gov100 = g.players[p].government; q->riders = riders / m; q->guns = guns / m; q->hold = hold / m; q->squads = squads; q->out = out / m; q->space = space / c; q->inland_ring = ring / c; q->coast = coast / c; q->walls = walls / c; q->dens = (double)x->folk / (x->house ? x->house : 1);
                    int posts = 0, imp = 0, farm = 0, mine = 0, roads = 0, forts = 0, castles = 0; for (int y = 0; y < map_size; y++) for (int xx = 0; xx < map_size; xx++) { const Tile *t = &g.tiles[y][xx]; if (land_holder(&g, xx, y) != p) continue; imp += t->improved; farm += t->improved && !t->post && t->terrain < T_FOREST && t->terrain > T_COAST; mine += t->improved && !t->post && t->terrain >= T_FOREST; posts += t->improved && t->post; roads += t->road; forts += t->fort; castles += t->castle; }
                    q->posts = posts / (double)(imp ? imp : 1); q->improved = imp / c; q->farm = farm / (double)(imp ? imp : 1); q->mine = mine / (double)(imp ? imp : 1); q->roads = roads / c; q->forts = forts; q->castles = castles;
                    int f = 0, k = 0; for (int o = 0; o < 4; o++) if (o != p && g.players[o].alive && g.players[p].relation[o] != UNMET) f += ties_feeling(&g, p, o), k++; q->feeling = k ? f * 10 / k : 0; }
            }
        }
#define D(n, v) do { if (head) printf("%s,", n); else printf("%g,", (double)(v)); } while (0)
        for (int p = first + n == first ? -1 : 0; p < 4; p++) { int head = p < 0; Row *q = &r[head ? 0 : p]; char b[32]; int P = head ? 0 : p;
            D("nature", g.players[P].nature); D("won", g.winner == P); D("how", g.win_kind); D("end", g.turn); D("alive", g.players[P].alive); D("aim", g.players[P].aim);
            for (int s = 0; s < S; s++) {
#define X(f) sprintf(b, #f "%d", AT[s]); D(b, q->at[s].f)
                X(cities); X(folk); X(men); X(gold); X(land); X(house); X(boats); X(workers); }
#define Q(f) D(#f, q->f)
            Q(wars); Q(wars100); Q(first_war); Q(weak); Q(near); Q(pile); Q(peaces); Q(war_turns); Q(trades); Q(helps); Q(offices); Q(wonders); Q(caps); Q(lost); Q(fights); Q(shots); Q(gov60); Q(gov100); Q(allied); Q(founded); Q(burnt); D("boats", q->boats);
            D("gold", q->turns ? q->gold_sum / q->turns : 0); Q(riders); Q(guns); Q(hold); Q(out); Q(squads); Q(posts); Q(improved); Q(roads); Q(forts); Q(castles); Q(space); Q(inland_ring); Q(coast); Q(walls); Q(dens); Q(feeling); Q(farm); D("host", q->sieges ? q->siege_men / q->sieges : 0); D("sieges", q->sieges); Q(mine); Q(techs60); Q(techs100);
            D("caravans", q->built[ITEM_UNIT(U_CARAVAN)]); D("settlers", q->built[ITEM_UNIT(U_SETTLER)]);
            for (int c = 1; c < CAUSES; c++) { sprintf(b, "cause%d", c); D(b, q->causes[c]); }
            for (int t = 0; t < TECHS; t++) { sprintf(b, "t_%s", TECHNOLOGIES[t].name); D(b, q->order[t] ? q->order[t] : 35); }
            printf("\n"); }
    }
}
