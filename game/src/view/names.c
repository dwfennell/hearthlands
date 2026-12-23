#include "names.h"

#include "../rules/ai.h"

const char *player_name(const Game *g, int player)
{
    if (player >= MAX_PLAYERS) return "Nobody";
    return player == 0 ? "You" : NATURE[g->players[player].nature % NATURES].people;
}

const char *city_name(const Game *g, int city)
{
    static const char *NAMES[MAX_PLAYERS][16] = {
        {"Hearthome", "Millbrook", "Alderford", "Greenhollow", "Larkfield", "Stonebridge", "Appleby", "Westmere",
         "Thornwick", "Rushden", "Oldbarrow", "Fairwater", "Harrowgate", "Elmstead", "Brackley", "Saltmarsh"},
        {"Emberfell", "Karrow", "Vashti", "Orrin", "Dunmarch", "Skarholt", "Ravensend", "Tolmar",
         "Brightforge", "Haldane", "Ironmoor", "Cinderby", "Wolfden", "Ashgrove", "Redcliff", "Garran"},
        {"Tidewatch", "Merrow", "Pelham", "Gullhaven", "Seaford", "Coralind", "Wavecrest", "Anchorage",
         "Brineholt", "Sandwick", "Lowtide", "Kelpton", "Shoreham", "Driftwood", "Mistport", "Eddystone"},
        {"Oakheart", "Fernhold", "Birchwood", "Mossley", "Deepglen", "Hazelton", "Rootwell", "Willowby",
         "Briarcliff", "Leafmere", "Acorn Hill", "Timberton", "Foxglove", "Hollybush", "Bramble", "Underwood"}};
    int name = g->cities[city].name;
    return NAMES[name / 16 % MAX_PLAYERS][name % 16];
}

const char *land_name(const Tile *t)
{
    static const char *NAMES[] = {"Ocean", "Shore", "Grassland", "Plains", "Forest", "Hills", "Mountains"};
    if (!(t->seen & 1)) return "";
    return t->river ? "River" : NAMES[t->terrain];
}

const char *improve_name(const Tile *t)
{
    static const char *NAMES[] = {"", "fishery", "farm", "farm", "lumber camp", "mine", ""};
    return NAMES[t->terrain];
}
