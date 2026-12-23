# First Playable Version Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A playable N64 game in the sprite look: explore a random map, found cities with two settlers, end turns, and watch the cities spread.

**Architecture:** All rules live in plain C with no N64 calls, tested and simulated on the Mac. A map view draws the game state with the look test's sprites. The main loop turns controller input into rule calls and plays back each turn's changes as animation.

**Tech Stack:** C, Reality Development Kit preview branch, Docker, Python 3 for sprites, Ares.

**Spec:** `docs/superpowers/specs/2026-12-22-n64-city-spread-design.md` (its build steps 3 and 4)

## Global Constraints

- 320x240; text at least 8 px, kept 16 px inside every edge; little text.
- 16-color sprites: 32x16 ground diamonds, 32x32 objects.
- Rules code makes no N64 calls and never allocates memory. Game state fits in 32 KB.
- Checked in Ares only, for now. Do not ask the user to use the M64.
- 30 frames per second while scrolling, measured in Ares.
- No Tiny3D or Pyrite64. Nothing from Civilization: no name, art or text.
- The same seed and the same moves always give the same game.
- Remove temporary logging before each commit.

## Not in this version

City building choices, contentment limit, growth flag, saving, sound, the turn-200 summary, and founding more than the two starting cities. These are build steps 5 and 6, planned after the user has played this. The player sees no placeholder for them.

## Review Focus

1. No legal place to go: a settler boxed in by water, mountains or the map edge. The game says so and the player can still end the turn. (Task 3)
2. Pressing Start repeatedly or during the animation: each press ends at most one turn, and none is lost or doubled. (Task 5)
3. A city with no room or food: it stops or shrinks, never disappears completely, and nothing crashes. (Task 4)
4. Very long games: 1,000 turns with full cities stay inside every array. (Task 4)
5. Bad seeds: every seed gives a start that meets the spec. (Task 1)

## File Structure

| File | Responsibility |
|---|---|
| `game/src/rules/rules.h` | Every tunable number, in one place |
| `game/src/rules/types.h` | `Point`, `Tile`, `City`, `Settler`, `Change`, `Game` |
| `game/src/rules/map.{h,c}` | Random map and start position |
| `game/src/rules/units.{h,c}` | Settler movement, exploring, founding |
| `game/src/rules/city.{h,c}` | Yields, workers, growth, shrinking, roads |
| `game/src/rules/game.{h,c}` | New game, end of turn |
| `game/src/view/map_view.{h,c}` | Draws ground, objects, fog, cursor |
| `game/src/view/hud.{h,c}` | Text and the turn banner |
| `game/src/view/playback.{h,c}` | Plays a turn's changes: scaffolding, pans |
| `game/src/main.c` | Input and the main loop |
| `game/tests/test_*.c`, `game/tests/check.h` | Mac tests, one file per rules module |
| `game/tools/simulate.c` | Plays many games on the Mac and reports city sizes |
| `game/art/`, `game/assets/` | Sprite generator and output, moved from `look-test/` |

## Shared types

```c
#define MAP_SIZE 48
#define MAX_CITIES 32
#define MAX_SETTLERS 16
#define MAX_CHANGES 128
#define NO_CITY 0xFF

typedef enum { T_OCEAN, T_COAST, T_GRASS, T_PLAINS, T_FOREST, T_HILLS, T_MOUNTAIN } Terrain;
typedef struct { int8_t x, y; } Point;

typedef struct {
    uint8_t terrain : 3, river : 1, road : 1, seen : 1, ruins : 1;
    uint8_t density : 2, worked : 1;
    uint8_t city;           // owner of a built or worked tile, or NO_CITY
    uint16_t claimed;       // built: order it was built in; ruins: turn it fell; else 0
} Tile;

typedef struct {
    Point center;
    uint16_t population, food_store, growths, tiles;
    int16_t food, production, trade;    // per turn, after feeding citizens
} City;

typedef struct { Point at; uint8_t moves; bool active; } Settler;

typedef enum { CHANGE_BUILD, CHANGE_SHRINK, CHANGE_ROAD } ChangeKind;
typedef struct { ChangeKind kind; Point at; uint8_t city; } Change;

typedef struct {
    uint32_t seed, rng;
    uint16_t turn, claims;
    uint8_t city_count, settler_count, change_count;
    Tile tiles[MAP_SIZE][MAP_SIZE];     // [y][x]
    City cities[MAX_CITIES];
    Settler settlers[MAX_SETTLERS];
    Change changes[MAX_CHANGES];        // what the last turn did, in order
} Game;
```

---

### Task 1: Random map

**Files:**
- Create: `game/Makefile` (`all`, `test`, `simulate`; same Mac/N64 split as `look-test/Makefile`), `game/src/rules/{rules.h,types.h,map.h,map.c}`, `game/tests/{check.h,test_map.c}`

**Interfaces:**
- Produces: `void map_generate(Game *g, uint32_t seed); Point map_start(const Game *g); bool map_buildable(const Game *g, int x, int y); bool map_inside(int x, int y); uint32_t rng_next(uint32_t *state);`
- `map_buildable` is true for coast, grass, plains, forest and hills. Coast is shore land, as in the look test.

- [ ] **Step 1: Write failing tests**, each over seeds 1 to 500:
  - `same_seed_same_map`: two maps from one seed are identical; seeds 1 and 2 differ.
  - `edges_are_ocean`: every tile on the map's border is ocean.
  - `land_share`: 35% to 60% of tiles are not ocean.
  - `one_or_two_landmasses`: one or two connected land areas of 60 tiles or more, and no area smaller than 6.
  - `every_terrain_appears`: each of the 7 terrains is at least 1% of the map.
  - `coast_touches_ocean`: every coast tile has an ocean tile among its 8 neighbors.
  - `rivers_reach_the_sea`: at least 2 rivers; following river tiles from any river tile reaches one beside the ocean.
  - `start_is_good`: the start is buildable, has a river or river neighbor within 1 tile, and at least 8 buildable tiles within 2 tiles.
- [ ] **Step 2: Run** `make -C game test`. Expected: fails, `map.h` missing.
- [ ] **Step 3: Implement.** Height is smoothed random noise minus distance from one or two island centers; mountains and hills are the highest land; forest and plains come from a second noise field. Rivers walk downhill from hills to the sea. If a map misses a rule above, try again with the next value from the same random stream, so a seed still always gives one map. `map_start` returns the best-scoring valid tile.
- [ ] **Step 4: Run** `make -C game test`. Expected: 8 passed, in under 20 seconds.
- [ ] **Step 5: Print 3 maps as text and look at them.** Expected: believable coastlines, and rivers that do not run in straight lines.
- [ ] **Step 6: Commit** `feat: random map`.

### Task 2: The map on screen

**Files:**
- Create: `game/src/view/map_view.{h,c}`, `game/src/view/hud.{h,c}`, `game/src/main.c`
- Move with `git mv`: `look-test/art/`, `look-test/assets/`, `look-test/src/palette.h` to `game/`
- Modify: `game/art/make_sprites.py` (add `fog`, `cursor`, `settler`, `ruins`, and road pieces by connected side), `play` (default ROM becomes `game/build/game.z64`)
- Delete: the rest of `look-test/`. It was always throwaway, and stays in git history.
- Modify: `docker/Dockerfile` (remove the Tiny3D step), `.gitignore`

**Interfaces:**
- Consumes: Task 1.
- Produces:

```c
typedef struct { float x, y; } Camera;          // in tiles, clamped to the map
void map_view_init(void);
void map_view_draw(const Game *g, Camera cam, Point cursor, const BuildAnim *anim);
void hud_draw(const Game *g, Point cursor, const char *hint);

typedef struct { bool active; Point at; float progress; } BuildAnim;   // in map_view.h
```

- [ ] **Step 1: Add the new sprites** and look at an enlarged sheet. Expected: the settler stands out on every terrain, and the cursor is visible on both sand and forest.
- [ ] **Step 2: Implement the view** from the look test's sprite renderer. Unseen tiles draw as fog and show nothing beneath. Order: ground, rivers, roads, objects back to front, cursor.
- [ ] **Step 3: Implement input.** Stick or D-pad moves the cursor one tile at a time: right is +x -y, up is -x -y. The first repeat comes after 0.3 seconds, then 10 per second. The camera eases toward the cursor and never leaves the map. **The C-buttons pan the camera** freely at 12 tiles per second without moving the cursor (asked for by the user); the next cursor move brings the view back to the cursor.
- [ ] **Step 4: HUD.** Turn number at the top left, terrain name under the cursor at the bottom left (nothing for fog), one hint line at the bottom right.
- [ ] **Step 5: Add a self-playing build,** `make -C game AUTOPLAY=1`, from the look test's version, that logs each step and the frame rate once a second. The ROM uses seed 1 for now.
- [ ] **Step 6: Check in Ares.** Expected: at least 30 fps while scrolling a fully revealed map; the cursor stops at all four edges; C-buttons pan in all four directions and stop at the edges; the view returns on the next cursor move; no gaps between tiles.
- [ ] **Step 7: Commit** `feat: scrolling map`.

### Task 3: Settlers and founding

**Files:**
- Create: `game/src/rules/{units.h,units.c,game.h,game.c}`, `game/tests/test_units.c`
- Modify: `game/src/main.c`, `game/src/view/map_view.c`, `game/src/view/hud.c`

**Interfaces:**
- Consumes: Tasks 1 and 2.
- Produces:

```c
void game_new(Game *g, uint32_t seed);                      // two settlers at the start
int  unit_move_cost(const Game *g, Point to);               // 1, 2, or 0 if it cannot enter
bool unit_move(Game *g, int settler, int dx, int dy);       // one step in 8 directions
bool unit_can_found(const Game *g, int settler);
int  unit_found(Game *g, int settler);                      // city index, or -1
int  unit_next_waiting(const Game *g, int after);           // settler with moves left, or -1
```

- [ ] **Step 1: Write failing tests:**
  - `starts_with_two_settlers`: 2 active, on different buildable tiles, each with 2 moves; turn is 1.
  - `open_land_costs_one`, `forest_and_hills_cost_two`: the spec's "2 tiles per turn (1 in forest or hills)". A settler with 1 move left cannot enter forest.
  - `cannot_enter_ocean_or_mountains`, `cannot_leave_the_map`, `settlers_do_not_share_a_tile`: `unit_move` returns false and changes nothing.
  - `exploring_reveals`: everything within 2 tiles of a settler is seen, and stays seen after it leaves.
  - `founding_makes_a_hut`: the city has population 1, density 1 at its center, and the settler is gone.
  - `cities_keep_apart`: founding 2 tiles from another center (the larger of the x and y distances) fails; 3 tiles works.
  - `boxed_in_settler_is_harmless`: with no legal move, `unit_move` fails in all 8 directions and the turn can still end.
- [ ] **Step 2: Run** `make -C game test`. Expected: the new file fails to compile.
- [ ] **Step 3: Implement the rules.** Moves refill at the end of a turn.
- [ ] **Step 4: Run** `make -C game test`. Expected: all pass.
- [ ] **Step 5: Connect the controls.** A on a settler selects it; the stick then moves it. A on a selected settler founds a city. B deselects. R jumps to the next settler with moves left. The hint line says what A does now, and says "Can't settle here" when founding is not allowed.
- [ ] **Step 6: Check in Ares:** explore, get blocked by water, found one city, fail to found another too close.
- [ ] **Step 7: Commit** `feat: settlers and founding`.

### Task 4: Cities that grow

**Files:**
- Create: `game/src/rules/{city.h,city.c}`, `game/tests/test_city.c`, `game/tools/simulate.c`
- Modify: `game/src/rules/game.{h,c}`, `game/src/rules/rules.h`

**Interfaces:**
- Produces: `void game_end_turn(Game *g); void city_assign_workers(Game *g); void city_take_turn(Game *g, int city); void roads_update(Game *g);`
- `game_end_turn` clears `changes`, runs each city oldest first, updates roads, refills moves, and adds 1 to `turn`.
- `rules.h` holds the spec's yields table, tile scores, field range 2, store size `6 + population`, road range 6, and city center yield 2/1/1.

- [ ] **Step 1: Write failing tests** on small hand-made maps:
  - `one_tile_per_citizen`: worked tiles equal population, or every workable tile if fewer; all are unbuilt, not ocean, and within 2 tiles of the city.
  - `food_first`: with surplus below 2, a citizen takes the tile with the most food; after that, the highest total yield.
  - `nearest_city_gets_the_tile`, `ties_go_to_the_older_city`.
  - `store_fills_then_grows`: population rises by 1 when the store reaches 6 + population, and the leftover food carries over.
  - `two_out_then_one_up`: growths 1 and 2 claim new tiles, growth 3 raises density; if one is impossible, it does the other.
  - `follows_a_river`: on grass with a straight river, at least 6 of the first 10 tiles are river tiles.
  - `never_builds_on_water_or_mountains`; `cities_stay_connected`.
  - `starving_shrinks`: with an empty store and a deficit, population falls by 1 and the newest tile steps down; a tile reaching 0 becomes ruins, then open land after 5 turns.
  - `a_city_never_dies`: population stops at 1.
  - `boxed_in_city`: a city with no free neighbors grows only denser, then stops at density 3 everywhere, without error.
  - `roads_join_close_cities`: edges within 6 tiles get a land road between centers; with water between, no road and no error.
  - `every_change_is_listed`: replaying `changes` onto the old map gives the new densities and roads.
  - `long_game_is_safe`: 1,000 turns with 32 cities, built with address and undefined-behavior checks on.
- [ ] **Step 2: Run** `make -C game test`. Expected: the new tests fail.
- [ ] **Step 3: Implement.** Port the look test's claim and density code, reading its scores from `rules.h`. If `changes` is full, apply the change but skip recording it: the map is right and only its animation is missed.
- [ ] **Step 4: Run** `make -C game test`. Expected: all pass.
- [ ] **Step 5: Write the simulator.** For seeds 1 to 200, found one city at the start and one at the best spot at least 8 tiles away, play 200 turns, and print the tile count at turns 50, 100, 150 and 200, split into coastal (ocean within 3 tiles) and inland, as median and lowest tenth.
- [ ] **Step 6: Tune `rules.h`** until the spec's target holds: median 30 to 40 tiles at turn 150 for both coastal and inland cities. The lowest tenth must be at least 15. Change the store size and yields before the tile scores. Record before and after in the commit message.
- [ ] **Step 7: Commit** `feat: growing cities`.

### Task 5: Turns you can watch

**Files:**
- Create: `game/src/view/playback.{h,c}`, `game/tests/test_playback.c`
- Modify: `game/src/main.c`, `game/src/view/hud.c`

**Interfaces:**
- Consumes: `Game.changes`, `BuildAnim`, `Camera`.
- Produces, with no N64 calls:

```c
void playback_start(Playback *p, const Game *before, const Game *after, Camera cam);
bool playback_update(Playback *p, float dt, bool skip);     // false when finished
const Game *playback_game(const Playback *p);               // the state to draw now
BuildAnim playback_anim(const Playback *p);
Camera playback_camera(const Playback *p);
```

- [ ] **Step 1: Write failing tests:**
  - `ends_at_the_new_state`: after playing or skipping, the drawn game equals `after`.
  - `builds_take_half_a_second`: scaffolding for the first half of 0.5 seconds, then the building.
  - `on_screen_changes_overlap`: 10 on-screen changes finish within 1.5 seconds.
  - `pans_once`: with changes only off screen, the camera pans to the city with the most changes, then back; never more than one pan per turn.
  - `skip_ends_it_now`: `skip` finishes in that same update.
  - `nothing_changed_is_instant`.
- [ ] **Step 2: Run, then implement, then run again.** Expected: fail, then all pass.
- [ ] **Step 3: Connect it.** Start ends the turn. While playback runs, B skips it, and Start is ignored until it finishes. Afterwards the cursor returns to where it was. If a settler still has moves, Start still ends the turn; there is no confirmation.
- [ ] **Step 4: City info.** With the cursor on a city tile, the bottom line shows population, food per turn and turns until growth.
- [ ] **Step 5: Check in Ares with the self-playing build:** found two cities, play 60 turns, press Start rapidly and count turns, skip an animation, and trigger an off-screen pan. Expected: at least 30 fps throughout, and the city visibly spreads along rivers and coast with fields ahead of it.
- [ ] **Step 6: New map each time.** The seed comes from how long the player waits on a title screen that says "Hearthlands" and "Press Start". The seed shows in a corner of that screen, for reporting bugs. The self-playing build keeps seed 1.
- [ ] **Step 7: Commit** `feat: watch your turns`.

### Task 6: Hand it to the player

**Files:**
- Create: `README.md` (how to build, how to play in Ares, the controls)

- [ ] **Step 1: Run everything:** `make -C game test`, the simulator, and both builds.
- [ ] **Step 2: Update `play`** so its header lists the game's controls; keyboard: arrows move the cursor, W A S D are the C-buttons, Space is A, X is B, R is R, Return is Start.
- [ ] **Step 3: Commit** `docs: how to play`.
- [ ] **Step 4: Open the game in Ares for the user** and ask what they think of the pace and the spread. Stop here. Their answer shapes the plan for build steps 5 and 6.
