// Rivals play each other on the Mac, for balancing. Usage: league [games] [first seed] [players] [world: see below]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/rules/ai.h"
#include "../src/rules/city.h"
#include "../src/rules/game.h"
#include "../src/rules/map.h"
#include "../src/rules/players.h"
#include "../src/rules/rules.h"
#include "../src/rules/units.h"

static int by_size(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static int middle(int *v, int n) { qsort(v, n, sizeof *v, by_size); return n ? v[n / 2] : 0; }

int main(int argc, char **argv)
{
    static Game g;
    int games = argc > 1 ? atoi(argv[1]) : 200, first = argc > 2 ? atoi(argv[2]) : 1, players = argc > 3 ? atoi(argv[3]) : 4, world = argc > 4 ? atoi(argv[4]) : 0;
    static uint8_t land[MAP_MAX][MAP_MAX];
    long by_sea = 0, abroad = 0, met = 0, sunk = 0;
    static int ends[WIN_LEAGUE + 1], wins[PEOPLES], played[PEOPLES], seat[MAX_PLAYERS], length[20000];
    static int cities[4][80000], people[4][80000], tech[4][80000], share[4][20000], count[4], biggest[80000];
    static int greats, camps, huts, sacked;
    static long trades, trade_gold, helps;
    static int ruled[GOVERNMENTS], ruled_won[GOVERNMENTS], changes;
    static int stood[WONDERS], theirs[WONDERS];
    static long made[ITEM_COUNT], shots, fights, won, captures, wars, peaces, broke, dead, won_by[UNIT_TYPES], fought_by[UNIT_TYPES];
    static int forts[20000], castles[20000];
    int big = 0, tech_turn[TECHS] = {0}, tech_count[TECHS] = {0};
    for (int n = 0; n < games; n++) {
        // world: 0 one land, 1 islands, 2 and 3 the same but large, 4 continents, 5 large continents
        game_setup_with(&g, &(GameSetup){first + n, players, 1, world > 3 ? WORLD_CONTINENTS : world % 2, {ANYONE, ANYONE, ANYONE, ANYONE}, 1, world == 2 || world == 3 || world == 5 ? MAP_LARGE : 0});
        map_regions(&g, true, land);
        g.players[0].human = 0;
        while (!g.win_kind) {
            game_end_turn(&g);
            for (int i = 0; i < g.event_count; i++) {
                const Event *e = &g.events[i];
                if (e->kind == EVENT_BUILT) made[e->what]++;
                if (e->kind == EVENT_SHOT) shots++;
                if (e->kind == EVENT_FIGHT) { fights++; won += e->extra; fought_by[e->what]++; won_by[e->what] += e->extra; }
                captures += e->kind == EVENT_CAPTURE;
                if (e->kind == EVENT_CAPTURE && player_capital(&g, e->who) >= 0) {
                    Point a = g.cities[e->what].center, b = g.cities[player_capital(&g, e->who)].center;
                    by_sea += land[a.y][a.x] != land[b.y][b.x];
                }
                sunk += (e->kind == EVENT_FIGHT || e->kind == EVENT_SHOT) && e->extra && e->foe != NOBODY && unit_is_boat(e->foe);
                wars += e->kind == EVENT_WAR;
                peaces += e->kind == EVENT_PEACE;
                broke += e->kind == EVENT_BROKE;
                dead += e->kind == EVENT_DESTROYED;
                changes += e->kind == EVENT_GOVERNMENT;
                sacked += e->kind == EVENT_SACKED;
                if (e->kind == EVENT_CARAVAN) { if (e->foe == NOBODY) trades++, trade_gold += e->extra; else helps++; }
                if (e->kind == EVENT_TECH) { tech_turn[e->what] += g.turn; tech_count[e->what]++; }
            }
            if (g.turn % 50 == 0) {
                int c = g.turn / 50 - 1, most = 0;
                for (int p = 0; p < players; p++) {
                    if (!g.players[p].alive) continue;
                    int folk = 0;
                    for (int i = 0; i < g.city_count; i++) if (g.cities[i].owner == p) folk += g.cities[i].population;
                    cities[c][count[c]] = player_cities(&g, p);
                    people[c][count[c]] = folk;
                    tech[c][count[c]++] = __builtin_popcount(g.players[p].techs);
                    if (g.players[p].land * 100 / g.land > most) most = g.players[p].land * 100 / g.land;
                }
                share[c][n] = most;
                if (g.turn == 150) for (int i = 0; i < g.city_count; i++) if (g.cities[i].growths > 25) biggest[big++] = g.cities[i].tiles;
            }
        }
        for (int i = 0; i < g.city_count; i++) {
            Point a = g.cities[i].center, b = g.cities[player_capital(&g, g.cities[i].name / 16)].center;
            abroad += land[a.y][a.x] != land[b.y][b.x];
        }
        for (int a = 0; a < players; a++) for (int b = 0; b < a; b++) met += g.players[a].relation[b] != UNMET;
        for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) camps += g.tiles[y][x].camp, huts += g.tiles[y][x].hut, forts[n] += g.tiles[y][x].fort, castles[n] += g.tiles[y][x].castle;
        for (int w = 0; w < WONDERS; w++) if (wonder_holder(&g, w) != NOBODY) stood[w]++, theirs[w] += wonder_holder(&g, w) == g.winner;
        for (int p = 0; p < players; p++) ruled[g.players[p].government]++, ruled_won[g.players[p].government] += p == g.winner;
        for (int p = 0; p < players; p++) greats += g.players[p].greats;
        ends[g.win_kind]++;
        length[n] = g.turn;
        seat[g.winner]++;
        wins[g.players[g.winner].nature]++;
        for (int p = 0; p < players; p++) played[g.players[p].nature]++;
    }
    static const char *const WAY[] = {[WIN_NONE] = "NOBODY", [WIN_DOMINION] = "land", [WIN_CONQUEST] = "conquest", [WIN_EXHIBITION] = NULL, [WIN_SCORE] = "score", [WIN_SPACE] = "space", [WIN_LEAGUE] = "league"};
    int told = 0;
    printf("%d games:", games);
    for (int i = 0; i < (int)(sizeof WAY / sizeof *WAY); i++) if (WAY[i] && (i || ends[i])) printf(" %s %d ", WAY[i], ends[i]), told += ends[i];
    if (told != games) printf(" NOT COUNTED %d ", games - told);
    printf("  median end turn %d\n", middle(length, games));
    for (int c = 0; c < 4; c++)
        printf("turn %3d: %d cities, %d people, %d techs each   leader holds %d%%\n", c * 50 + 50, middle(cities[c], count[c]), middle(people[c], count[c]), middle(tech[c], count[c]), middle(share[c], games));
    printf("large cities at turn 150: median %d tiles\n", middle(biggest, big));
    printf("each game: %.1f wars  %.1f peaces  %.1f fights (%.0f%% won)  %.1f shots  %.1f captures  %.1f destroyed  %.1f broke\nwins:", (double)wars / games, (double)peaces / games, (double)fights / games, fights ? 100.0 * won / fights : 0, (double)shots / games, (double)captures / games, (double)dead / games, (double)broke / games);
    for (int i = 0; i < PEOPLES; i++) printf("  %s %.0f%%", PEOPLE[i].name, played[i] ? 100.0 * wins[i] / played[i] : 0);
    printf("\nseats:");
    for (int p = 0; p < players; p++) printf(" %d", seat[p]);
    printf("\nforts at the end: %d, of which %d castles", middle(forts, games), middle(castles, games));
    printf("\ncamps and villages left: %.1f, %.1f   sacked %.1f", (double)camps / games, (double)huts / games, (double)sacked / games);
    printf("\ngreat people: %.1f each game", (double)greats / games);
    printf("\ncaravans, each game: %.1f traded for %.0f gold each  %.1f helped with a wonder", (double)trades / games, trades ? (double)trade_gold / trades : 0, (double)helps / games);
    printf("\ngovernments at the end (and how many of those won), %.1f changes each game:", (double)changes / games);
    for (int i = 0; i < GOVERNMENTS; i++) printf("  %s %d (%d%%)", GOVERNMENT[i].name, ruled[i], ruled[i] ? 100 * ruled_won[i] / ruled[i] : 0);
    printf("\nwonders, percent of games built (and of those, held by the winner):");
    for (int w = 0; w < WONDERS; w++) printf("  %s %d (%d)", WONDERS_OF_THE_WORLD[w].name, 100 * stood[w] / games, stood[w] ? 100 * theirs[w] / stood[w] : 0);
    printf("\nsea, each game: %.1f captures from the sea  %.1f cities founded abroad  %.1f pairs met  %.1f boats sunk", (double)by_sea / games, (double)abroad / games, (double)met / games, (double)sunk / games);
    printf("\nmade each game:");
    for (int i = 1; i < ITEM_COUNT; i++) if (i != ITEM_WEALTH && (i >= 32 || i <= UNIT_TYPES)) {
        const char *name = item_name(i);
        printf("  %s %.1f", name, (double)made[i] / games);
        if (ITEM_IS_UNIT(i) && fought_by[i - 1]) printf("(%ld%%)", 100 * won_by[i - 1] / fought_by[i - 1]);
    }
    printf("\nlearned on turn:");
    for (int t = 0; t < TECHS; t++) printf("  %s %d", TECHNOLOGIES[t].name, tech_count[t] ? tech_turn[t] / tech_count[t] : 0);
    printf("\n");
    return 0;
}
