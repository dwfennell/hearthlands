// Every number that shapes how rivals judge things, in one place. Rules of the game are in rules.h, and the
// mistakes of easier rivals in ai_slips.c.
//
// Before adding one, see whether it can follow from the map or from the game, as WAR_REACH does, and whether rivals
// play any worse without it. Some here do not help them win, but make them behave like people: spears against riders,
// or going home when there are too many.
#pragma once

// --- Cities: what they make, and what gold is spent on ---

// What a city makes next: the highest wins, less one for each turn that it takes. A building is worth what it
// pays back, up to QUICKLY.
#define WANT_GUARD_NOW 140          // nobody holds it, and an enemy is near
#define WANT_GUARD_DANGER 105       // an enemy is near, and there are fewer than three
#define WANT_GUARD_WORRY 92         // strangers gather beside it
#define WANT_BOAT 88
#define WANT_FIRST_WORKER 86
#define WANT_FIRST_BOAT 84
#define WANT_WARSHIP 80             // and two more for each better kind
#define WANT_SETTLER 78
#define WANT_WORKER 78
#define WANT_GUARD 70               // nobody holds it
#define WANT_SCOUT 45
#define WANT_GUARD_POOR 20          // nobody holds it, and there is no gold to pay them
// Soldiers for the army: less for each that it has.
#define WANT_ARMY_DEFEND 84
#define WANT_ARMY_WAR 74
#define WANT_ARMY_SOON 66
#define WANT_ARMY_PEACE 34

#define OWN_WORTH 24                // more for the building that only its people know how to make
#define WIDE_ENOUGH 17              // tiles before a rival's city is told to build up
#define WIDE_BUILDERS 11            // sooner for the builders
#define RAID_ARMY 11                // wish for soldiers in peace, until RAID_UNTIL
#define RIDERS 14                   // more for quick soldiers, to the fierce
#define GROW_WORTH 15               // more for all that makes room for people
#define WAIT_ARMY 6                 // how much more it wants soldiers in peace
#define SETTLERS 4                  // under way at once, at the least, where there is land for them
#define HOLD_WALLS 20
#define GUNS 45                     // percent of its soldiers that shoot
#define GUNS_BUILDS 35              // the builders would rather build than lay siege
#define GUNS_RAIDS 20               // and the raiders would rather ride
#define GUNS_OWN 10                 // more for those whose own engines are better than any others
#define GUNS_SHIFT 12               // more against a city that is held well, or fewer for one that is nearly open
#define KEEP_UP 158                 // how much more it wants soldiers when a neighbor has many more
#define FEW_SEEN 60                 // strength in sight that counts for half: one rider changes little
#define CATCH_GUNS 10               // how much more quick soldiers are worth when all it sees are guns in the open
#define RIDERS_MANY 25              // percent of what it sees that rides, before one in four of an army takes spears
#define HARD_CITY 180               // the target's defense, in percent of what its best soldier attacks with
#define SOFT_CITY 80
#define SHIP_WORTH 151              // more than anything but a guard for a city in danger
#define PERSON 60                   // what one more citizen brings
#define MAKES 20                    // what each production is worth: that much gold buys it
#define LEARNS_BASE 16              // science is worth this and how much a people cares for it,
#define LEARNS_PART 14              // in so many parts of a gold
#define GROWS_AHEAD 16              // turns ahead that it looks at how a city grows
#define QUICKLY 76                  // for what pays for itself at once; one less for each turn that it takes
#define WONDER_WORTH 72             // against the scores in ai_pick_item
#define FLEET_LEAST 2               // for a war, and enough for all soldiers who may leave
#define FLEET_MOST 4                // and one more for each two cities
#define ESCORTS 3                   // warships for each boat that carries others, and one more: they clear the sea and the shore
#define CARAVAN_HELP 41             // against the scores in ai_pick_item, when there is a wonder to help with
#define CARAVAN_TRADE 2             // for each ten gold it would bring
#define OFFICE_SCORE 144            // while it still needs offices for the Trade League
#define FLEET_URGE 7                // how much more it wants them for each enemy boat in sight, up to four
#define LEAST_WORTH 12              // below this, a city saves up instead
#define TEAMS_MOST 16               // of workers: one to help in each city, one more,
#define CHORES 6                    // and one for each so many tiles that are worth improving
#define IDLE_GOLD 127               // with this much and nothing left to build, a city makes soldiers
#define PLANE_CITIES 2              // cities for each plane, and one more
#define PLANE_WORTH 120
#define CARRIER_LEAST 2             // planes, before a carrier is worth it
#define CARRIERS_MOST 2
#define CARRIER_WORTH 94
#define HURRY 70                    // against the worth of a building
#define PAY_AHEAD 10                // turns that it keeps gold for when it loses some each turn
#define HURRY_DANGER 200

// --- War, peace and friendship ---

#define LEAGUE_ALARM 40             // more to fight whoever leads the Trade League
#define RAID_WISH 48
#define TRADE_PEACE 30
#define SPREAD_WISH 15
#define HOLD_PEACE 10
#define GRUDGE 50
#define GROW_PEACE 10
#define WAIT_PEACE 20
#define PRIME_WISH 25               // while its own soldiers are better than those of others
#define PREY_AT 150                 // percent of the other's strength
#define PREY_WISH 35
#define BORDER_TILES 8              // cities this close share a border
#define TOO_CLOSE 50                // to winning, for anyone to sell them peace or stay their friend
#define LAND_ALARM_FROM 85          // percent of what it takes
#define AMBITION 40
// How far it goes for a war, in tiles: further for the greedy, and over the sea.
#define WAR_REACH (map_size * 3 / 8)
#define GREED_REACH (map_size * 5 / 8)
#define SEA_REACH (map_size * 3 / 4)
#define RICH_FROM 250
#define FEELING_WISH 10             // how much less it wants a war for each step of its feelings
#define RESTLESS_FROM 15            // turns of peace with everyone, after which it wants war more each turn with those it does not like
#define RESTLESS_MOST 30
#define SEA_TEMPER 60               // percent of a people's temper that shows in wars over the sea
#define BORDER_WISH 5               // for each city of theirs at the border
#define BORDER_MOST 5
#define ROOM_WISH 20                // once there is nowhere left to settle
#define VAIN 30
#define MAKE_UP 60                  // how much readier for peace while someone else builds a ship
#define SEA_TIRED 75                // percent, where 200 is as on land
#define KEEP_SHUT 100               // no peace with someone it would let win
#define PEACE_KEEPS 50              // gold that it does not spend on a peace
#define HELP_KEEPS 100              // nor on help in a war
#define PRICE_LEAST 30
#define PRICE_FRESH 5               // how much more it lacks for each turn before PEACE_SOONEST
#define PRICE_TURNS 40              // the price of the first turn doubles in this many
#define PRICE_MOST 9990
#define JOIN_WISH 10                // how much it must want the war itself; alone it takes 60
#define JOIN_READY 110              // percent of the enemy's strength that both friends need together
#define EASY 20                     // most that adds to the wish for war, or takes from it
#define EASY_AT 4
#define SEA_READY 90
#define KEEP_UP_FROM 95             // percent of the neighbor's strength
#define STOP_READY 60               // percent of the builder's strength that is enough
#define STRONG_ENOUGH 25            // percent stronger than usual, to attack someone who said no
#define ASK_WISH 45                 // it takes less than a war does
#define ASK_READY 100               // percent of their strength

// --- Plans: targets, armies and governments ---

#define RAID_NEED 51
#define OVERRUN 15                  // times a city's defense near it, and the army stays home
#define CAPITAL_PRIZE 17            // how much more a capital is worth attacking
#define AT_IT 20                    // how much more a city is worth attacking for an army that stands before it, and could take it
#define FRONT_REACH 9
#define FIGHT_WORTH 1               // for each soldier and percent
#define WAR_WORTH 2                 // and more in a war
#define MAKE_WORTH 14               // tenths of a gold for each production
#define LEARN_WORTH 40              // tenths of a gold for each science, as it lasts
#define LEARN_LEFT 8                // technologies still to learn: with fewer, science is worth less
#define FAVOR 10                    // percent of all it makes and earns
#define FAVOR_LATE 20
#define CHANGE_TURNS 25             // to earn back what the unrest costs
#define MARCH_WITH 150              // percent of a city's defense that it gathers before it goes
#define FRONT_ENOUGH 62
#define FIELD_REACH 4               // tiles around the target where its soldiers count
#define QUIET 8                     // tiles without a stranger's city

// --- Workers and forts ---

#define FORT_REACH 12               // a city with strangers this near gets one
#define FORT_LAND 4                 // and it stands no further away than this
#define WORTH_MAKE 5
#define WORTH_TRADE 4
#define WORTH_TASTE 2               // more for what a people is known for: farms, mines or trading posts
#define WORTH_GROWTH 180            // for food, shared over what the city needs to grow: a small one grows soonest
#define WORTH_FOOD_HUNGRY 8         // at the least
#define WORTH_FOOD_FULL 1           // unless it is as big as it may be
#define WORK_FAR 3                  // what each tile of walking takes off
#define WORK_AROUND 9               // the most that is added for more to do beside it
#define WORK_REACH 40               // moves that it would walk
#define WORK_TRIES 3                // places it looks for a way to, before it gives up for this turn

// --- Boats ---

#define LANDING_RANGE 8             // moves from the target when going ashore
#define BOATLOAD 3                  // soldiers worth a crossing, once the first wave has gone
#define COVER_WORTH 8               // percent of cover that make up for half a move
#define SCOUT_LOOK 4                // moves further to look each time
#define SCOUT_ALSO (2 * PATH_MOVE)  // places this much further may still be nearer by the way back
#define CARRIER_STANDS 6            // tiles from the town that its planes strike
#define STAND_OFF 2                 // moves that warships stay away from the landing, which is for the others
#define RAID_FAR 56
#define RAID_SPOTS 4                // places to shoot from that it looks at, for each town

// --- Settlers and soldiers, one at a time ---

#define SITE_REACH 32               // moves that settlers would walk
#define SITE_FAR 25                 // what each move of walking takes off a site, which is worth up to 254
#define SITE_LOOK 5                 // and how many further they look each time
#define SEARCHERS 6                 // most soldiers of one player that look for an enemy
#define FRONT_WAIT 3
#define MATES_REACH 4               // tiles an idle soldier walks to form a squad
#define RAID_LOOK 5                 // tiles from its middle
#define DOORS_REACH 8               // moves

// --- Battles that several fight together ---

#define BATTLE_REACH 5              // moves from which someone may still join in
#define PLACES 12                   // most battles in one turn
#define TAKE_PRIZE 90               // for taking a city, and
#define TRIES 1200                  // attacks worked out in one turn, and then everybody fights as they like

// --- Playing a siege through in its head ---

#define OURS 16                     // most soldiers that are followed on each side, the soonest first
#define THEIRS 10
#define FIELD 6                     // tiles from which others come to help a city
#define WHOLE (HEALTH * 10)         // wounds are counted in tenths
#define TIRED 50                    // with this many, a soldier goes home
#define TOWN_MENDS 20
#define SOLDIER_MENDS 30

// --- What makes it uneasy ---

#define WARY_REACH 6                // tiles from a city where soldiers of others make it uneasy
#define WARY_LEAST 16               // and how much attack strength that takes

// --- What it learns ---

#define OWN_PULL 45                 // more for what its own unit takes
#define PRIZE_PULL 45               // more for being the first

// --- Shared by several parts ---

#define SITE_ROWS 6                 // rows of city sites weighed in one step
#define SITE_SPACING (map_size / 8) // rivals leave their cities room to spread: a larger map has no room for more cities, only for larger ones
#define TIGHT_SPACING (map_size / 12)   // what settlers make do with when nothing roomier is left
#define CITIES_LEFT 8               // of the MAX_CITIES that the game can hold, those that rivals leave for people to found
#define SHIP_ALARM 107              // how much more a rival wants to fight whoever has a launch site, or is about to win by land
#define UNIT_STEPS 8                // most actions for one unit in one turn
#define NEAR 4                      // tiles that count as gathered
#define RAID_UNTIL 110              // the turn to which raiders raid
#define MARCH_LONG 12               // turns on the way before it looks for another target
#define FIRST_WAVE 2                // times the target's defense: an army fit to take it from the sea
#define FINDS 256                   // most villages, camps or forts to keep in mind
#define CHARGE_NERVE 135            // added to its nerve when the army storms a city
#define PLANE_HURT 6                // worse than this, a plane stays home until it is mended
#define AHEAD 8                     // turns that it plays through
#define NERVE 45                    // how readily it risks a soldier: this and twice how warlike it is,
#define NERVE_MORE 60               // out of this much more

// --- Steps ---

#define SEA_PLANS 6
#define PATH_PIECE 600              // tiles of a search in one step
