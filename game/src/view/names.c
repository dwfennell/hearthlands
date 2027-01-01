#include "names.h"

#include <stdio.h>
#include "../rules/rules.h"

const char *player_name(const Game *g, int player)
{
    if (player == WILD) return "Raiders";
    if (player >= MAX_PLAYERS) return "Nobody";
    return player == g->now ? "You" : people_name(g, player);
}

const char *traits_words(int people)
{
    static char words[32];
    snprintf(words, sizeof words, "%s, %s", TRAIT[PEOPLE[people].traits[0]].name, TRAIT[PEOPLE[people].traits[1]].name);
    return words;
}

const char *people_name(const Game *g, int player) { return PEOPLE[g->players[player].nature % PEOPLES].name; }

const char *city_name(const Game *g, int city)
{
    static const char *NAMES[PEOPLES][16] = {
        {"Hearthome", "Millbrook", "Alderford", "Greenhollow", "Larkfield", "Stonebridge", "Appleby", "Westmere",
         "Thornwick", "Rushden", "Oldbarrow", "Fairwater", "Harrowgate", "Elmstead", "Brackley", "Saltmarsh"},
        {"Emberfell", "Karrow", "Vashti", "Orrin", "Dunmarch", "Skarholt", "Ravensend", "Tolmar",
         "Brightforge", "Haldane", "Ironmoor", "Cinderby", "Wolfden", "Ashgrove", "Redcliff", "Garran"},
        {"Tidewatch", "Merrow", "Pelham", "Gullhaven", "Seaford", "Coralind", "Wavecrest", "Anchorage",
         "Brineholt", "Sandwick", "Lowtide", "Kelpton", "Shoreham", "Driftwood", "Mistport", "Eddystone"},
        {"Oakheart", "Fernhold", "Birchwood", "Mossley", "Deepglen", "Hazelton", "Rootwell", "Willowby",
         "Briarcliff", "Leafmere", "Acorn Hill", "Timberton", "Foxglove", "Hollybush", "Bramble", "Underwood"},
        {"Highstone", "Grimsby", "Quarrydale", "Tor Hild", "Slatewick", "Boulder Bay", "Cragmoor", "Deepdelve",
         "Granite Hall", "Pebbleton", "Hammerford", "Marblegate", "Rockwell", "Ledgemont", "Flintham", "Cairnford"},
        {"Frosthaven", "Winterwell", "Icewater", "Snowden", "Hoarfield", "Northwatch", "Whitepine", "Coldbrook",
         "Sleetmoor", "Glimmerfjord", "Torvik", "Silverfrost", "Longnight", "Polestar", "Eisenwald", "Drifthall"},
        {"Reedmere", "Marshwick", "Heronsford", "Lilybank", "Willowmere", "Sedgeley", "Otterby", "Fenbridge",
         "Cressing", "Rushwater", "Bulrush", "Eelport", "Puddleton", "Swanholm", "Ricefield", "Wetherfen"},
        {"Duskhold", "Nightfall", "Gloamgate", "Ebonwatch", "Shadowfen", "Vesper", "Blackthorn", "Umberton",
         "Lastlight", "Ravenmoor", "Eventide", "Sablecourt", "Moonrise", "Starkeep", "Twilight Hill", "Corvane"},
        {"Lampholm", "Wickford", "Candlemere", "Farlight", "Glasswick", "Beaconsby", "Lucerna", "Tallowby",
         "Brightwater", "Mirrorgate", "Amberlane", "Sparrowlight", "Inkwell", "Goldtaper", "Scrollhaven", "Dawnquay"},
        {"Hawkrest", "Longgrass", "Windhome", "Saddleback", "Skyford", "Tamarok", "Hoofbeat", "Redkite",
         "Wideacre", "Drumfire", "Galloway Ford", "Sunhorn", "Thunder Flat", "Yarrowdell", "Feathertop", "Dustwell"},
        {"Brasshaven", "Cogsworth", "Bellfound", "Coppergate", "Tinkerton", "Gearling", "Steamwell", "Rivetby",
         "Anvilton", "Chimewick", "Boltham", "Springlock", "Crucible", "Pistonbury", "Dialstead", "Lathebridge"},
        {"Highterrace", "Ricewell", "Cloudstep", "Jadebrook", "Mistfold", "Stairwater", "Plumgate", "Greenstep",
         "Teaholm", "Orderly Hill", "Cranefield", "Bamboo Gate", "Tenfold", "Lanternvale", "Quietpool", "Skyfield"}};
    // Before peoples could be chosen, each player had the list of their number.
    static const uint8_t LIST[] = {[ASHFOLK] = 1, [TIDEWARDENS] = 2, [OAKHOLDERS] = 3, [STONEKIN] = 4, [SUNFIELDERS] = 0, [FROSTMERE] = 5, [REEDFOLK] = 6, [DUSKMARCH] = 7,
                                   [LAMPWRIGHTS] = 8, [FARSTEPPE] = 9, [BRASSHAVEN] = 10, [HIGHTERRACE] = 11};
    int name = g->cities[city].name, founder = name / 16 % MAX_PLAYERS, people = g->players[founder].people;
    return NAMES[people ? LIST[(people - 1) % PEOPLES] : founder][name % 16];
}

const char *terrain_name(const Tile *t)
{
    static const char *NAMES[] = {"Ocean", "Shore", "Grassland", "Plains", "Forest", "Hills", "Mountains"};
    return NAMES[t->terrain];
}

void yield_words(char *out, int size, Yield y)
{
    const struct { int amount; const char *name; } PARTS[] = {{y.food, "food"}, {y.production, "production"}, {y.trade, "trade"}};
    int n = 0;
    out[0] = 0;
    for (int i = 0; i < 3; i++) if (PARTS[i].amount && n < size) n += snprintf(out + n, size - n, "%s%d %s", n ? " " : "", PARTS[i].amount, PARTS[i].name);
}

const char *good_name(int good)
{
    static const char *NAMES[GOODS] = {"", "wheat", "horses", "iron", "saltpeter", "coal", "oil"};
    return NAMES[good];
}

const char *good_help(int good)
{
    static const char *HELP[GOODS] = {"", "Wheat: +2 food for the city that works it", "Horses: all your riders are 30% cheaper", "Iron: swords, pikes, catapults 30% cheaper",
        "Saltpeter: guns and cannon are 30% cheaper", "Coal: factories, ironclads 30% cheaper", "Oil: tanks, planes, ships are 30% cheaper"};
    _Static_assert(GOODS_SAVE == 30, "say the right number");
    return HELP[good];
}

const char *improve_name(const Tile *t)
{
    static const char *NAMES[] = {"", "fishery", "farm", "farm", "lumber camp", "mine", ""};
    return NAMES[t->terrain];
}

const char *built_name(const Tile *t) { return t->post ? "trading post" : improve_name(t); }
