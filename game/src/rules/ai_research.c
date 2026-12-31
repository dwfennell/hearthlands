// What a rival learns next.
#include "ai_parts.h"

#define AIM_LEARN 144               // turn from which a plan says what to learn
static const int8_t AIM_ARMS[WAYS] = {[WAY_LAND] = 4, [WAY_CONQUEST] = 8, [WAY_SPACE] = 4, [WAY_LEAGUE] = 4};      // learning better ones: whoever falls behind is eaten

#define TECH_PATIENCE 145
#define PRIZE_PULL 45               // more for being the first
int ai_pick_tech(const Game *g, int player)
{
    // How much each helps in war, for growth and for learning.
    static const uint8_t HELPS[TECHS][3] = {
        [K_POTTERY] = {0, 9, 4}, [K_BRONZE] = {6, 4, 2}, [K_ARCHERY] = {7, 1, 0}, [K_RIDING] = {9, 0, 0},
        [K_MASONRY] = {4, 6, 2}, [K_WRITING] = {0, 3, 9}, [K_CURRENCY] = {1, 7, 4}, [K_IRON] = {9, 2, 1},
        [K_PHILOSOPHY] = {0, 8, 7}, [K_MATHEMATICS] = {5, 9, 4}, [K_FEUDALISM] = {7, 1, 1}, [K_GUILDS] = {3, 9, 4},
        [K_CHIVALRY] = {8, 0, 0}, [K_LEARNING] = {1, 3, 9}, [K_BANKING] = {1, 6, 5}, [K_GUNPOWDER] = {9, 1, 3},
        [K_METALLURGY] = {8, 1, 3}, [K_TACTICS] = {8, 0, 0}, [K_INDUSTRY] = {0, 6, 12},
        [K_SAILING] = {1, 1, 0}, [K_NAVIGATION] = {1, 0, 0}, [K_ENGINEERING] = {1, 8, 2}, [K_AGRICULTURE] = {0, 8, 1},
        [K_PRINTING] = {0, 2, 7}, [K_STEAM] = {2, 5, 5}, [K_RIFLING] = {10, 0, 0}, [K_COMBUSTION] = {11, 1, 0}, [K_ELECTRICITY] = {1, 9, 3},
        [K_FLIGHT] = {11, 0, 0}, [K_RADIO] = {4, 3, 3}, [K_MEDICINE] = {2, 8, 2}, [K_ECONOMICS] = {0, 7, 4}, [K_COMPUTERS] = {0, 2, 12}, [K_ROCKETRY] = {0, 1, 2}};
    static const uint8_t FOR_THE_SHIP[] = {K_ROCKETRY, K_COMPUTERS, K_MEDICINE};
    static const uint8_t AT_SEA[TECHS][3] = {[K_SAILING] = {7, 12, 5}, [K_NAVIGATION] = {6, 0, 0}};      // more, where there is a sea to cross
    const Player_State *p = &g->players[player];
    const Nature *nature = nature_of(g, player);
    int best = NO_TECH, best_score = -1;
    int war = nature->war + (p->stance >= STANCE_PREPARE ? 4 : 0) + AIM_ARMS[p->aim % WAYS], goal = NO_TECH;
    if (p->aim == WAY_LEAGUE && g->turn > AIM_LEARN) goal = !tech_known(g, player, LEAGUE_TECH) ? LEAGUE_TECH : !tech_known(g, player, PORT_TECH) && g->world != WORLD_LAND ? PORT_TECH : NO_TECH;
    if (p->aim == WAY_SPACE && g->turn > AIM_LEARN)
        for (unsigned i = 0; i < sizeof FOR_THE_SHIP && goal == NO_TECH; i++) if (!tech_known(g, player, FOR_THE_SHIP[i])) goal = FOR_THE_SHIP[i];
    // Each is worth what it brings together with all it needs first.
    for (int t = 0; t < TECHS; t++) {
        if (tech_known(g, player, t)) continue;
        uint64_t needs = 1ull << t;
        for (int again = 0; again < TECHS; again++)
            for (int n = 0; n < TECHS; n++)
                for (int k = 0; k < 2 && needs >> n & 1; k++) if (!tech_known(g, player, TECHNOLOGIES[n].needs[k])) needs |= 1ull << TECHNOLOGIES[n].needs[k];
        int total = 0, cost = 0, first = NO_TECH, first_score = -1;
        for (int n = 0; n < TECHS; n++) {
            if (!(needs >> n & 1)) continue;
            const uint8_t *helps = g->world != WORLD_LAND && AT_SEA[n][0] ? AT_SEA[n] : HELPS[n];
            int worth = helps[0] * war + helps[1] * (nature->expand + 3) + helps[2] * (nature->science + 4), score = worth * 1000 / (tech_cost(g, n) + TECH_PATIENCE);
            if (tech_prize(g, n).kind) worth += PRIZE_PULL;
            total += worth; cost += tech_cost(g, n);
            if (tech_available(g, player, n) && score > first_score) first_score = score, first = n;
        }
        int score = total * 1000 / (cost + TECH_PATIENCE) * (100 + ai_misjudges(g, player, SLIP_TECH, t)) / 100;
        if (t == goal) return first;
        if (score > best_score) { best_score = score; best = first; }
    }
    return best;
}
