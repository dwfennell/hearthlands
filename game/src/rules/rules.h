// Every number worth tuning, in one place.
#ifndef RULES_H
#define RULES_H

#include "types.h"

// Map: shares are percentages of land unless noted.
#define LAND_PERCENT 48             // of the whole map, before tidying
#define MOUNTAIN_PERCENT 6
#define HILLS_PERCENT 13
#define FOREST_PERCENT 24           // of what is left after high ground
#define PLAINS_PERCENT 30           // of what is left after high ground
#define COAST_PERCENT 60            // of low land beside the ocean
#define RIVERS_WANTED 6
#define RIVER_MIN_LENGTH 7
#define LANDMASS_MIN 60             // tiles; smaller areas are islets
#define ISLET_MIN 6                 // smaller ones sink

// Start position.
#define START_ROOM_RANGE 2
#define START_ROOM_MIN 8            // buildable tiles within that range
#define START_SEA_BONUS 30          // worth this many tiles of extra room

// Island worlds: four homes around a small one in the middle.
#define ISLAND_LAND_PERCENT 42
#define ISLAND_HOME_MIN 130         // tiles, so that nobody starts on a rock
#define ISLAND_RIVER_MIN 4
#define CHANNEL_WIDTH 3             // sea kept between them

// Continents: two big lands with a strait between them.
#define CONTINENT_LAND_PERCENT 48
#define CONTINENT_MIN 330           // tiles, enough for two peoples
#define STRAIT_WIDTH 4


// Units.
#define SETTLER_MOVES 2
#define SIGHT 2                     // tiles revealed around units and cities
#define CITY_SPACING 3              // least distance between city centers

// Cities.
#define FIELD_RANGE 2               // citizens work this far from any city tile
#define SURPLUS_WANTED 3            // food first until this much is left over; then land is worth all it gives
// What people with no land to work make in town.
#ifndef CRAFT_PRODUCTION
#define CRAFT_PRODUCTION 1
#endif
#ifndef CRAFT_TRADE
#define CRAFT_TRADE 1
#endif
#define HELP_PRODUCTION 2           // from workers who stay in town, one team for each city
#define STORE_BASE 8                // food needed to grow: base + a share of population
#ifndef STORE_PERCENT
#define STORE_PERCENT 350           // that share, in percent
#endif
#define DENSITY_MAX 3
#define WIDE_UP 3                   // a wide city builds up once in this many times
#define TALL_OUT 6                  // a tall one builds out once in this many
#define FERTILE_PULL 3              // how far a covered farm goes for better land
#define UP_SIDES 2                  // sides as tall (or water, or a mountain) before a house can go up
#define WIDE_SIDES 3                // a wide city waits for this many, so it thins out toward its edge
#define RUINS_TURNS 5
#define ROAD_RANGE 6                // gap between two cities that workers will offer to cross
#define TOUCHING_TRADE 2            // for each city that touches this one

// Food, production, trade.
#define YIELD_CENTER {2, 3, 2}
#define YIELD_RIVER {1, 0, 1}       // added to the terrain
#define YIELD_TABLE { \
    [T_OCEAN] = {0, 0, 0}, [T_COAST] = {1, 0, 2}, [T_GRASS] = {2, 0, 0}, [T_PLAINS] = {1, 1, 0}, \
    [T_FOREST] = {1, 2, 0}, [T_HILLS] = {0, 2, 0}, [T_MOUNTAIN] = {0, 0, 0} }

// With less than this, or slower work, rivals who never farmed did just as well.
#define IMPROVE_TABLE { \
    [T_COAST] = {2, 0, 0}, [T_GRASS] = {2, 0, 0}, [T_PLAINS] = {2, 0, 0}, \
    [T_FOREST] = {0, 2, 0}, [T_HILLS] = {0, 3, 0} }
// Or a trading post, on any of these but the coast. Everywhere they lose to farms and mines, and
// 3 on any land made farms pointless: this way it matters where they are.
#define POST_TRADE 2
#define POST_RIVER_TRADE 2          // more on a river
// Later ideas make all land that is already improved a little better.
#define ENGINEERING_MORE 1          // production, for each mine and lumber mill
#define AGRICULTURE_MORE 1          // food, for each farm and fishery
#define PRINTING_MORE 1             // trade, for each trading post
#define LINK_TRADE 2                // in a city, for each one joined to it by road or river, up to LINKS_MAX

// Found here and there on the map. A city that works the tile holds what is there, and
// so does a soldier in a fort on it.
#define GOOD_TABLE { [GOOD_WHEAT] = {2, 0, 0}, [GOOD_HORSES] = {0, 1, 0}, [GOOD_IRON] = {0, 1, 0}, \
    [GOOD_SALTPETER] = {0, 1, 1}, [GOOD_COAL] = {0, 3, 0}, [GOOD_OIL] = {0, 3, 1} }
// What a player must know to see it, and to get anything from it.
#define GOOD_TECHS { [GOOD_NONE] = NO_TECH, [GOOD_WHEAT] = NO_TECH, [GOOD_HORSES] = NO_TECH, [GOOD_IRON] = NO_TECH, \
    [GOOD_SALTPETER] = K_GUNPOWDER, [GOOD_COAL] = K_STEAM, [GOOD_OIL] = K_COMBUSTION }
#ifndef GOODS_SAVE
#define GOODS_SAVE 30               // percent off what unit_needs says, and off factories with coal
#endif
#define GOOD_CELL 9                 // one of each at most in every square of this many tiles
#define GOOD_PERCENT 60             // how many of those squares have it

// Where cities like to spread. Each neighbor already in the city adds 1. They keep off
// rivers, goods and improved land until there is nothing else, and no house can go up.
#define SCORE_TABLE { [T_COAST] = 1, [T_GRASS] = 0, [T_PLAINS] = 2, [T_FOREST] = 0, [T_HILLS] = -1 }
#define SCORE_ROAD 2                // beside a road
#define SCORE_JITTER 3              // random, from 0 to one less than this

// Limits on how big a city gets. A city at a limit waits; it does not shrink.
#ifndef CONTENT_BASE
#define CONTENT_BASE 12             // plus trade
#endif
#define CONTENT_TEMPLE 6
#ifndef TEMPLE_TRADE
#define TEMPLE_TRADE 3              // pilgrims; with less, a temple costs more than it brings
#endif
#define CONTENT_LANDMARK 12         // walls, monument
#define CONTENT_LINK 6              // for each city joined by road or river, up to three
#define LINKS_MAX 3
#define DRY_POPULATION 20           // more needs an aqueduct

// Making things.
#define SETTLER_PEOPLE 2            // who leave the city with a settler
#define SETTLER_CITY_MIN 4          // people needed before a settler can leave
#define BUY_GOLD 2                  // gold for each production still missing
#define BUY_WONDER 4                // the same, for a wonder
#define BUY_FEE 10
#define WEALTH_PERCENT 50            // of production, as gold
#define WORKSHOP_PERCENT 50
#define FACTORY_PERCENT 50
#ifndef POWER_PERCENT
#define POWER_PERCENT 50
#endif
#ifndef HOSPITAL_GROWTH
#define HOSPITAL_GROWTH 25          // percent less food to grow
#endif
#define GRANARY_KEEPS 50            // percent of the food store kept after growing
#define IMPROVE_TURNS 3
#define ROAD_TURNS 1
#define RAIL_TECH K_STEAM
#define RAIL_TURNS 2                // on a road
#define RAIL_BARE_TURNS 3           // on bare land, or across a river
#define RAIL_TIMES 4                // as far for one move
#define FORT_TURNS 5                // for a castle too, on bare land or in place of a fort

// Money and learning, in percent of trade kept as gold by Focus_Kind.
#define GOLD_SHARE {50, 80, 25}
#define LIBRARY_PERCENT 50
#define UNIVERSITY_PERCENT 75
#define MARKET_PERCENT 50
#define BANK_PERCENT 50
#ifndef LAB_PERCENT
#define LAB_PERCENT 50
#endif
#ifndef EXCHANGE_PERCENT
#define EXCHANGE_PERCENT 50
#endif
#ifndef UNIT_LIMIT
#define UNIT_LIMIT 120              // for each player, whoever else is left
#endif
#define FREE_UNITS 2                // for each city, before upkeep
#define START_GOLD 30

// What a people can be good at, whoever plays them. The amount is a percentage.
typedef enum { FIERCE, MERCHANT, SCHOLARLY, INDUSTRIOUS, PIONEERING, STEADFAST, FERTILE, DISCIPLINED, TRAITS } Trait;
typedef struct { const char *name; uint8_t amount; const char *good_at, *way; } TraitInfo;     // way: how rivals play who lead with it
extern const TraitInfo TRAIT[TRAITS];
#define TRAIT_TABLE { \
    [FIERCE]      = {"Fierce", 7, "Soldiers attack harder", "Raids early, and burns houses"}, \
    [MERCHANT]    = {"Merchant", 15, "Cities earn more gold", "Would rather trade than fight"}, \
    [SCHOLARLY]   = {"Scholarly", 20, "Cities learn faster", "Races to learn everything"}, \
    [INDUSTRIOUS] = {"Industrious", 16, "Cities make things faster", "Tall cities, and wonders"}, \
    [PIONEERING]  = {"Pioneering", 9, "Settlers and workers cost less", "Settles every open place"}, \
    [STEADFAST]   = {"Steadfast", 20, "Soldiers defend harder", "Slow to anger, slow to forgive"}, \
    [FERTILE]     = {"Fertile", 10, "Cities need less food to grow", "Big cities, all well fed"}, \
    [DISCIPLINED] = {"Disciplined", 13, "Soldiers cost less to make", "Waits, then takes from the weak"} }

// Each people has two. The first is also what they are known for, and how they play as rivals.
typedef struct { const char *name; uint8_t traits[2]; } PeopleInfo;
extern const PeopleInfo PEOPLE[PEOPLES];
#define PEOPLE_TABLE { \
    [ASHFOLK]     = {"Ashfolk", {FIERCE, INDUSTRIOUS}}, \
    [TIDEWARDENS] = {"Tidewardens", {MERCHANT, PIONEERING}}, \
    [OAKHOLDERS]  = {"Oakholders", {SCHOLARLY, STEADFAST}}, \
    [STONEKIN]    = {"Stonekin", {INDUSTRIOUS, MERCHANT}}, \
    [SUNFIELDERS] = {"Sunfielders", {PIONEERING, FERTILE}}, \
    [FROSTMERE]   = {"Frostmere", {STEADFAST, DISCIPLINED}}, \
    [REEDFOLK]    = {"Reedfolk", {FERTILE, SCHOLARLY}}, \
    [DUSKMARCH]   = {"Duskmarch", {DISCIPLINED, FIERCE}}, \
    [LAMPWRIGHTS] = {"Lampwrights", {SCHOLARLY, MERCHANT}}, \
    [FARSTEPPE]   = {"Farsteppe", {PIONEERING, FIERCE}}, \
    [BRASSHAVEN]  = {"Brasshaven", {INDUSTRIOUS, STEADFAST}}, \
    [HIGHTERRACE] = {"Highterrace", {DISCIPLINED, FERTILE}} }

// Governments, in percent.
#ifndef MONARCHY_FIGHT
#define MONARCHY_FIGHT 30
#endif
#ifndef MONARCHY_SCIENCE
#define MONARCHY_SCIENCE 10         // less
#endif
#ifndef REPUBLIC_TRADE
#define REPUBLIC_TRADE 10
#endif
#ifndef COUNCIL_PRODUCTION
#define COUNCIL_PRODUCTION 20
#endif
#ifndef COUNCIL_GOLD
#define COUNCIL_GOLD 10             // less
#endif
#define DEMOCRACY_TRADE 25
#define DEMOCRACY_FIGHT 10          // less
#define COMMUNISM_PRODUCTION 30
#define COMMUNISM_GOLD 20           // less
#define FASCISM_FIGHT 40
#define FASCISM_SCIENCE 25          // less
#define LARGE_ARMY 4                // soldiers each city keeps for nothing under the last two
#define UNREST_TURNS 2              // for each change
typedef enum { EFFECT_FIGHT, EFFECT_PRODUCTION, EFFECT_GOLD, EFFECT_SCIENCE, EFFECTS } Effect;
typedef struct { uint8_t tech, free_units; int8_t percent[EFFECTS]; const char *name, *good, *bad; } GovernmentInfo;
extern const GovernmentInfo GOVERNMENT[GOVERNMENTS];
#define GOVERNMENT_TABLE { \
    [GOV_CHIEFDOM] = {NO_TECH, FREE_UNITS, {0}, "Chiefdom", "No strengths", "No weaknesses"}, \
    [GOV_MONARCHY] = {K_IRON, FREE_UNITS, {[EFFECT_FIGHT] = MONARCHY_FIGHT, [EFFECT_SCIENCE] = -MONARCHY_SCIENCE}, "Monarchy", "Soldiers fight 30% better", "10% less science"}, \
    [GOV_REPUBLIC] = {K_PHILOSOPHY, 0, {[EFFECT_GOLD] = REPUBLIC_TRADE, [EFFECT_SCIENCE] = REPUBLIC_TRADE}, "Republic", "+10% gold and science", "Every soldier costs gold"}, \
    [GOV_COUNCIL]  = {K_GUILDS, FREE_UNITS, {[EFFECT_PRODUCTION] = COUNCIL_PRODUCTION, [EFFECT_GOLD] = -COUNCIL_GOLD}, "Guild Council", "+20% production", "10% less gold"}, \
    [GOV_DEMOCRACY] = {K_ECONOMICS, 0, {[EFFECT_GOLD] = DEMOCRACY_TRADE, [EFFECT_SCIENCE] = DEMOCRACY_TRADE, [EFFECT_FIGHT] = -DEMOCRACY_FIGHT}, "Democracy", "+25% gold and science", "Soldiers cost gold, fight 10% worse"}, \
    [GOV_COMMUNISM] = {K_INDUSTRY, LARGE_ARMY, {[EFFECT_PRODUCTION] = COMMUNISM_PRODUCTION, [EFFECT_GOLD] = -COMMUNISM_GOLD}, "Communism", "+30% production, more free soldiers", "20% less gold"}, \
    [GOV_FASCISM]   = {K_RADIO, LARGE_ARMY, {[EFFECT_FIGHT] = FASCISM_FIGHT, [EFFECT_SCIENCE] = -FASCISM_SCIENCE}, "Fascism", "Fight 40% better, more free soldiers", "25% less science"} }

// Fighting.
#define HEALTH 10
#define WOUND 2                     // lost in each round
#define HURT_PERCENT 5              // strength kept is 100 - this x damage
#define COVER_PERCENT 40            // forest and hills
#define RIVER_PERCENT 20
#ifndef HOUSES_PERCENT
#define HOUSES_PERCENT 25           // on your own city's tiles
#endif
#ifndef WALLS_PERCENT
#define WALLS_PERCENT 75            // at the center, on top
#endif
#ifndef FORT_PERCENT
#define FORT_PERCENT 50             // for whoever holds it, on top of the terrain
#endif
#ifndef CASTLE_PERCENT
#define CASTLE_PERCENT 75
#endif
#define FORT_TECH K_MASONRY
#define CASTLE_TECH K_FEUDALISM
#define BORDER_TECH K_FEUDALISM     // those who know it let nobody in at peace but friends, allies and caravans
#define FORTIFY_PERCENT 40
// Three of a kind side by side can join for good. They cost and count as much as before.
#define SQUAD 3
#ifndef SQUAD_TECH
#define SQUAD_TECH K_FEUDALISM
#endif
#ifndef SQUAD_PERCENT
#define SQUAD_PERCENT 75            // better, both ways
#endif
#define SQUAD_SHOTS 2               // times the damage from afar
// Whoever wins this many fights becomes a veteran, and later elite. Percent better, both ways.
#define VETERAN_WINS 2
#define VETERAN_PERCENT 25
#define ELITE_WINS 5
#ifndef ELITE_PERCENT
#define ELITE_PERCENT 50
#endif
#define SPEAR_PERCENT 60            // spearmen and pikemen against riders
#define SIEGE_PERCENT 60            // siege weapons against a city center or a fort
// The people of a city fight for it too, with the arms their people know how to make.
#ifndef MILITIA_ARMS
#define MILITIA_ARMS 50             // percent of the defense of the best soldiers on foot
#endif
#define MILITIA_PEOPLE 5            // people for each point more
#define SHOT_MAX 5                  // most damage from range
#define HEAL_CITY 3
#define HEAL_FIELD 1
#define PLUNDER_GOLD 3              // for each house burned
#define CAPTURE_KEEPS 70            // percent chance for each building

// Villages, camps and raiders.
#define VILLAGE_LAND 95             // tiles of land for each village
#define VILLAGE_APART 5
#define VILLAGE_AWAY 4              // from where anyone starts
#define VILLAGE_GOLD 40
#define VILLAGE_SCIENCE 30
#define VILLAGE_MAP 6               // tiles shown around it
#define CAMP_LAND 220
#define CAMP_APART 9
#define CAMP_AWAY 9
#define CAMP_GOLD 60                // for whoever clears one
#define RAID_QUIET {45, 30, 20}     // by difficulty: no raiders before this turn
#define RAID_TURNS 12               // between one raider and the next, from each camp
#define RAID_REACH 14               // moves to a city worth going to
#define RAIDER_NERVE 30             // percent: they attack with odds better than this
#define RAIDER_AGE 50               // turns before they are better armed
#define WILD_LIMIT 16               // guards included
#define SACK_GOLD 20                // taken from a city with nobody to hold it, and a quarter of the rest
#define SACK_PEOPLE 2

// Treaties.
#ifndef TECH_SCORE
#define TECH_SCORE 16               // points for each discovery; 2 a person, 1 a tile
#endif
#define GRACE_TURNS {35, 22, 12}    // by difficulty: no rival attacks a person sooner
#define PATIENCE_TURNS 12           // after a person refuses peace, an alliance or a demand
#define PRESENT_GOLD 40             // the first gift to a rival, and one more for each turn of the game
#define PRESENT_WARMTH 2
#define DEMAND_LEAST 20
#define DEMAND_GOLD 20              // and one more for each turn of the game, or whatever there is
#define REFUSED_GRUDGE 2
#define LEFT_GRUDGE 3               // for ending an alliance
#define CROWD_TILES 7               // a new city closer than this to one of theirs is too close
#define CROWD_GRUDGE 3
#define WAR_GRUDGE 4                // for declaring war, on them or on their ally
#define PEACE_SOONEST 8             // turns before a rival at war ends it for nothing
#define TRUCE_TURNS 10              // no new war sooner than this after peace or meeting

// Winning.
#define LAST_TURN 200
// Percent of the land that wins, by world: the usual size, and large. It is harder to hold
// much of a land that is wide, or that lies across the sea.
#ifndef DOMINION_TABLE
#define DOMINION_TABLE {[WORLD_LAND] = {62, 50}, [WORLD_ISLANDS] = {59, 47}, [WORLD_CONTINENTS] = {61, 47}}
#endif
#ifndef DOMINION_TURNS
#define DOMINION_TURNS 5            // to hold it, in all
#endif
// The Trade League: open offices in this many of all foreign cities, for this many turns.
#define LEAGUE_TECH K_ECONOMICS
#define LEAGUE_NEAR 3               // turns in the lead before the others act
#ifndef LEAGUE_PERCENT
#define LEAGUE_PERCENT 50
#endif
#ifndef LEAGUE_LEAST
#define LEAGUE_LEAST 5              // offices, however few cities there are
#endif
#ifndef LEAGUE_TURNS
#define LEAGUE_TURNS 12
#endif
#ifndef LEAGUE_FADES
#define LEAGUE_FADES 4              // turns in which a war that keeps someone from leading takes one of those back
#endif
#define OFFICE_GOLD 2               // each turn, for whose it is
#define OFFICE_HOST_GOLD 1          // and for whose city it is in
#define OFFICE_AGAIN 50             // percent of the usual price, in a city that has your office already
#define RIVER_TECH K_SAILING        // whoever knows it goes along rivers as if they were roads, and their cities are joined by them
#define PORT_TECH K_NAVIGATION      // caravans sail from port to port

// The space race. Rivals come to stop whoever has a launch site.
#ifndef LAUNCH_COST
#define LAUNCH_COST 1200
#endif
#ifndef PART_COST
#define PART_COST 3600
#endif
#ifndef SHIP_TURNS
#define SHIP_TURNS 10               // on its way
#endif
#define SHIP_TABLE { \
    [PART_ENGINE]   = {PART_COST, K_ROCKETRY, 0, "Ship Engine", "A part of your ship"}, \
    [PART_GUIDANCE] = {PART_COST, K_COMPUTERS, 0, "Ship Guidance", "A part of your ship"}, \
    [PART_LIFE]     = {PART_COST, K_MEDICINE, 0, "Life Support", "A part of your ship"} }

#ifndef GALLEY_DEFENSE
#define GALLEY_DEFENSE 9            // soldiers drown with it, so it should be hard to sink
#endif
// Caravans. Trading pays the base and a little for each tile between the two cities.
#ifndef CARAVAN_COST
#define CARAVAN_COST 40             // all of it goes into a wonder
#endif
#ifndef TRADE_BASE
#define TRADE_BASE 10
#endif
#ifndef TRADE_STEP
#define TRADE_STEP 3
#endif
#define TRADE_FAR 24                // further pays no more
#ifndef TRADE_ABROAD
#define TRADE_ABROAD 50             // percent more in someone else's city
#endif
// attack, defense, moves, range, cost, technology, name, what it becomes
typedef struct {
    uint8_t attack, defense, moves, range, cost, tech, becomes;
    const char *name;
} UnitInfo;
#define UNIT_TABLE { \
    [U_SETTLER]   = {0, 0, SETTLER_MOVES, 0, 30, NO_TECH, U_SETTLER, "Settlers"}, \
    [U_WORKER]    = {0, 0, 2, 0, 20, NO_TECH, U_WORKER, "Workers"}, \
    [U_SCOUT]     = {1, 2, 4, 1, 12, NO_TECH, U_SCOUT, "Scout"}, \
    [U_WARRIOR]   = {5, 4, 2, 1, 14, NO_TECH, U_SPEARMAN, "Warriors"}, \
    [U_ARCHER]    = {6, 4, 2, 2, 24, K_ARCHERY, U_ARCHER, "Archers"}, \
    [U_SPEARMAN]  = {5, 8, 2, 1, 22, K_BRONZE, U_PIKEMAN, "Spearmen"}, \
    [U_HORSEMAN]  = {8, 5, 4, 1, 30, K_RIDING, U_KNIGHT, "Horsemen"}, \
    [U_SWORDSMAN] = {11, 8, 2, 1, 36, K_IRON, U_MUSKETEER, "Swordsmen"}, \
    [U_CATAPULT]  = {11, 3, 2, 2, 42, K_MATHEMATICS, U_CANNON, "Catapult"}, \
    [U_PIKEMAN]   = {8, 14, 2, 1, 42, K_FEUDALISM, U_MUSKETEER, "Pikemen"}, \
    [U_KNIGHT]    = {16, 10, 4, 1, 56, K_CHIVALRY, U_CAVALRY, "Knights"}, \
    [U_MUSKETEER] = {17, 20, 2, 1, 60, K_GUNPOWDER, U_RIFLEMAN, "Musketeers"}, \
    [U_CANNON]    = {22, 6, 2, 2, 78, K_METALLURGY, U_ARTILLERY, "Cannon"}, \
    [U_CAVALRY]   = {26, 16, 4, 1, 84, K_TACTICS, U_TANK, "Cavalry"}, \
    [U_GALLEY]    = {0, GALLEY_DEFENSE, 5, 0, 30, K_SAILING, U_GALLEON, "Galley"}, \
    [U_WAR_GALLEY] = {11, 9, 5, 1, 40, K_NAVIGATION, U_FRIGATE, "War Galley"}, \
    [U_FRIGATE]   = {20, 18, 6, 2, 80, K_METALLURGY, U_IRONCLAD, "Frigate"}, \
    [U_GREAT]     = {0, 0, 4, 0, 0, NO_TECH, U_GREAT, "Great Person"}, \
    [U_GALLEON]   = {0, 18, 6, 0, 55, K_GUNPOWDER, U_TRANSPORT, "Galleon"}, \
    [U_IRONCLAD]  = {32, 30, 6, 2, 115, K_STEAM, U_BATTLESHIP, "Ironclad"}, \
    [U_CARAVAN]   = {0, 0, 2, 0, CARAVAN_COST, K_CURRENCY, U_CARAVAN, "Caravan"}, \
    [U_RIFLEMAN]  = {24, 27, 2, 1, 80, K_RIFLING, U_RIFLEMAN, "Riflemen"}, \
    [U_TANK]      = {38, 28, 5, 1, 120, K_COMBUSTION, U_TANK, "Tanks"}, \
    [U_ARTILLERY] = {36, 10, 2, 2, 110, K_RIFLING, U_ARTILLERY, "Artillery"}, \
    [U_FIGHTER]   = {26, 26, 1, AIR_REACH, 110, K_FLIGHT, U_FIGHTER, "Fighter"}, \
    [U_BOMBER]    = {44, 16, 1, AIR_REACH, 150, K_FLIGHT, U_BOMBER, "Bomber"}, \
    [U_TRANSPORT] = {0, 26, 8, 0, 90, K_COMBUSTION, U_TRANSPORT, "Transport"}, \
    [U_DESTROYER] = {36, 32, 8, 1, 120, K_COMBUSTION, U_DESTROYER, "Destroyer"}, \
    [U_BATTLESHIP] = {54, 46, 6, 2, 190, K_ELECTRICITY, U_BATTLESHIP, "Battleship"}, \
    [U_CARRIER]   = {0, 36, 6, 0, 170, K_FLIGHT, U_CARRIER, "Carrier"} }
// What a unit can become instead, for a person to choose.
#define ALSO_TABLE {[U_WARRIOR] = U_SWORDSMAN, [U_ARCHER] = U_MUSKETEER}
#define GALLEY_ROOM 4               // units it can carry
#define GALLEON_ROOM 6
#define TRANSPORT_ROOM 8

// Planes strike from their city or carrier and come back. They cannot take a city.
#define AIR_REACH 8                 // tiles, there and back, or to another base
#define AIR_SIGHT 2                 // what one sees around where it flies
#define CITY_PLANES 4               // that can wait in one city
#define CARRIER_ROOM 3
#define FIGHTER_GUARDS 4            // tiles around its base where it rises against enemy planes
#define FLAK_REACH 2                // tiles around the center of a city with such guns
#define AIR_SHOT 8                  // most damage to a plane, as SHOT_MAX is to others
#define FLAK_GUNS 40
#define DESTROYER_GUNS 30
#define SHIP_GUNS 16
#define FIELD_GUNS 8                // riflemen and tanks

typedef struct { uint16_t cost; uint8_t tech, upkeep; const char *name, *help; } BuildingInfo;
#ifndef POWER_COST
#define POWER_COST 400
#endif
#ifndef HOSPITAL_COST
#define HOSPITAL_COST 260
#endif
#ifndef EXCHANGE_COST
#define EXCHANGE_COST 450
#endif
#ifndef LAB_COST
#define LAB_COST 500
#endif
#define BUILDING_TABLE { \
    [B_GRANARY]    = {40, K_POTTERY, 1, "Granary", "Keeps half the food"}, \
    [B_TEMPLE]     = {30, K_PHILOSOPHY, 1, "Temple", "+3 trade, room for 6"}, \
    [B_BARRACKS]   = {40, K_BRONZE, 1, "Barracks", "Soldiers fight 25% better"}, \
    [B_WALLS]      = {50, K_MASONRY, 0, "Walls", "Defense, room for 12"}, \
    [B_LIBRARY]    = {55, K_WRITING, 1, "Library", "+50% science"}, \
    [B_MARKET]     = {60, K_CURRENCY, 0, "Market", "+50% gold"}, \
    [B_WORKSHOP]   = {140, K_GUILDS, 1, "Workshop", "+50% production"}, \
    [B_MONUMENT]   = {50, K_LEARNING, 0, "Monument", "Room for 12 more"}, \
    [B_AQUEDUCT]   = {80, K_MATHEMATICS, 1, "Aqueduct", "Needed past 20 people"}, \
    [B_UNIVERSITY] = {300, K_LEARNING, 2, "University", "+75% science"}, \
    [B_BANK]       = {300, K_BANKING, 0, "Bank", "+50% gold"}, \
    [B_LAUNCH]     = {LAUNCH_COST, K_ROCKETRY, 0, "Launch Site", "For a ship. Guard this city!"}, \
    [B_FACTORY]    = {240, K_INDUSTRY, 2, "Factory", "+50% production"}, \
    [B_FLAK]       = {120, K_RADIO, 1, "Flak Guns", "Shoot at planes nearby"}, \
    [B_POWER]      = {POWER_COST, K_ELECTRICITY, 2, "Power Plant", "+50% output (coal, oil)"}, \
    [B_HOSPITAL]   = {HOSPITAL_COST, K_MEDICINE, 1, "Hospital", "Less food to grow, heals units in it"}, \
    [B_EXCHANGE]   = {EXCHANGE_COST, K_ECONOMICS, 0, "Stock Exchange", "+50% gold, after a Bank"}, \
    [B_LAB]        = {LAB_COST, K_COMPUTERS, 2, "Research Lab", "+50% science, after a University"} }

// One of each in the world. They work for whoever holds the city: most in all their cities, two only where they stand.
#define GREAT_WALL_PERCENT 50       // at the center of each city, on top of its own walls
#define HARBOR_TRADE 3              // for each city by the sea
#define GREAT_LIBRARY_PERCENT 25
#define GARDEN_FOOD 2               // for each city
#define BAZAAR_PERCENT 25
#define COLOSSUS_TIMES 2            // trade, in its city only
#define CATHEDRAL_ROOM 24           // people, in its city only
#define THEATER_PERCENT 50
#define HOSPITAL_TIMES 2
#define FOUNDRY_PERCENT 15
#define ARCH_PERCENT 20
#define ARMORY_UNITS 2
#define CANAL_MOVES 2
#define DAM_PERCENT 25
#define FAIR_TIMES 2                // what caravans bring
#define TELESCOPE_PERCENT 25
#define WONDER_TABLE { \
    [W_WALL]       = {160, K_MASONRY, 0, "Great Wall", "+50% defense in all cities"}, \
    [W_LIGHTHOUSE] = {160, K_SAILING, 0, "Great Lighthouse", "+3 trade in seaside cities"}, \
    [W_LIBRARY]    = {220, K_PHILOSOPHY, 0, "Great Library", "+25% science in all cities"}, \
    [W_GARDENS]    = {240, K_MATHEMATICS, 0, "Hanging Gardens", "+2 food in all cities"}, \
    [W_ACADEMY]    = {320, K_CHIVALRY, 0, "War Academy", "New soldiers are veterans"}, \
    [W_BAZAAR]     = {380, K_BANKING, 0, "Grand Bazaar", "+25% gold in all cities"}, \
    [W_COLOSSUS]   = {200, K_CURRENCY, 0, "Great Colossus", "Trade x2 in its city only"}, \
    [W_CATHEDRAL]  = {260, K_FEUDALISM, 0, "Grand Cathedral", "+24 room in its city only"}, \
    [W_THEATER]    = {320, K_LEARNING, 0, "Royal Theater", "+50% renown for great people"}, \
    [W_HOSPITAL]   = {360, K_GUNPOWDER, 0, "Royal Hospital", "Soldiers heal twice as fast"}, \
    [W_FOUNDRY]    = {400, K_METALLURGY, 0, "Great Foundry", "+15% production in cities"}, \
    [W_ARCH]       = {420, K_TACTICS, 0, "Triumphal Arch", "+20% attack for all soldiers"}, \
    [W_HALL]       = {260, K_GUILDS, 0, "Hall of Laws", "Change government at once"}, \
    [W_CHARTER]    = {340, K_BANKING, 0, "Great Charter", "No bad side to your government"}, \
    [W_ARMORY]     = {200, K_IRON, 0, "Royal Armory", "2 more free soldiers per city"}, \
    [W_CANAL]      = {420, K_STEAM, 0, "Grand Canal", "+2 moves for boats"}, \
    [W_DAM]        = {480, K_ELECTRICITY, 0, "Great Dam", "+25% production in cities"}, \
    [W_BROADCAST]  = {500, K_RADIO, 0, "World Broadcast", "Friends stay fond of you"}, \
    [W_EXHIBITION] = {440, K_INDUSTRY, 0, "Great Exhibition", "Caravans bring twice as much"}, \
    [W_TELESCOPE]  = {600, K_COMPUTERS, 0, "Space Telescope", "Ship parts cost 25% less"} }

// Great people: renown each turn is 1 for each temple, monument, library and university.
#define WONDER_RENOWN 3
#ifndef GREAT_FIRST
#define GREAT_FIRST 100             // renown for the first
#endif
#ifndef GREAT_STEP
#define GREAT_STEP 100              // more for each one after
#endif
#define GREAT_BASE 60               // what one can do: this much and a little more each turn of the game
#define GREAT_GROWTH 2
#define GREAT_SCIENCE 2             // times as much when it goes to science

// The real cost is cost x (first + cost x slope / 100) / 100: later ideas take much longer.
#define TECH_FIRST 30
#ifndef TECH_SLOPE
#define TECH_SLOPE 90
#endif
typedef struct { uint16_t cost; uint8_t needs[2]; const char *name; } TechInfo;
#define TECH_TABLE { \
    [K_POTTERY]     = {20, {NO_TECH, NO_TECH}, "Pottery"}, \
    [K_BRONZE]      = {20, {NO_TECH, NO_TECH}, "Bronze"}, \
    [K_ARCHERY]     = {20, {NO_TECH, NO_TECH}, "Archery"}, \
    [K_RIDING]      = {25, {NO_TECH, NO_TECH}, "Riding"}, \
    [K_MASONRY]     = {30, {NO_TECH, NO_TECH}, "Masonry"}, \
    [K_WRITING]     = {40, {K_POTTERY, NO_TECH}, "Writing"}, \
    [K_CURRENCY]    = {60, {K_POTTERY, K_BRONZE}, "Currency"}, \
    [K_IRON]        = {80, {K_BRONZE, NO_TECH}, "Iron"}, \
    [K_PHILOSOPHY]  = {90, {K_WRITING, NO_TECH}, "Philosophy"}, \
    [K_MATHEMATICS] = {100, {K_WRITING, K_MASONRY}, "Mathematics"}, \
    [K_FEUDALISM]   = {150, {K_IRON, K_MASONRY}, "Feudalism"}, \
    [K_GUILDS]      = {170, {K_CURRENCY, K_IRON}, "Guilds"}, \
    [K_CHIVALRY]    = {180, {K_FEUDALISM, K_RIDING}, "Chivalry"}, \
    [K_LEARNING]    = {220, {K_PHILOSOPHY, K_MATHEMATICS}, "Learning"}, \
    [K_BANKING]     = {240, {K_GUILDS, K_PHILOSOPHY}, "Banking"}, \
    [K_GUNPOWDER]   = {320, {K_FEUDALISM, K_LEARNING}, "Gunpowder"}, \
    [K_METALLURGY]  = {380, {K_GUNPOWDER, K_GUILDS}, "Metallurgy"}, \
    [K_TACTICS]     = {420, {K_GUNPOWDER, K_CHIVALRY}, "Tactics"}, \
    [K_INDUSTRY]    = {600, {K_BANKING, K_STEAM}, "Industry"}, \
    [K_SAILING]     = {30, {K_POTTERY, NO_TECH}, "Sailing"}, \
    [K_NAVIGATION]  = {130, {K_SAILING, K_IRON}, "Navigation"}, \
    [K_ENGINEERING] = {160, {K_GUILDS, NO_TECH}, "Engineering"}, \
    [K_AGRICULTURE] = {190, {K_FEUDALISM, NO_TECH}, "Agriculture"}, \
    [K_PRINTING]    = {270, {K_LEARNING, NO_TECH}, "Printing"}, \
    [K_STEAM]       = {450, {K_METALLURGY, K_ENGINEERING}, "Steam"}, \
    [K_RIFLING]     = {480, {K_TACTICS, NO_TECH}, "Rifling"}, \
    [K_COMBUSTION]  = {640, {K_INDUSTRY, K_RIFLING}, "Combustion"}, \
    [K_ELECTRICITY] = {640, {K_INDUSTRY, NO_TECH}, "Electricity"}, \
    [K_FLIGHT]      = {700, {K_COMBUSTION, NO_TECH}, "Flight"}, \
    [K_RADIO]       = {680, {K_ELECTRICITY, NO_TECH}, "Radio"}, \
    [K_MEDICINE]    = {400, {K_PRINTING, K_AGRICULTURE}, "Medicine"}, \
    [K_ECONOMICS]   = {620, {K_INDUSTRY, K_NAVIGATION}, "Economics"}, \
    [K_COMPUTERS]   = {760, {K_RADIO, NO_TECH}, "Computers"}, \
    [K_ROCKETRY]    = {780, {K_FLIGHT, K_RADIO}, "Rocketry"} }

// Houses look different once their people know these.
#define AGES 4
#define AGE_TABLE {K_GUILDS, K_INDUSTRY, K_RADIO}

// For the first of all to learn some of them: a unit, gold, or science toward the next.
typedef enum { PRIZE_NONE, PRIZE_UNIT, PRIZE_GOLD, PRIZE_SCIENCE } PrizeKind;
typedef struct { uint8_t kind, amount; } Prize;         // amount: for a unit, its type
#define PRIZE_TABLE { \
    [K_PHILOSOPHY] = {PRIZE_SCIENCE, 100}, [K_NAVIGATION] = {PRIZE_GOLD, 100}, [K_ENGINEERING] = {PRIZE_UNIT, U_CARAVAN}, \
    [K_CHIVALRY] = {PRIZE_UNIT, U_KNIGHT}, [K_PRINTING] = {PRIZE_UNIT, U_GREAT}, [K_STEAM] = {PRIZE_GOLD, 200} }

extern const UnitInfo UNITS[];

// Each people makes one kind of unit in its own way: better than the common kind in one clear way.
// It is stored as the common kind, so whoever asks for its numbers goes through unit_info.
typedef struct {
    uint8_t type, more;             // more: of what is in no UnitInfo, see OWN_UNIT_TABLE
    UnitInfo info;
    const char *better;
} OwnUnit;
extern const OwnUnit OWN_UNIT[PEOPLES];
#define CONVOY_MORE 80              // percent more gold for each trade
#define HOMESTEAD_MORE 1            // people a new city starts with, on top of the first
#define DIKE_MORE 1                 // turn less for a farm, a mine and the like
#define OWN_UNIT_TABLE { \
    [ASHFOLK]     = {U_HORSEMAN, 0, {8, 5, 6, 1, 30, K_RIDING, U_KNIGHT, "Wolf Riders"}, "Horsemen who go further"}, \
    [TIDEWARDENS] = {U_CARAVAN, CONVOY_MORE, {0, 0, 4, 0, CARAVAN_COST, K_CURRENCY, U_CARAVAN, "Trade Convoy"}, "A faster Caravan that earns more"}, \
    [OAKHOLDERS]  = {U_ARCHER, 0, {6, 7, 2, 2, 24, K_ARCHERY, U_ARCHER, "Longbows"}, "Archers who defend well"}, \
    [STONEKIN]    = {U_CATAPULT, 0, {14, 3, 2, 2, 42, K_MATHEMATICS, U_CANNON, "Stone Hurler"}, "A Catapult that hits harder"}, \
    [SUNFIELDERS] = {U_SETTLER, HOMESTEAD_MORE, {0, 0, SETTLER_MOVES, 0, 30, NO_TECH, U_SETTLER, "Homesteaders"}, "Settlers who found bigger cities"}, \
    [FROSTMERE]   = {U_SPEARMAN, 0, {5, 10, 2, 1, 22, K_BRONZE, U_PIKEMAN, "Ice Guard"}, "Spearmen who defend harder"}, \
    [REEDFOLK]    = {U_WORKER, DIKE_MORE, {0, 0, 2, 0, 20, NO_TECH, U_WORKER, "Dike Builders"}, "Workers who improve land faster"}, \
    [DUSKMARCH]   = {U_KNIGHT, 0, {16, 10, 4, 1, 42, K_CHIVALRY, U_CAVALRY, "Dusk Riders"}, "Knights who cost much less"}, \
    [LAMPWRIGHTS] = {U_MUSKETEER, 0, {23, 20, 2, 1, 60, K_GUNPOWDER, U_RIFLEMAN, "Fire Lances"}, "Musketeers who hit harder"}, \
    [FARSTEPPE]   = {U_SCOUT, 0, {1, 2, 6, 1, 12, NO_TECH, U_SCOUT, "Hawk Riders"}, "Scouts who go much further"}, \
    [BRASSHAVEN]  = {U_CANNON, 0, {28, 6, 2, 2, 78, K_METALLURGY, U_ARTILLERY, "Great Bombard"}, "A Cannon that hits harder"}, \
    [HIGHTERRACE] = {U_PIKEMAN, 0, {8, 14, 2, 1, 30, K_FEUDALISM, U_MUSKETEER, "Hill Guard"}, "Pikemen who cost much less"} }
extern const BuildingInfo BUILDINGS[], WONDERS_OF_THE_WORLD[], SHIP[];

// And one building, in the same way: in the save and for the city it is a common one, so whoever takes the city has that.
typedef struct {
    uint8_t type, more;             // more: percent on top of what the common one does; the Shadow Hall: fights its soldiers count as won
    BuildingInfo info;
    const char *better;
} OwnBuilding;
extern const OwnBuilding OWN_BUILDING[PEOPLES];
#define OWN_BUILDING_TABLE { \
    [ASHFOLK]     = {B_MONUMENT, 0, {50, K_BRONZE, 0, "Trophy Hall", "Room for 12 more"}, "A Monument that comes early"}, \
    [TIDEWARDENS] = {B_MARKET, 25, {60, K_CURRENCY, 0, "Harbor Market", "+75% gold"}, "A Market that earns more"}, \
    [OAKHOLDERS]  = {B_TEMPLE, 25, {30, K_PHILOSOPHY, 1, "Elder Grove", "+3 trade, room for 6, +25% science"}, "A Temple that teaches too"}, \
    [STONEKIN]    = {B_WORKSHOP, 0, {90, K_GUILDS, 1, "Great Forge", "+50% production"}, "A Workshop that costs less"}, \
    [SUNFIELDERS] = {B_GRANARY, 25, {40, K_POTTERY, 1, "Sun Granary", "Keeps 75% of the food"}, "A Granary that keeps more"}, \
    [FROSTMERE]   = {B_WALLS, 50, {50, K_MASONRY, 0, "Frost Keep", "More defense, room for 12"}, "Walls that hold much better"}, \
    [REEDFOLK]    = {B_AQUEDUCT, 0, {40, K_MASONRY, 1, "Water Gardens", "Needed past 20 people"}, "An Aqueduct for half the cost"}, \
    [DUSKMARCH]   = {B_BARRACKS, ELITE_WINS - VETERAN_WINS, {40, K_BRONZE, 1, "Shadow Hall", "Soldiers fight 50% better"}, "Barracks that train the elite"}, \
    [LAMPWRIGHTS] = {B_LIBRARY, 25, {55, K_WRITING, 1, "Star Tower", "+75% science"}, "A Library that teaches more"}, \
    [FARSTEPPE]   = {B_BANK, 0, {200, K_BANKING, 0, "Tribute Hall", "+50% gold"}, "A Bank that costs less"}, \
    [BRASSHAVEN]  = {B_FACTORY, 0, {160, K_INDUSTRY, 2, "Clockworks", "+50% production"}, "A Factory that costs less"}, \
    [HIGHTERRACE] = {B_UNIVERSITY, 0, {200, K_LEARNING, 2, "Hill Academy", "+75% science"}, "A University that costs less"} }
extern const TechInfo TECHNOLOGIES[];

#endif
