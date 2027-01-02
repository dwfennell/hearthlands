// Scripted input for checking the game in an emulator without a controller.
// Built only by "make AUTOPLAY=1", which produces game-auto.z64.
#ifndef AUTOPLAY_H
#define AUTOPLAY_H

#include "rules/rules.h"
#include <libdragon.h>
#include "rules/city.h"
#include "rules/game.h"
#include "rules/league.h"
#include "rules/map.h"
#include "rules/units.h"
#include "rules/wild.h"
#include "rules/players.h"
#include "rules/space.h"
#include "rules/ties.h"
#include "view/player.h"
#include "view/timing.h"

// "make AUTOPLAY=1 ISLANDS=1" plays on islands instead, and CONTINENTS=1 on continents.
#ifdef AUTO_ISLANDS
#define AUTO_WORLD WORLD_ISLANDS
#define AUTO_MAP 3
#elif defined(AUTO_CONTINENTS)
#define AUTO_WORLD WORLD_CONTINENTS
#define AUTO_MAP 3
#else
#define AUTO_WORLD WORLD_LAND
#ifdef AUTO_SIGHTS
#define AUTO_MAP 149             // a map with all there is to see
#else
#define AUTO_MAP 74             // a map where our side does well, for pictures
#endif
#endif

// "LARGE=1" plays on a large map.
#ifdef AUTO_LARGE
#define AUTO_SIZE MAP_LARGE
#else
#define AUTO_SIZE 0
#endif

typedef enum { SIGHT_NONE, SIGHT_VILLAGE, SIGHT_CAMP, SIGHT_RAIDER, SIGHT_GOOD, SIGHT_LATE_GOOD, SIGHT_ROAD, SIGHT_POST, SIGHT_TIES, SIGHT_CROWD, SIGHT_FORT, SIGHT_LAWS, SIGHT_GALLEON, SIGHT_IRONCLAD, SIGHT_WONDER, SIGHT_GREAT, SIGHT_CARAVAN, SIGHT_HOME, SIGHT_RAIL, SIGHT_SQUAD, SIGHT_AIR, SIGHT_FLEET, SIGHT_SHIP, SIGHT_LAUNCH, SIGHT_LEAGUE, SIGHT_STANDINGS, SIGHT_ENDING } Sight;

typedef struct {
    float at;               // seconds since power-on, or with SIGHTS since the last step
    const char *label;
    Point dir, pan, pad;    // held until the next step
    bool a, b, r, l, z, start;
    bool mash;              // Start every frame until the next step, hurrying
    bool shot;              // write this frame to the log as a picture
    int robot;              // 1: a rival plays our side too; -1: stop that
    bool worker;            // everyone but one worker is told to hold
    int turn;               // with SIGHTS: do not go on before this turn,
    uint8_t await;          // nor before this Sight can be seen
    uint8_t find;           // a Sight to look at
} AutoStep;

// "make AUTOPLAY=1 PEOPLE=2" shows two people taking turns instead.
#ifdef AUTO_PEOPLE
static const AutoStep AUTO_STEPS[] = {
    {12, "title", .shot = true},
    {15, "down", .dir = {0, 1}},
    {15.1f, "stop"},
    {15.5f, "two", .a = true},
    {16.5f, "friends", .shot = true},
    {17.5f, "begin", .start = true},
    {18.5f, "pass", .shot = true},
    {20.5f, "ready", .a = true},
    {21, "wait"},
    {22, "first", .shot = true},
    {24, "orders", .a = true},
    {24.5f, "found", .a = true},
    {25, "close", .b = true},
    {25.5f, "end", .start = true},
    {26.5f, "pass-2", .shot = true},
    {28.5f, "not-start", .start = true},        // must not skip the pass screen
    {29, "ready", .a = true},
    {30.5f, "second", .shot = true},
    {32.5f, "orders", .a = true},
    {33, "found", .a = true},
    {33.5f, "close", .b = true},
    {34, "end", .start = true},
    {38, "pass-3", .shot = true},
    {40, "ready", .a = true},
    {43, "round-2", .shot = true},
    {45, "done"},
};
#elif defined(AUTO_SIGHTS)
// "make AUTOPLAY=1 SIGHTS=1" plays on and stops to look at things.
#define REST(t, what, name) {0.2f, name, .turn = t, .await = what, .robot = -1}, {0.8f, "close", .b = true}, {0.3f, "close", .b = true}, {0.3f, "close", .b = true}
#define LOOK(what, name) {0.3f, "look", .find = what}, {1.2f, name, .shot = true}, {1.5f, "looked"}
#define RIGHT {0.2f, "right", .dir = {1, 0}}, {0.08f, "stop"}
#define DOWN {0.2f, "down", .dir = {0, 1}}, {0.08f, "stop"}
// With "MENUS=1", talks to the first two rivals on the way, and hears what they say.
#ifdef AUTO_MENUS
#define TO_RIVALS {0.5f, "menu", .l = true}, {0.4f, "still"}, RIGHT, {0.3f, "still"}, RIGHT, {0.3f, "still"}, RIGHT, {0.4f, "still"}
#define TALKS {0.3f, "talk", .a = true}, {0.8f, "talk-1", .shot = true}, {0.4f, "say", .a = true}, {0.8f, "answer-1", .shot = true}, {0.4f, "close", .b = true}, {0.4f, "close", .b = true}, {0.4f, "close", .b = true}, \
    TO_RIVALS, DOWN, {0.6f, "rival-list-2", .shot = true}, {0.4f, "talk", .a = true}, {0.8f, "talk-2", .shot = true}, {0.4f, "say", .a = true}, {0.8f, "answer-2", .shot = true}, {0.4f, "close", .b = true}, {0.4f, "close", .b = true}, {0.4f, "close", .b = true}, \
    TO_RIVALS, DOWN, DOWN, {0.4f, "talk", .a = true}, {0.8f, "talk-3", .shot = true}, {0.4f, "say", .a = true}, {0.8f, "answer-3", .shot = true}, {0.4f, "close", .b = true}, {0.4f, "close", .b = true}, {0.4f, "close", .b = true}, \
    TO_RIVALS, DOWN, {0.4f, "talk", .a = true}, {0.8f, "talk-4", .shot = true}, {0.4f, "close", .b = true}, {0.4f, "still"},
#else
#define TALKS
#endif
// Through every page of the menu, from the first.
#define PAGES RIGHT, {0.6f, "world", .shot = true}, {0.4f, "over", .z = true}, {0.6f, "history", .shot = true}, {0.4f, "still"}, DOWN, {0.6f, "history-people", .shot = true}, {0.4f, "back", .z = true}, {0.4f, "still"}, RIGHT, {0.6f, "city-list", .shot = true}, {0.4f, "still"}, RIGHT, {0.6f, "rival-list", .shot = true}, {0.4f, "still"}, TALKS \
    RIGHT, {0.6f, "wonder-list", .shot = true}, {0.4f, "still"}, RIGHT, {0.6f, "rule", .shot = true}, {0.4f, "still"}, RIGHT, {0.6f, "help", .shot = true}, {0.4f, "still"}, \
    DOWN, {0.6f, "help-winning", .shot = true}, {0.4f, "still"}, DOWN, DOWN, DOWN, {0.6f, "help-land", .shot = true}, {0.4f, "still"}, \
    DOWN, DOWN, DOWN, DOWN, DOWN, {0.6f, "help-buttons", .shot = true}
// A city may have asked for orders by now, and START does nothing in there.
#define PLAY {0.3f, "close", .b = true}, {0.2f, "play", .robot = 1, .mash = true}
static const AutoStep AUTO_STEPS[] = {
    {12, "title", .shot = true},
    {3, "choose"}, DOWN, DOWN, DOWN, {0.6f, "setup", .shot = true},
    {2, "begin", .start = true},
    {1.5f, "robot", .robot = 1, .mash = true},
#ifdef AUTO_MENUS                       // "MENUS=1" as well: only the menu
    REST(75, 0, "menus"), {0.3f, "standings", .find = SIGHT_STANDINGS}, {0.8f, "standings", .shot = true}, {0.4f, "go-on", .a = true}, {0.3f, "ties", .find = SIGHT_TIES}, {0.8f, "demand", .shot = true}, {0.4f, "refuse", .b = true}, {0.6f, "close", .b = true}, {0.4f, "close", .b = true}, {0.4f, "close", .b = true}, {0.5f, "menu", .l = true}, {0.6f, "game-menu", .shot = true}, {1, "still"}, PAGES,
    {1.2f, "back", .b = true}, {0.4f, "back", .b = true}, {0.4f, "back", .b = true}, {0.4f, "back", .b = true}, {0.5f, "crowd", .find = SIGHT_CROWD}, {0.5f, "orders", .a = true}, {0.6f, "too-close", .shot = true}, {0.5f, "back", .b = true},
    {0.4f, "air", .find = SIGHT_AIR}, {1, "air-aim", .shot = true}, {1, "strike", .a = true}, {0.35f, "air-strike", .shot = true}, {2, "still"},
    {0.4f, "fleet", .find = SIGHT_FLEET}, {1, "air-fleet", .shot = true}, {0.5f, "orders", .a = true}, {0.6f, "air-orders", .shot = true}, {0.5f, "back", .b = true}, {0.4f, "back", .b = true},
    {0.5f, "menu", .l = true}, {0.5f, "tree", .a = true}, {0.8f, "air-tree", .shot = true}, {0.4f, "back", .b = true}, {0.4f, "back", .b = true}, {0.4f, "back", .b = true},
    {0.5f, "menu", .l = true}, {0.4f, "still"}, RIGHT, {0.4f, "still"}, RIGHT, {0.5f, "city", .a = true}, {0.5f, "still"}, DOWN, DOWN, DOWN, DOWN, DOWN, DOWN, DOWN, DOWN, {0.6f, "city-modern", .shot = true}, {0.4f, "still"}, RIGHT, {0.6f, "city-modern-built", .shot = true}, {0.5f, "back", .b = true}, {0.4f, "back", .b = true}, {0.4f, "back", .b = true}, {0.4f, "back", .b = true},
    {0.4f, "ship", .find = SIGHT_SHIP}, {1, "ship-parts", .shot = true}, {0.5f, "menu", .l = true}, {0.4f, "still"}, RIGHT, {0.4f, "still"}, RIGHT, {0.4f, "still"}, RIGHT, {0.6f, "ship-rivals", .shot = true}, {0.5f, "back", .b = true}, {0.4f, "back", .b = true},
    {0.4f, "launch", .find = SIGHT_LAUNCH}, {1, "ship-away", .shot = true},
    {0.4f, "league", .find = SIGHT_LEAGUE}, {1, "league-news", .shot = true}, {0.5f, "orders", .a = true}, {0.6f, "league-trade", .shot = true}, {0.5f, "back", .b = true}, {0.4f, "back", .b = true},
    {0.5f, "menu", .l = true}, {0.4f, "still"}, RIGHT, {0.4f, "still"}, RIGHT, {0.4f, "still"}, RIGHT, {0.6f, "league-rivals", .shot = true},
    {0.4f, "still"}, RIGHT, {0.4f, "still"}, RIGHT, {0.4f, "government", .a = true}, DOWN, DOWN, DOWN, DOWN, {0.6f, "government-democracy", .shot = true},
    {0.5f, "back", .b = true}, {0.4f, "back", .b = true}, {0.4f, "back", .b = true},
    {0.5f, "ending", .find = SIGHT_ENDING}, {0.8f, "ending", .shot = true}, {0.5f, "over", .z = true}, {0.4f, "still"}, DOWN, {0.6f, "history-science", .shot = true}, {0.4f, "still"}, DOWN, {0.6f, "history-soldiers", .shot = true}, {0.5f, "done"},
#else
    REST(1, SIGHT_VILLAGE, "early"), LOOK(SIGHT_VILLAGE, "village"), PLAY,
    REST(5, SIGHT_CAMP, "camps"), LOOK(SIGHT_CAMP, "camp"), PLAY,
    REST(40, SIGHT_RAIDER, "raids"), LOOK(SIGHT_ROAD, "road"), LOOK(SIGHT_RAIDER, "raider"), LOOK(SIGHT_GOOD, "good"), LOOK(SIGHT_POST, "post"),
    {0.3f, "closer", .pad = {0, -1}}, {1, "post-close", .shot = true}, {0.3f, "further", .pad = {0, 1}}, PLAY,
    REST(45, SIGHT_GREAT, "born"), LOOK(SIGHT_GREAT, "great"), {0.3f, "orders", .a = true}, {0.6f, "great-orders", .shot = true}, {1, "back", .b = true}, PLAY,
    REST(66, SIGHT_CARAVAN, "trade"), LOOK(SIGHT_CARAVAN, "caravan"), {0.3f, "orders", .a = true}, {0.6f, "caravan-orders", .shot = true}, {1, "back", .b = true}, PLAY,
    REST(80, SIGHT_WONDER, "late"), LOOK(SIGHT_WONDER, "wonder"), LOOK(SIGHT_LAWS, "laws"),
    {0.5f, "menu", .l = true}, DOWN, DOWN, {0.4f, "government", .a = true}, DOWN, DOWN, {0.6f, "governments", .shot = true},
    {1.2f, "back", .b = true}, {0.4f, "back", .b = true}, {0.4f, "back", .b = true},
    {0.5f, "menu", .l = true}, {0.6f, "game-menu", .shot = true}, {1, "still"},
    PAGES,
    {1.2f, "back", .b = true}, {0.4f, "back", .b = true}, {0.4f, "back", .b = true}, PLAY,
    REST(82, SIGHT_FORT, "castles"), LOOK(SIGHT_FORT, "fort"),
    PLAY, REST(92, SIGHT_SQUAD, "squads"), LOOK(SIGHT_SQUAD, "squad"), {0.3f, "select", .a = true}, {0.5f, "orders", .a = true}, {0.6f, "squad-orders", .shot = true}, {1, "back", .b = true},
    PLAY, REST(104, SIGHT_LATE_GOOD, "deep"), LOOK(SIGHT_LATE_GOOD, "late-good"), PLAY, REST(116, SIGHT_RAIL, "steam"), LOOK(SIGHT_RAIL, "rail"),
#ifdef AUTO_ISLANDS
    PLAY, REST(110, SIGHT_GALLEON, "fleet"), LOOK(SIGHT_GALLEON, "galleon"), PLAY, REST(130, SIGHT_IRONCLAD, "iron"), LOOK(SIGHT_IRONCLAD, "ironclad"),
#endif
    {0.5f, "done"},
#endif
};
#elif defined(AUTO_MOVES)
// "make AUTOPLAY=1 MOVES=1" sets up a game, points a unit somewhere, gives orders and ends a turn.
#define TAP(t, name, ...) {t, name, __VA_ARGS__}, {t + 0.12f, "stop"}
#define PICTURE(t, name) {t, name, .shot = true}
static const AutoStep AUTO_STEPS[] = {
    PICTURE(14, "setup-start"), TAP(16, "down", .dir = {0, 1}), TAP(16.3f, "down", .dir = {0, 1}), TAP(16.6f, "down", .dir = {0, 1}),
    PICTURE(17, "setup-people"), {18.4f, "peoples", .a = true}, PICTURE(18.8f, "people-0"),
    TAP(20.1f, "next", .dir = {0, 1}), PICTURE(20.4f, "people-1"), TAP(21.4f, "next", .dir = {0, 1}), PICTURE(21.7f, "people-2"), TAP(22.7f, "next", .dir = {0, 1}), PICTURE(23.0f, "people-3"),
    TAP(24.0f, "next", .dir = {0, 1}), PICTURE(24.3f, "people-4"), TAP(25.3f, "next", .dir = {0, 1}), PICTURE(25.6f, "people-5"), TAP(26.6f, "next", .dir = {0, 1}), PICTURE(26.9f, "people-6"),
    TAP(27.9f, "next", .dir = {0, 1}), PICTURE(28.2f, "people-7"), TAP(29.2f, "next", .dir = {0, 1}), PICTURE(29.5f, "people-8"), TAP(30.5f, "next", .dir = {0, 1}), PICTURE(30.8f, "people-9"),
    TAP(31.8f, "next", .dir = {0, 1}), PICTURE(32.1f, "people-10"), TAP(33.1f, "next", .dir = {0, 1}), PICTURE(33.4f, "people-11"),
    {34.3f, "choose", .a = true}, TAP(34.5f, "down", .dir = {0, 1}), {34.8f, "peoples", .a = true}, TAP(35, "up", .dir = {0, -1}), PICTURE(35.3f, "people-rival"), {36.4f, "back", .b = true}, {36.7f, "begin", .start = true},
    TAP(38, "point", .dir = {1, 1}), PICTURE(37.5f, "aim"), TAP(39.5f, "point", .dir = {1, 0}), PICTURE(40, "aim-side"), TAP(42, "point", .dir = {0, -1}), PICTURE(42.5f, "aim-up"), TAP(43.2f, "closer", .pad = {0, -1}), PICTURE(43.6f, "aim-close"),
    {44, "undo", .b = true}, {44.3f, "undo", .b = true}, {44.6f, "undo", .b = true}, {45, "orders", .a = true}, PICTURE(45.6f, "orders-settler"), {47.6f, "back", .b = true},
    {48, "next", .r = true}, {48.4f, "next", .r = true}, {49, "orders", .a = true}, PICTURE(49.6f, "orders-warrior"),
    TAP(51.6f, "down", .dir = {0, 1}), TAP(51.9f, "down", .dir = {0, 1}), PICTURE(52.3f, "orders-upgrade"), {54.3f, "back", .b = true},
    {54.7f, "next", .r = true}, {55.1f, "next", .r = true}, PICTURE(55.6f, "next-turn"), {57.6f, "end", .r = true}, PICTURE(60, "turn-2"),
    {62, "robot", .robot = 1, .mash = true}, {86, "rest", .robot = -1}, {89, "close", .b = true}, {89.4f, "close", .b = true}, {89.8f, "close", .b = true},
    PICTURE(90.5f, "later-close"), TAP(91.4f, "back", .pad = {0, 1}), PICTURE(91.8f, "later"), {92.5f, "next", .r = true}, {93, "close", .b = true}, {93.4f, "next", .r = true}, {94, "orders", .a = true}, PICTURE(94.6f, "orders-later"), {96.6f, "done"},
};
#elif defined(AUTO_HINTS)
// "make AUTOPLAY=1 HINTS=1" begins a game with the hints on, as a new player would see it.
static const AutoStep AUTO_STEPS[] = {
    {15.5f, "begin", .start = true},
    {18, "hint-found", .shot = true}, {19.5f, "go-on", .a = true},
    {20, "orders", .a = true}, {20.5f, "found", .a = true},
    {21.5f, "hint-city", .shot = true}, {23, "go-on", .a = true}, {23.8f, "make", .a = true},
    {25.5f, "hint-move", .shot = true}, {27, "go-on", .a = true},
    {27.5f, "end", .start = true}, {33, "hint-study", .shot = true}, {34.5f, "go-on", .a = true}, {35, "close", .b = true},
    {35.5f, "robot", .robot = 1, .mash = true}, {62, "rest", .robot = -1},
    {65.0f, "close", .b = true}, {65.6f, "close", .b = true}, {66.2f, "close", .b = true}, {66.8f, "close", .b = true}, {67.4f, "close", .b = true}, {68.0f, "close", .b = true}, {68.6f, "close", .b = true}, {69.2f, "close", .b = true}, {69.8f, "close", .b = true}, {70.4f, "close", .b = true}, {71.0f, "close", .b = true}, {71.6f, "close", .b = true},
    {73, "menu", .l = true}, {73.5f, "down", .dir = {0, 1}}, {73.6f, "stop"}, {73.8f, "down", .dir = {0, 1}}, {73.9f, "stop"}, {74.1f, "down", .dir = {0, 1}}, {74.2f, "stop"}, {74.4f, "down", .dir = {0, 1}}, {74.5f, "stop"}, {74.7f, "down", .dir = {0, 1}}, {74.8f, "stop"}, {75.0f, "down", .dir = {0, 1}}, {75.1f, "stop"}, {75.3f, "down", .dir = {0, 1}}, {75.4f, "stop"},
    {75.8f, "off", .a = true}, {76.2f, "hint-off", .shot = true}, {77.5f, "on", .a = true}, {77.9f, "hint-menu", .shot = true},         // and so all of them again
    {79.2f, "right", .dir = {1, 0}}, {79.3f, "stop"}, {79.6f, "right", .dir = {1, 0}}, {79.7f, "stop"}, {80.2f, "city", .a = true},
    {81, "go-on", .a = true}, {82, "hint-grow", .shot = true}, {83.5f, "go-on", .a = true}, {84.2f, "hint-after", .shot = true}, {85.5f, "done"},
};
#elif defined(AUTO_TOUR)
// "make AUTOPLAY=1 TOUR=1" shows the land, a worker's orders and the tree.
static const AutoStep AUTO_STEPS[] = {
    {12, "title", .shot = true},
    {15.5f, "begin", .start = true},
    {17, "robot", .robot = 1},
    {17.5f, "grow", .mash = true},
    {25, "rest", .robot = -1},
    {29, "close", .b = true},
    {29.5f, "close", .b = true},
    {30, "hold", .worker = true},
    {30.5f, "next", .r = true},
    {31, "pick", .a = true},
    {31.5f, "land-worker", .shot = true},
    {33.5f, "orders", .a = true},
    {34, "land-orders", .shot = true},
    {36, "back", .b = true},
    {36.5f, "let-go", .b = true},
    {37, "menu", .l = true},
    {37.5f, "tree", .a = true},
    {38, "tree-start", .shot = true},
    {39, "up", .dir = {0, -1}},
    {39.1f, "stop"},
    {39.2f, "up", .dir = {0, -1}},
    {39.3f, "stop"},
    {39.5f, "tree-iron", .shot = true},
    {40, "right", .dir = {1, 0}},
    {40.1f, "stop"},
    {40.6f, "right", .dir = {1, 0}},
    {40.7f, "stop"},
    {41, "tree-middle", .shot = true},
    {43, "right", .dir = {1, 0}},
    {43.1f, "stop"},
    {43.6f, "right", .dir = {1, 0}},
    {43.7f, "stop"},
    {44.2f, "right", .dir = {1, 0}},
    {44.3f, "stop"},
    {44.8f, "tree-end", .shot = true},
    {45.4f, "right", .dir = {1, 0}},
    {45.5f, "stop"},
    {45.8f, "right", .dir = {1, 0}},
    {45.9f, "stop"},
    {46.3f, "tree-late", .shot = true},
    {46.8f, "back", .b = true},
    {47.05f, "back", .b = true},
    {47.3f, "cities", .l = true},
    {47.8f, "right", .dir = {1, 0}},
    {47.9f, "stop"},
    {48.1f, "right", .dir = {1, 0}},
    {48.2f, "stop"},
    {48.6f, "city", .a = true},
    {49.6f, "city-wide", .shot = true},
    {50, "up", .pan = {0, -1}},
    {50.1f, "stop"},
    {50.6f, "city-up", .shot = true},
    {50.7f, "unit", .dir = {0, -1}}, {50.75f, "stop"}, {50.8f, "unit", .dir = {0, -1}}, {50.85f, "stop"}, {50.9f, "unit", .dir = {0, -1}}, {50.95f, "stop"},
    {51, "unit", .dir = {0, -1}}, {51.05f, "stop"}, {51.1f, "unit", .dir = {0, -1}}, {51.15f, "stop"}, {51.2f, "unit", .dir = {0, -1}}, {51.25f, "stop"},
    {51.6f, "city-list-up", .shot = true},
    {52.4f, "built", .dir = {1, 0}},
    {52.5f, "stop"},
    {53, "city-built", .shot = true},
    {54, "makes", .b = true},
    {54.50f, "back", .b = true},
    {55.10f, "land-city", .shot = true},
    {55.90f, "off", .dir = {3.50f, 1}},
    {56.40f, "stop"},
    {56.90f, "land-tile", .shot = true},
    {58.90f, "menu", .l = true},
    {59.40f, "tree", .a = true},
    {59.90f, "learn", .a = true},
    {60.90f, "learning", .shot = true},
    {62.90f, "done"},
};
#else
static const AutoStep AUTO_STEPS[] = {
    {12, "title", .shot = true},
    {15, "down", .dir = {0, 1}},
    {15.1f, "stop"},
    {16, "setup", .shot = true},
    {17.5f, "begin", .start = true},
    {18.5f, "start", .shot = true},
    {20.5f, "orders", .r = true},
    {21, "orders", .a = true},
    {21.5f, "found-first", .a = true},
    {22, "city-menu", .shot = true},
    {24, "pick", .a = true},
    {24.6f, "close", .b = true},
    {24.8f, "close", .b = true},
    {25, "robot", .robot = 1, .mash = true},
    {30, "early", .mash = true, .shot = true},
    {34, "towns", .mash = true, .shot = true},
    {42, "war", .mash = true, .shot = true},
    {70, "siege", .mash = true, .shot = true},
    {85, "siege-2", .mash = true, .shot = true},
    {100, "siege-3", .mash = true, .shot = true},
    {110, "rest", .robot = -1},                 // the frame rate with nothing going on
    {114, "close", .b = true},
    {114.5f, "close", .b = true},
    {115, "middle", .shot = true},
    {117, "menu", .l = true},
    {117.5f, "menu-shot", .shot = true},
    {119.5f, "right", .dir = {1, 0}},
    {119.6f, "stop", .dir = {0, 0}},
    {119.8f, "right", .dir = {1, 0}},
    {119.9f, "stop", .dir = {0, 0}},
    {120.1f, "right", .dir = {1, 0}},
    {120.2f, "stop", .dir = {0, 0}},
    {121, "rivals-shot", .shot = true},
    {123, "back", .b = true},
    {123.5f, "back", .b = true},
    {124, "next", .r = true},
    {125, "next-shot", .shot = true},
    {127, "act", .a = true},
    {127.5f, "act-shot", .shot = true},
    {129.5f, "done"},
};
#endif

static const char *auto_shot;            // the picture wanted, if any
static int auto_robot;
static bool auto_worker;
static int auto_find, auto_turn, auto_await, auto_from;

static Input autoplay(void)
{
    static unsigned step, frame;
    static AutoStep now;
    const unsigned count = sizeof AUTO_STEPS / sizeof AUTO_STEPS[0];
    Input in = {0};
#ifdef AUTO_SIGHTS
    static uint64_t last;
    if (step < count && TICKS_TO_MS(get_ticks() - last) >= AUTO_STEPS[step].at * 1000 && auto_turn >= AUTO_STEPS[step].turn && !auto_await) {
        last = get_ticks();
#else
    if (step < count && TICKS_TO_MS(get_ticks()) >= AUTO_STEPS[step].at * 1000) {
#endif
        now = AUTO_STEPS[step++];
        auto_find = now.find;
        auto_await = step < count ? AUTO_STEPS[step].await : 0;
        auto_from = step < count ? AUTO_STEPS[step].turn : 0;
        in = (Input){.a = now.a, .b = now.b, .r = now.r, .l = now.l, .z = now.z, .start = now.start};
        if (now.robot) auto_robot = now.robot;
        auto_worker |= now.worker;
        debugf("auto: %s\n", now.label);
        if (now.shot) auto_shot = now.label;
    }
    in.start |= now.mash && frame++ % 2;
    in.hurry = now.mash;
    in.dir = now.dir;
    in.pan = now.pan;
    in.pad = now.pad;
    return in;
}

static bool auto_is(const Game *g, int what, Point at)
{
    const Tile *t = &g->tiles[at.y][at.x];
    int unit = unit_at(g, at);
    if (!(t->seen & 1)) return false;
    switch (what) {
    case SIGHT_VILLAGE: return t->hut;
    case SIGHT_CAMP: return t->camp;
    case SIGHT_RAIDER: return unit >= 0 && (t->visible & 1) && g->units[unit].owner == WILD && !t->camp;
    case SIGHT_GOOD: return t->good && t->worked && !t->density;
    case SIGHT_LATE_GOOD: return good_seen(g, 0, t) >= GOOD_LATE && !t->density && (t->seen & 1);
    case SIGHT_ROAD:                        // that leads over a corner
        return t->road && at.x + 1 < map_size && at.y + 1 < map_size && t[MAP_MAX + 1].road && !t[1].road && !t[MAP_MAX].road && !t[1].density && !t[MAP_MAX].density;
    case SIGHT_SQUAD: return unit >= 0 && (t->visible & 1) && !g->units[unit].owner && g->units[unit].squad && !t->density;
    case SIGHT_RAIL: {                      // two in a row that nobody stands on
        const Point on[] = {{at.x + 1, at.y}, {at.x, at.y + 1}, {at.x + 1, at.y + 1}};
        if (!t->rail || t->density || t->improved || unit >= 0) return false;
        for (int i = 0; i < 3; i++) if (map_inside(on[i].x, on[i].y) && g->tiles[on[i].y][on[i].x].rail && !g->tiles[on[i].y][on[i].x].density && unit_at(g, on[i]) < 0) return true;
        return false;
    }
    case SIGHT_POST: return t->post && t->city != NO_CITY && g->cities[t->city].owner == 0;
    case SIGHT_FORT: return (t->castle || t->fort) && (t->visible & 1) && unit < 0 && !t->density;
    case SIGHT_WONDER: for (int w = 0; w < WONDERS; w++) { Point spot; if (wonder_spot(g, w, &spot) && spot.x == at.x && spot.y == at.y) return true; } return false;
    case SIGHT_LAWS: for (int w = W_HALL; w < WONDERS; w++) { Point spot; if (wonder_spot(g, w, &spot) && spot.x == at.x && spot.y == at.y) return true; } return false;
    case SIGHT_GALLEON: case SIGHT_IRONCLAD: return unit >= 0 && (t->visible & 1) && g->units[unit].type == (what == SIGHT_GALLEON ? U_GALLEON : U_IRONCLAD);
    case SIGHT_GREAT: case SIGHT_CARAVAN: for (int i = 0; i < g->unit_count; i++) if (g->units[i].active && !g->units[i].owner && g->units[i].type == (what == SIGHT_GREAT ? U_GREAT : U_CARAVAN) && g->units[i].at.x == at.x && g->units[i].at.y == at.y) return true; return false;
    default: return t->density && g->cities[t->city].owner == 0;
    }
}

static void autoplay_wait(const Game *g)
{
    static int looked = -1;                         // once a turn: this looks at the whole map
    auto_turn = g->turn;
    if (!auto_await || g->turn < auto_from || g->turn == looked) return;
    looked = g->turn;
    if (g->turn >= auto_from + 20) auto_await = 0;   // it may never come
    for (int y = 0; y < map_size && auto_await; y++)
        for (int x = 0; x < map_size && auto_await; x++) if (auto_is(g, auto_await, (Point){x, y})) auto_await = 0;
}

// Puts the cursor on whatever was asked for that is nearest the first city.
static void autoplay_look(Game *g, Player *p)
{
    if (auto_find == SIGHT_TIES) {                   // one neighbor wants gold, and another is a friend
        for (int o = 1; o < g->player_count; o++) g->players[0].relation[o] = g->players[o].relation[0] = PEACE, g->players[0].since[o] = g->players[o].since[0] = 20;
        g->players[0].gold = 500;
        ties_warm(g, 1, 0, -3), ties_warm(g, 2, 0, 15);
        ties_demand(g, 1, 0);
        p->selected = -1, p->plan = (Plan){0}, p->screen = SCREEN_MAP, auto_find = 0;
        return;
    }
    if (auto_find == SIGHT_CROWD) {                  // our settlers, a little too close to someone else's city
        p->selected = -1;
        for (int y = 1; y < map_size - 1; y++)
            for (int x = 1; x < map_size - 1; x++) {
                Point at = {x, y};
                if (p->selected >= 0 || !map_buildable(g, x, y) || unit_at(g, at) >= 0 || ties_crowds(g, 0, at) != 1 << 2) continue;
                int unit = unit_add(g, U_SETTLER, 0, at);
                if (unit < 0) continue;
                if (!unit_can_found(g, unit)) { g->units[unit].active = false; continue; }
                g->units[unit].moves = UNITS[U_SETTLER].moves;
                p->selected = unit, p->plan = (Plan){0}, p->screen = SCREEN_MAP;
                focus_set(&p->focus, at);
            }
        auto_find = 0;
        return;
    }
    if (auto_find == SIGHT_AIR) {                    // a bomber about to fly from a city by the sea, and a fleet beside it
        static const uint8_t SHIPS[] = {U_CARRIER, U_BATTLESHIP, U_DESTROYER, U_TRANSPORT};
        Point base = {0}, foe = {0};
        int least = 9999, ships = 0;
        for (int i = 0; i < g->city_count; i++)
            for (int y = 0; y < map_size && !g->cities[i].owner; y++)
                for (int x = 0; x < map_size; x++) {
                    int dx = x - g->cities[i].center.x, dy = y - g->cities[i].center.y;
                    if (g->tiles[y][x].sea && dx * dx + dy * dy < least) least = dx * dx + dy * dy, base = g->cities[i].center;
                }
        for (int far = 1; far < 12; far++)
            for (int y = base.y - far; y <= base.y + far; y++)
                for (int x = base.x - far; x <= base.x + far; x++) {
                    Point at = {x, y};
                    if (!map_inside(x, y) || unit_at(g, at) >= 0) continue;
                    if (g->tiles[y][x].sea && ships < 4) unit_add(g, SHIPS[ships++], 0, at);
                    if (far == 4 && !foe.x && !g->tiles[y][x].sea && !g->tiles[y][x].density && unit_add(g, U_RIFLEMAN, 1, at) >= 0) foe = at;
                }
        g->players[0].relation[1] = g->players[1].relation[0] = WAR;
        g->players[0].techs = g->players[0].late_techs = ~0u, g->players[0].researching = K_FLIGHT;
        unit_add(g, U_FIGHTER, 0, base);
        p->selected = unit_add(g, U_BOMBER, 0, base);
        g->units[p->selected].moves = 1;
        units_see(g);
        unit_reveal(g, 0, foe, 1);
        p->plan = (Plan){.step = {{foe.x - base.x, foe.y - base.y}}, .count = 1};
        p->screen = SCREEN_MAP, p->moving_on = p->asked = 0;
        focus_set(&p->focus, foe);
        auto_find = 0;
        return;
    }
    if (auto_find == SIGHT_SHIP || auto_find == SIGHT_LAUNCH) {     // two parts of our ship are ready; then it is on its way, and a rival has begun
        int mine = -1, theirs = -1;
        for (int i = g->city_count - 1; i >= 0; i--) if (!g->cities[i].owner) mine = i; else if (g->cities[i].owner == 1) theirs = i;
        if (mine < 0 || theirs < 0) { auto_find = 0; return; }
        g->event_count = 0;
        if (auto_find == SIGHT_SHIP) {
            city_add(&g->cities[mine], B_LAUNCH);
            space_built(g, 0, mine);
            space_add(g, 0, PART_ENGINE), space_add(g, 0, PART_GUIDANCE);
            city_add(&g->cities[theirs], B_LAUNCH);
            space_built(g, 1, theirs);
            space_add(g, 1, PART_LIFE);
            wonder_place(g, W_EXHIBITION, mine);
        } else space_add(g, 0, PART_LIFE);
        p->news_count = 0;
        player_news(p, g);
        p->selected = -1, p->asked = 0, p->plan = (Plan){0}, p->screen = SCREEN_MAP, p->moving_on = 0;
        focus_set(&p->focus, space_spot(g, mine));
        auto_find = 0;
        return;
    }
    if (auto_find == SIGHT_STANDINGS) {
        p->screen = SCREEN_STANDINGS;
        auto_find = 0;
        return;
    }
    if (auto_find == SIGHT_ENDING) {
        g->win_kind = WIN_SCORE, g->winner = 0;
        p->ended = true;
        p->screen = SCREEN_ENDING;
        auto_find = 0;
        return;
    }
    if (auto_find == SIGHT_LEAGUE) {                 // peace, offices in all their cities but one, and a caravan for that
        g->event_count = 0;
        int last = -1;
        for (int o = 1; o < g->player_count; o++) g->players[0].relation[o] = g->players[o].relation[0] = PEACE;
        for (int i = 0; i < g->city_count; i++) if (g->cities[i].owner && (last >= 0 || g->cities[i].owner != 1)) league_welcome(g, 0, i); else if (g->cities[i].owner) last = i;
        league_take_turn(g, 0);
        g->players[0].techs |= 1u << K_ECONOMICS | 1u << K_INDUSTRY | 1u << K_RADIO;     // for the last three governments
        int home = player_capital(g, 0), unit = home < 0 ? -1 : unit_add(g, U_CARAVAN, 0, g->cities[home].center);
        p->news_count = 0;
        player_news(p, g);
        p->asked = 0, p->plan = (Plan){0}, p->screen = SCREEN_MAP, p->moving_on = 0, p->selected = unit;
        if (unit >= 0) g->units[unit].home = 1 + home, g->units[unit].moves = 2, focus_set(&p->focus, g->units[unit].at);
        auto_find = 0;
        return;
    }
    if (auto_find == SIGHT_FLEET) {                  // the fighter now waits on the carrier
        for (int i = 0; i < g->unit_count; i++) {
            Unit *u = &g->units[i];
            if (!u->active || u->owner || u->type != U_CARRIER) continue;
            p->selected = unit_add(g, U_FIGHTER, 0, u->at);
            g->units[p->selected].moves = 1;
            p->plan = (Plan){0}, p->screen = SCREEN_MAP, p->moving_on = p->asked = 0;
            focus_set(&p->focus, u->at);
        }
        auto_find = 0;
        return;
    }
    Point home = p->focus.cursor, best = home;
    for (int i = g->city_count - 1; i >= 0; i--) if (!g->cities[i].owner) home = g->cities[i].center;
    int nearest = 9999;
    for (int y = 0; y < map_size; y++)
        for (int x = 0; x < map_size; x++) {
            int d = (x - home.x) * (x - home.x) + (y - home.y) * (y - home.y);
            if (d < nearest && auto_is(g, auto_find, (Point){x, y})) nearest = d, best = (Point){x, y};
        }
    debugf("sight %d: %s at %d,%d\n", auto_find, nearest == 9999 ? "none" : "found", best.x, best.y);
    p->selected = -1, p->asked = 0, p->plan = (Plan){0}, p->screen = SCREEN_MAP, p->moving_on = 0;
    if (nearest < 9999) focus_set(&p->focus, best);
    for (int i = 0; (auto_find == SIGHT_GREAT || auto_find == SIGHT_CARAVAN) && i < g->unit_count; i++) {
        Unit *u = &g->units[i];
        if (!u->active || u->owner || u->type != (auto_find == SIGHT_GREAT ? U_GREAT : U_CARAVAN)) continue;
        u->order = ORDER_NONE, u->moves = unit_of(g, u)->moves;     // as if it had just been made
        p->selected = i;
        focus_set(&p->focus, u->at);
    }
    auto_find = 0;
}

static void autoplay_world(Game *g, Player *p)
{
    autoplay_wait(g);
    if (auto_find) autoplay_look(g, p);
    if (auto_robot) g->players[0].human = auto_robot < 0;
    bool found = false;
    for (int i = 0; auto_worker && i < g->unit_count; i++) {
        Unit *u = &g->units[i];
        if (!u->active || u->owner) continue;
        u->order = u->type == U_WORKER && !found ? ORDER_NONE : ORDER_FORTIFY;
        found |= u->order == ORDER_NONE;
    }
    auto_worker = false;
}

// The longest single piece of work in each part of a turn.
static uint32_t auto_longest[TURN_DONE + 1];
static uint32_t auto_thought[AI_PHASES + 1], auto_thinking[AI_PHASES + 1];       // the same for each part of a rival's, and all of it
static void autoplay_step(int phase, int thought, uint32_t ticks)
{
    if (ticks > auto_thought[thought]) auto_thought[thought] = ticks;
    auto_thinking[thought] += ticks;
    if (ticks > auto_longest[phase]) auto_longest[phase] = ticks;
}

static void autoplay_save(uint32_t ticks) { debugf("save: %ld us\n", (long)TICKS_TO_US(ticks)); }

// Writes a finished frame as text. tools/shots.py turns the log into PNGs.
static void autoplay_capture(const surface_t *frame)
{
    static char line[320 * 4 + 1];
    if (!auto_shot) return;
    debugf("SHOT %s\n", auto_shot);
    for (int y = 0; y < 240; y++) {
        const uint16_t *row = (const uint16_t *)((uintptr_t)(frame->buffer + y * frame->stride) | 0xA0000000);
        for (int x = 0; x < 320; x++) snprintf(line + x * 4, 5, "%04x", row[x]);
        for (int x = 0; x < 320 * 4; x += 160) debugf("PX%.160s\n", line + x);
    }
    debugf("ENDSHOT\n");
    auto_shot = NULL;
}

// Time spent on each part of drawing, averaged between log lines.
enum { PART_THINK, PART_MAP, PART_TEXT, PART_WAIT, PARTS };
static uint32_t auto_parts[PARTS], auto_mark, auto_frames;
static void autoplay_part(int part)
{
    uint32_t now = TICKS_READ();
    if (part >= 0) auto_parts[part] += TICKS_DISTANCE(auto_mark, now);
    auto_mark = now;
}

static void autoplay_log(int turn)
{
    static Timing timing = {.skip = 10};     // loading is not play
    static uint32_t last;
    uint32_t now = TICKS_READ();
    timing_add(&timing, TICKS_DISTANCE(last, now) * 1000.0f / TICKS_PER_SECOND);
    last = now;
    auto_frames++;
    if (!timing_log_due(&timing)) return;
    float fps, worst;
    timing_read(&timing, &fps, &worst);
    debugf("turn=%d fps=%.1f worst_ms=%.1f longest_us", turn, fps, worst);
    for (int i = 0; i < TURN_DONE; i++) debugf(" %lu", (unsigned long)TICKS_TO_US(auto_longest[i]));
    debugf(" parts_us");
    for (int i = 0; i < PARTS; i++) { debugf(" %lu", (unsigned long)(TICKS_TO_US(auto_parts[i]) / auto_frames)); auto_parts[i] = 0; }
    auto_frames = 0;
    debugf("\n");
}

#endif
