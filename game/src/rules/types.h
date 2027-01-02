// The whole game state. No N64 calls anywhere in rules/.
#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>
#include <stdint.h>

#define MAP_SIZE 48                 // the usual size
#define MAP_LARGE 64                // more than this, and long games no longer fit in the save memory
#define MAP_MAX MAP_LARGE           // rows are this far apart in memory, whatever the size
#define MAX_PLAYERS 4
#define WILD MAX_PLAYERS             // whom raiders belong to, see wild.h
#define SEATS (MAX_PLAYERS + 1)
#define MAX_CITIES 48
#define SQUAD_MATES 2                // how many join a unit to make a squad
#define MAX_UNITS 480               // upkeep keeps armies well below this
#define MAX_CHANGES 128
#define MAX_EVENTS 48
#define NO_CITY 0xFF
#define NOBODY 0xFF

typedef enum { T_OCEAN, T_COAST, T_GRASS, T_PLAINS, T_FOREST, T_HILLS, T_MOUNTAIN } Terrain;
typedef enum { WORLD_LAND, WORLD_ISLANDS, WORLD_CONTINENTS, WORLDS } World;      // saved games keep these numbers
// Those from GOOD_LATE on are in the land from the start, but nobody sees them before the idea in GOOD_TECHS.
typedef enum { GOOD_NONE, GOOD_WHEAT, GOOD_HORSES, GOOD_IRON, GOOD_SALTPETER, GOOD_COAL, GOOD_OIL, GOODS, GOOD_LATE = GOOD_SALTPETER } Good;
typedef struct { int8_t x, y; } Point;

typedef enum {
    U_SETTLER, U_WORKER, U_SCOUT, U_WARRIOR, U_ARCHER, U_SPEARMAN, U_HORSEMAN, U_SWORDSMAN,
    U_CATAPULT, U_PIKEMAN, U_KNIGHT, U_MUSKETEER, U_CANNON, U_CAVALRY,
    U_GALLEY, U_WAR_GALLEY, U_FRIGATE, U_GREAT, U_GALLEON, U_IRONCLAD, U_CARAVAN,
    U_RIFLEMAN, U_TANK, U_ARTILLERY,
    U_FIGHTER, U_BOMBER, U_TRANSPORT, U_DESTROYER, U_BATTLESHIP, U_CARRIER, UNIT_TYPES      // see unit_is_soldier and the like
} UnitType;

typedef enum {
    B_GRANARY, B_TEMPLE, B_BARRACKS, B_WALLS, B_LIBRARY, B_MARKET, B_WORKSHOP, B_MONUMENT,
    B_AQUEDUCT, B_UNIVERSITY, B_BANK, B_LAUNCH, B_FACTORY, B_FLAK, B_POWER, B_HOSPITAL, B_EXCHANGE, B_LAB, BUILDING_TYPES
} BuildingType;

typedef enum {
    K_POTTERY, K_BRONZE, K_ARCHERY, K_RIDING, K_MASONRY, K_WRITING, K_CURRENCY, K_IRON,
    K_PHILOSOPHY, K_MATHEMATICS, K_FEUDALISM, K_GUILDS, K_CHIVALRY, K_LEARNING, K_BANKING, K_GUNPOWDER,
    K_METALLURGY, K_TACTICS, K_INDUSTRY, K_SAILING, K_NAVIGATION,
    K_ENGINEERING, K_AGRICULTURE, K_PRINTING, K_STEAM, K_RIFLING, K_COMBUSTION, K_ELECTRICITY,
    K_FLIGHT, K_RADIO, K_MEDICINE, K_ECONOMICS, K_COMPUTERS, K_ROCKETRY, TECHS, NO_TECH = 0xFF
} Tech;

// Only one city in the world can have each of these.
typedef enum {
    W_WALL, W_LIGHTHOUSE, W_LIBRARY, W_GARDENS, W_ACADEMY, W_BAZAAR,
    W_COLOSSUS, W_CATHEDRAL, W_THEATER, W_HOSPITAL, W_FOUNDRY, W_ARCH,
    W_HALL, W_CHARTER, W_ARMORY, W_CANAL, W_DAM, W_BROADCAST, W_EXHIBITION, W_TELESCOPE, WONDERS
} Wonder;
#define WONDERS_ROOM 12             // the first ones; saves have those in one place and the later ones in another
#define LATE_WONDERS 11             // room for them; it can grow, being the last thing in its record

typedef enum { PART_ENGINE, PART_GUIDANCE, PART_LIFE, SHIP_PARTS } ShipPart;

// What a city is making: nothing, a unit, a building, gold, a wonder, or a part of a ship. Saves have these
// numbers, so buildings past the first twelve and wonders past the first eighteen come after everything else.
#define BUILDINGS_ROOM 12
#define ITEM_NONE 0
// Units have the numbers 1 to 31, so there is room for one more kind.
#define ITEM_UNIT(u) (1 + (u))
#define ITEM_BUILDING(b) ((b) < BUILDINGS_ROOM ? 32 + (b) : 64 + (b) - BUILDINGS_ROOM)
#define BUILDING_OF(i) ((i) < 64 ? (i) - 32 : (i) - 64 + BUILDINGS_ROOM)
#define ITEM_IS_UNIT(i) ((i) >= 1 && (i) < 1 + UNIT_TYPES)
#define ITEM_IS_BUILDING(i) (((i) >= 32 && (i) < 32 + BUILDINGS_ROOM) || ((i) >= 64 && (i) < ITEM_COUNT))
#define ITEM_WEALTH (32 + BUILDINGS_ROOM)       // production becomes gold, for as long as wanted
#define WONDER_ITEMS 18
#define ITEM_WONDER(w) ((w) < WONDER_ITEMS ? ITEM_WEALTH + 1 + (w) : 128 + (w) - WONDER_ITEMS)
#define WONDER_OF(i) ((i) < 128 ? (i) - ITEM_WEALTH - 1 : (i) - 128 + WONDER_ITEMS)
#define ITEM_IS_WONDER(i) (((i) > ITEM_WEALTH && (i) <= ITEM_WEALTH + WONDER_ITEMS) || ((i) >= 128 && (i) < 128 + WONDERS - WONDER_ITEMS))
#define ITEM_PART(p) (120 + (p))
#define ITEM_IS_PART(i) ((i) >= 120 && (i) < 120 + SHIP_PARTS)
#define ITEM_COUNT (64 + BUILDING_TYPES - BUILDINGS_ROOM)      // units and buildings: all below this

typedef struct {
    uint8_t terrain : 3, river : 1, road : 1, improved : 1, ruins : 1, worked : 1;
    // Work: turns of digging done here. Sea: boats can go here. A castle is also a fort.
    // The castle has a bit that `work` never needed, so that older saves still open.
    uint8_t density : 2, castle : 1, work : 3, sea : 1, fort : 1;
    uint8_t seen : 4, visible : 4;      // one bit for each player
    uint8_t city;           // whose houses stand here, or else who reaches this land, `worked` or not; or NO_CITY
    uint16_t claimed;       // built: order it was built in; ruins: turn it fell; rail: 1 + the city it was laid for; else 0
    uint8_t good : 2;       // what can be found here, a Good
    uint8_t hut : 1, camp : 1;          // a village with a gift; where raiders come from
    uint8_t post : 1;                   // improved: a trading post, not the farm or mine that the land is good for
    uint8_t late : 2;                   // 1 + a Good from GOOD_LATE on, or 0; see good_seen
    uint8_t rail : 1;                   // always with `road`; see path_rail for whom it is quick
} Tile;

typedef struct {
    Point center, low, high;            // low and high box in the built tiles
    uint16_t population, food_store;
    // Counts share what were two-byte fields with the marker, so that older saves still open.
    uint8_t spot_x, growths, spot_y, tiles;     // spot: where it builds next, see city_spot
    int16_t food, production, trade;    // per turn, after feeding citizens
    int16_t build_store;
    uint16_t buildings;                 // one bit for each of the first BuildingTypes; see city_has
    uint8_t owner, item, damage, links, name;
    uint8_t automatic : 1, bought : 1;
    uint8_t tall : 1, steered : 1;      // tall: builds up, not out, as its owner last picked; steered: its owner moved the marker
    uint16_t late_buildings;            // the same for those past the first 16
    uint8_t offices;                    // trade offices of other peoples, one bit for each; see league.c
    uint8_t spare;
} City;

_Static_assert(ITEM_UNIT(UNIT_TYPES) <= 32, "units and buildings would share numbers");

typedef enum { ORDER_NONE, ORDER_FORTIFY, ORDER_IMPROVE, ORDER_ROAD, ORDER_AUTO, ORDER_SLEEP, ORDER_GOTO, ORDER_ROUTE, ORDER_FORT,
               ORDER_TRADE, ORDER_SUPPLY,          // a caravan on its way to trade, or to help with a wonder
               ORDER_POST, ORDER_RAIL } Order;

// A land unit on a sea tile is aboard the boat there.
// All zeros after `active` is a healthy settler of the first player.
typedef struct {
    Point at;
    uint8_t moves;
    bool active;
    uint8_t type, owner, damage;
    uint8_t rode : 2, order : 6;        // rode: steps along a railroad since the last one that took a move
    uint8_t veteran : 1, acted : 1, automatic : 1;     // automatic: a worker or scout that runs itself
    uint8_t strode : 1;                 // the last step along a road or river was free, so the next one is not
    uint8_t wins : 4;                   // fights won; veteran: trained in a barracks, which counts as VETERAN_WINS of them
    Point goal;                         // for ORDER_GOTO and ORDER_ROUTE; for a caravan, the center of the city it goes to
    uint8_t home;                       // 1 + the city a caravan comes from, or 0
    uint8_t squad;                      // three that joined and fight as one, see unit_join
} Unit;

typedef enum { RANK_RECRUIT, RANK_VETERAN, RANK_ELITE, RANKS } Rank;
typedef enum { ASHFOLK, TIDEWARDENS, OAKHOLDERS, STONEKIN, SUNFIELDERS, FROSTMERE, REEDFOLK, DUSKMARCH,
               LAMPWRIGHTS, FARSTEPPE, BRASSHAVEN, HIGHTERRACE, PEOPLES, ANYONE = 0xFF } People;
typedef enum { GOV_CHIEFDOM, GOV_MONARCHY, GOV_REPUBLIC, GOV_COUNCIL, GOV_DEMOCRACY, GOV_COMMUNISM, GOV_FASCISM, GOVERNMENTS } Government;
typedef enum { UNMET, PEACE, WAR } Relation;
typedef enum { FOCUS_BALANCED, FOCUS_GOLD, FOCUS_SCIENCE } Focus_Kind;
typedef enum { STANCE_EXPAND, STANCE_BUILD, STANCE_PREPARE, STANCE_ATTACK, STANCE_DEFEND } Stance;
typedef enum { WAY_NONE, WAY_LAND, WAY_CONQUEST, WAY_SPACE, WAY_LEAGUE, WAYS } WinWay;        // the win a rival is after; see aim.h

// From the kindest to the worst. New ones cannot be added: there are three bits.
typedef enum { DEED_NONE, DEED_GIFT, DEED_HELP, DEED_CROWD, DEED_REFUSED, DEED_WAR, DEED_CITY, DEED_LEFT } Deed;
#define DEED_TURNS 8

typedef struct {
    uint8_t alive, human, nature, focus;        // nature: which temperament a rival has
    int16_t gold, science;
    int16_t gold_rate, science_rate;            // what a turn brings
    uint32_t techs;                             // one bit for each of the first 32; see tech_known
    uint8_t researching;
    uint8_t relation[MAX_PLAYERS], since[MAX_PLAYERS];      // since: turns, stops at 255
    uint8_t patience;                           // turns before a refused rival asks for peace again
    uint8_t offers;                             // to these players, as bits: peace, or in peace an alliance. Upper half: gold demanded
    uint16_t land, score;
    // What a rival is planning.
    uint8_t stance, target_city, marching;
    Point rally;
    uint8_t people;                             // 1 + which one, or 0 in games from before they could be chosen
    uint8_t moved;                              // a person who has ended this turn
    uint8_t goods;                              // those it holds, as bits; see player_holds
    uint8_t greats;                             // great people born so far
    uint16_t renown;                            // toward the next
    uint8_t government, becoming, changing;     // becoming: the next one, after `changing` more turns
    uint8_t by_hand;                            // a person who goes to the next city or unit with R; else it comes by itself
    uint8_t wary;                               // a rival that has seen soldiers of these players gather near its cities, as bits. Upper half: its allies
    uint8_t hide_work;                          // a person who does not want to see on the map what each city makes
    uint8_t warmth[MAX_PLAYERS / 2];            // what others did for it or to it, four bits each; see ties.c
    uint32_t late_techs;                        // those past the first 32
    uint8_t ship, flight;                       // parts that are ready, as bits; 1 + turns until it arrives, or 0. See space.c
    uint8_t league;                             // turns it has led the Trade League
    // In this order the plan is where a whole byte had it, on the N64.
    uint8_t holds : 4, aim : 4;                 // turns it has held the land that wins; a WinWay
    struct { uint8_t what : 3, when : 5; } deed[MAX_PLAYERS];      // what it remembers of others for good: a Deed; its turn / DEED_TURNS
} Player_State;

typedef enum { CHANGE_BUILD, CHANGE_SHRINK, CHANGE_ROAD, CHANGE_FARM, CHANGE_RAIL } ChangeKind;
typedef struct { ChangeKind kind; Point at; uint8_t city; } Change;

typedef enum {
    EVENT_FIGHT, EVENT_SHOT, EVENT_CAPTURE, EVENT_BUILT, EVENT_TECH, EVENT_WAR, EVENT_PEACE,
    EVENT_MET, EVENT_DESTROYED, EVENT_FULL, EVENT_BROKE, EVENT_FOUNDED, EVENT_SEIZED, EVENT_COVERED,
    EVENT_BEATEN,                   // someone else finished the wonder first: what = the item, foe = the city that was at it
    EVENT_GREAT,                    // someone was born: what = the city
    EVENT_VILLAGE,                  // what = a Gift, extra = how much
    EVENT_CAMP,                     // cleared: extra = gold
    EVENT_SACKED,                   // by raiders: what = the city, extra = gold
    EVENT_GOVERNMENT,               // a new one begins: what = a Government
    EVENT_WARY,                     // who = a rival, other = the person whose soldiers are near its cities
    EVENT_RANK,                     // a person's unit got better at fighting: what = its type, extra = its Rank
    EVENT_CARAVAN,                  // it arrived: what = the city, extra = gold, or production with foe = the wonder's item (else NOBODY)
    EVENT_ALLIED, EVENT_ALLY_LEFT,  // who = the one who left
    EVENT_FIRST,                    // the first of all to learn something with a prize: what = the technology
    EVENT_FEW,                      // settlers are ready, but too few people live there: what = the city
    EVENT_SHOT_DOWN,              // a plane is lost: who = whose guns, other = its owner, what = its type, foe = the unit that did it, or NOBODY
    EVENT_LAUNCH,                   // someone's ship leaves
    EVENT_SHIP_LOST,                // someone's launch site was taken: extra = 1 if the ship was on its way
    EVENT_OFFICE,                   // someone's trade office opens: other = whose city, what = the city
    EVENT_LEAGUE,                   // someone leads the Trade League for the first time
    EVENT_SHUT_OUT,                 // a unit had to leave closed land: who = whose land, other = its owner, what = its type
    EVENT_PRESENT                   // a rival gives someone gold: other = to whom, extra = how much, in tens
} EventKind;
// War: extra = 1 if it only stands by its ally, what = a WarCause.
// Fights: who = attacker, other = defender, what = attacking unit type, extra = 1 if it won,
// foe = defending unit type, or NOBODY for a militia.
// Out of money: what = the unit let go, or with extra = 1 the building sold, in city foe.
typedef struct { uint8_t kind, who, other, what, extra, foe; Point from, at; } Event;

// Why a rival declares war: what weighed most.
typedef enum { CAUSE_NONE, CAUSE_BORDER, CAUSE_ROOM, CAUSE_GRUDGE, CAUSE_WEAK, CAUSE_FEAR, CAUSE_CAPITALS, CAUSE_PAID, CAUSES } WarCause;

typedef enum { WIN_NONE, WIN_DOMINION, WIN_CONQUEST, WIN_EXHIBITION, WIN_SCORE, WIN_SPACE, WIN_LEAGUE } WinKind;

// How a player did at one moment, and what happened between two of them; see history.h. Both are saved.
#define HISTORY_EVERY 10            // turns
#define HISTORY_MOMENTS 20          // up to the last turn
#define HISTORY_NOTES 160
typedef struct { uint16_t people, science, strength; uint8_t land, cities, soldiers, techs; } Moment;      // land: in half percents
typedef enum {
    NOTE_NONE,
    NOTE_WAR,                       // what = a WarCause
    NOTE_PEACE,
    NOTE_CITY,                      // taken: what = the city
    NOTE_FOUNDED,                   // what = the city
    NOTE_BEATEN, NOTE_SEIZED,       // what = how many units of the other's in this war
    NOTE_GONE
} NoteKind;
typedef struct { uint8_t turn, kind, pair, what; } Note;    // pair: who did it, and to whom
#define NOTE_WHO(n) ((n)->pair >> 4)
#define NOTE_OTHER(n) ((n)->pair & 15)

typedef struct {
    uint32_t seed, rng;
    uint16_t turn, claims, land;        // land: tiles anyone could build on
    uint8_t player_count, city_count, world, difficulty;       // world: version 2 saves kept unit_count here
    uint8_t winner, win_kind, change_count, event_count;
    uint16_t unit_count;
    uint8_t wonders[WONDERS_ROOM];      // 1 + the city that has it, or 0
    uint8_t size;                       // tiles across, or 0 for the usual
    uint8_t late_wonders[LATE_WONDERS]; // the same for those past WONDERS_ROOM; see wonder_city
    Player_State players[SEATS];
    Tile tiles[MAP_MAX][MAP_MAX];       // [y][x], as far as map_size
    City cities[MAX_CITIES];
    Unit units[MAX_UNITS];
    Moment moments[HISTORY_MOMENTS][MAX_PLAYERS];
    Note notes[HISTORY_NOTES];          // in order; the first without a kind ends them
    // Not saved.
    uint8_t now;                        // the person at the controller; the screens show what they know
    // What the last turn did, in order.
    Change changes[MAX_CHANGES];
    Event events[MAX_EVENTS];
} Game;

#endif
