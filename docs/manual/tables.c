// Prints the numbers in rules.h for make_manual.py, as JSON.
#include <stdio.h>
#include "../../game/src/rules/aim.h"
#include "../../game/src/rules/city.h"
#include "../../game/src/rules/rules.h"
#include "../../game/src/view/standings.h"

#define COUNT(a) (int)(sizeof (a) / sizeof (a)[0])
#define N(name) printf(",\n\"" #name "\": %d", name)

static const UnitInfo units[] = UNIT_TABLE;
static const BuildingInfo buildings[] = BUILDING_TABLE, wonders[] = WONDER_TABLE, ship[] = SHIP_TABLE;
static const TechInfo techs[] = TECH_TABLE;
static const TraitInfo traits[] = TRAIT_TABLE;
static const PeopleInfo peoples[] = PEOPLE_TABLE;
static const OwnUnit own_units[] = OWN_UNIT_TABLE;
static const OwnBuilding own_buildings[] = OWN_BUILDING_TABLE;
static const GovernmentInfo governments[] = GOVERNMENT_TABLE;
static const Yield land[] = YIELD_TABLE, better[] = IMPROVE_TABLE, center = YIELD_CENTER, river = YIELD_RIVER;
static const uint8_t dominion[WORLDS][2] = DOMINION_TABLE, quiet[] = RAID_QUIET, grace[] = GRACE_TURNS, gold[] = GOLD_SHARE;

static const Prize prizes[COUNT(techs)] = PRIZE_TABLE;
static const uint8_t shown_by[] = GOOD_TECHS;
static const char *tech(int t) { return t == NO_TECH ? "" : techs[t].name; }
static void yield(Yield y) { printf("[%d, %d, %d]", y.food, y.production, y.trade); }

static void things(const char *name, const BuildingInfo *list, int count)
{
    printf(",\n\"%s\": [", name);
    for (int i = 0; i < count; i++)
        printf("%s{\"name\": \"%s\", \"cost\": %d, \"tech\": \"%s\", \"upkeep\": %d, \"help\": \"%s\"}", i ? ", " : "", list[i].name, list[i].cost, tech(list[i].tech), list[i].upkeep, list[i].help);
    printf("]");
}

int main(void)
{
    printf("{\"units\": [");
    for (int i = 0; i < COUNT(units); i++) {
        const UnitInfo *u = &units[i];
        printf("%s{\"name\": \"%s\", \"attack\": %d, \"defense\": %d, \"moves\": %d, \"range\": %d, \"cost\": %d, \"tech\": \"%s\", \"becomes\": \"%s\"}", i ? ", " : "",
               u->name, u->attack, u->defense, u->moves, u->range, u->cost, tech(u->tech), u->becomes == i ? "" : units[u->becomes].name);
    }
    printf("]");
    things("buildings", buildings, COUNT(buildings));
    things("wonders", wonders, COUNT(wonders));
    things("ship", ship, COUNT(ship));
    printf(",\n\"techs\": [");
    for (int i = 0; i < COUNT(techs); i++) {
        int cost = techs[i].cost;                   // as in tech_cost
        printf("%s{\"name\": \"%s\", \"cost\": %d, \"prize\": \"", i ? ", " : "", techs[i].name, cost * (TECH_FIRST + cost * TECH_SLOPE / 100) / 100);
        if (prizes[i].kind == PRIZE_UNIT) printf("%s", units[prizes[i].amount].name);
        else if (prizes[i].kind) printf("%d %s", prizes[i].amount, prizes[i].kind == PRIZE_GOLD ? "gold" : "science");
        printf("\", \"needs\": [\"%s\", \"%s\"]}", tech(techs[i].needs[0]), tech(techs[i].needs[1]));
    }
    printf("],\n\"peoples\": [");
    for (int i = 0; i < COUNT(peoples); i++) printf("%s{\"name\": \"%s\", \"traits\": [\"%s\", \"%s\"], \"way\": \"%s\"}", i ? ", " : "", peoples[i].name, traits[peoples[i].traits[0]].name, traits[peoples[i].traits[1]].name, traits[peoples[i].traits[0]].way);
    // Only theirs: the name, the common kind, and what is better about it.
    printf("],\n\"own_units\": [");
    for (int i = 0; i < COUNT(own_units); i++) printf("%s{\"people\": \"%s\", \"name\": \"%s\", \"common\": \"%s\", \"better\": \"%s\"}", i ? ", " : "", peoples[i].name, own_units[i].info.name, units[own_units[i].type].name, own_units[i].better);
    printf("],\n\"own_buildings\": [");
    for (int i = 0; i < COUNT(own_buildings); i++) printf("%s{\"people\": \"%s\", \"name\": \"%s\", \"common\": \"%s\", \"better\": \"%s\"}", i ? ", " : "", peoples[i].name, own_buildings[i].info.name, buildings[own_buildings[i].type].name, own_buildings[i].better);
    printf("],\n\"traits\": [");
    for (int i = 0; i < COUNT(traits); i++) printf("%s{\"name\": \"%s\", \"amount\": %d, \"good_at\": \"%s\"}", i ? ", " : "", traits[i].name, traits[i].amount, traits[i].good_at);
    printf("],\n\"governments\": [");
    for (int i = 0; i < COUNT(governments); i++) printf("%s{\"name\": \"%s\", \"tech\": \"%s\", \"good\": \"%s\", \"bad\": \"%s\"}", i ? ", " : "", governments[i].name, tech(governments[i].tech), governments[i].good, governments[i].bad);
    printf("],\n\"land\": [");
    for (int i = 0; i <= T_MOUNTAIN; i++) { printf(i ? ", [" : "["); yield(land[i]); printf(", "); yield(i < COUNT(better) ? better[i] : (Yield){0}); printf("]"); }
    printf("],\n\"center\": "); yield(center);
    printf(",\n\"river\": "); yield(river);
    printf(",\n\"DOM_LAND\": %d, \"DOM_LAND_LARGE\": %d, \"DOM_ISLANDS\": %d, \"DOM_ISLANDS_LARGE\": %d, \"DOM_CONTINENTS\": %d, \"DOM_CONTINENTS_LARGE\": %d", dominion[0][0], dominion[0][1], dominion[1][0], dominion[1][1], dominion[2][0], dominion[2][1]);
    for (int i = 0; i < 3; i++) printf(", \"QUIET%d\": %d, \"GRACE%d\": %d, \"GOLD%d\": %d", i, quiet[i], i, grace[i], i, gold[i]);
    static const int ages[AGES - 1] = AGE_TABLE;
    printf(",\n\"SALTPETER_TECH\": \"%s\", \"COAL_TECH\": \"%s\", \"OIL_TECH\": \"%s\", \"LEAGUE_TECH\": \"%s\", \"PORT_TECH\": \"%s\", \"RIVER_TECH\": \"%s\", \"BORDER_TECH\": \"%s\", \"AGE1\": \"%s\", \"AGE2\": \"%s\", \"AGE3\": \"%s\", \"LAUNCH_TECH\": \"%s\", \"ENGINE_TECH\": \"%s\", \"GUIDANCE_TECH\": \"%s\", \"LIFE_TECH\": \"%s\"", tech(shown_by[GOOD_SALTPETER]), tech(shown_by[GOOD_COAL]), tech(shown_by[GOOD_OIL]), tech(LEAGUE_TECH), tech(PORT_TECH), tech(RIVER_TECH), tech(BORDER_TECH), tech(ages[0]), tech(ages[1]), tech(ages[2]), tech(buildings[B_LAUNCH].tech), tech(ship[PART_ENGINE].tech), tech(ship[PART_GUIDANCE].tech), tech(ship[PART_LIFE].tech));
    N(ENGINEERING_MORE); N(AGRICULTURE_MORE); N(PRINTING_MORE); N(POWER_PERCENT); N(HOSPITAL_GROWTH);
    N(LAST_TURN); N(AIM_SHOWS); N(STANDINGS_EVERY); N(STANDINGS_FROM); N(WELL_AHEAD); N(CITY_SPACING); N(FIELD_RANGE); N(CONTENT_BASE); N(CONTENT_TEMPLE); N(CONTENT_LANDMARK); N(CONTENT_LINK); N(LINKS_MAX);
    N(DRY_POPULATION); N(SETTLER_PEOPLE); N(SETTLER_CITY_MIN); N(BUY_GOLD); N(BUY_WONDER); N(BUY_FEE); N(WEALTH_PERCENT); N(IMPROVE_TURNS); N(POST_TRADE); N(POST_RIVER_TRADE);
    N(RAIL_TURNS); N(RAIL_BARE_TURNS); N(RAIL_TIMES); N(CANAL_MOVES);
    N(ROAD_TURNS); N(FORT_TURNS); N(LINK_TRADE); N(GOODS_SAVE); N(HELP_PRODUCTION); N(TOUCHING_TRADE); N(FREE_UNITS); N(UNIT_LIMIT); N(START_GOLD);
    N(HEALTH); N(WOUND); N(HURT_PERCENT); N(COVER_PERCENT); N(RIVER_PERCENT); N(HOUSES_PERCENT); N(WALLS_PERCENT); N(FORT_PERCENT); N(CASTLE_PERCENT);
    N(FORTIFY_PERCENT); N(VETERAN_PERCENT); N(SQUAD_PERCENT); N(VETERAN_WINS); N(ELITE_PERCENT); N(ELITE_WINS); N(SPEAR_PERCENT); N(SIEGE_PERCENT); N(HEAL_CITY); N(HEAL_FIELD); N(PLUNDER_GOLD); N(CAPTURE_KEEPS);
    N(VILLAGE_GOLD); N(VILLAGE_SCIENCE); N(CAMP_GOLD); N(TRUCE_TURNS); N(DOMINION_TURNS); N(CROWD_TILES); N(TECH_SCORE); N(LARGE_ARMY); N(LEAGUE_LEAST); N(LEAGUE_PERCENT); N(LEAGUE_TURNS); N(LEAGUE_NEAR); N(LEAGUE_FADES); N(OFFICE_GOLD); N(OFFICE_HOST_GOLD); N(PART_COST); N(SHIP_TURNS); N(CARAVAN_COST); N(TRADE_BASE); N(TRADE_STEP);
    N(TRADE_FAR); N(TRADE_ABROAD); N(GALLEY_ROOM); N(GALLEON_ROOM); N(WONDER_RENOWN); N(GREAT_FIRST); N(GREAT_STEP); N(GREAT_BASE); N(GREAT_GROWTH);
    N(TRANSPORT_ROOM); N(AIR_REACH); N(CITY_PLANES); N(CARRIER_ROOM); N(FIGHTER_GUARDS); N(FLAK_REACH);
    N(GREAT_SCIENCE); N(UNREST_TURNS); N(CRAFT_PRODUCTION); N(CRAFT_TRADE); N(SACK_PEOPLE);
    printf("}\n");
}
