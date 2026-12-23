# N64 city-spread game: design

Working title: **Hearthlands** (placeholder; my call).
Status: approved 2026-12-22. Look chosen 2026-12-23: angled 2D sprites.

Items marked *(my call)* were not discussed with the user and are proposals.

## Intent and why

The user wants to try making an N64 game, inspired by Civilization I and II.
What kept them playing Civ was **growing their cities**, and what they picture
when a city thrives is **watching it spread**. So this is a peaceful,
turn-based game where cities visibly take over the map. When a choice is
unclear, pick what makes the spread better to watch.

Target hardware: ModRetro M64 with a SummerCart64. The M64 is the machine
that decides whether something works or is fast enough. An original N64 is best
effort and untested unless one is available *(my call)*.

## Goals for version 1

- Runs from the SummerCart64 on the user's M64.
- A random map, settlers, and cities that spread visibly, tile by tile.
- Terrain changes the shape a city takes.
- A full session is playable, saved, and resumed later.

## Non-goals for version 1

Rival civilizations, combat, barbarians, diplomacy, a technology tree,
multiplayer, 64DD support. They can come later.

## Anti-goals

- A spreadsheet: if the player spends most turns in menus, it has failed.
- Growth that is only a number, or a single tile swapping for a bigger one.
- Reusing Civilization's name, art, text or music. Everything is original.

## Constraints

- 320x240 output, readable on a TV: minimum 8 px font, little text.
- Controller only.
- Aim for 4 MB of RAM so an original N64 has a chance; the M64 has 8 MB, and
  using it is fine if needed *(my call)*.
- Texture memory is 4 KB (2 KB of pixels for 16-color images), so art is
  small 16-color sprites.
- Saves fit 32 KB SRAM *(my call)*.

## Approaches considered

1. **Flat 2D tiles, from above.** Quickest to build, but growth is only a
   tile swap.
2. **Angled 2D sprites.** Closest to Civ II's look. Costs the most art, with
   pieces that must line up.
3. **Simple 3D with a fixed tilted camera.** Buildings can rise from the
   ground and the camera can zoom. Carries more technical risk.

**Decision:** the user first picked 2, then asked to experiment with both 2
and 3 and see which they like. After the comparison below, they **chose 2,
angled sprites**, on 2026-12-23. Options 1 and 3 are out.

**Testing:** the user chose emulators only for now (2026-12-22). Work is checked
in Ares; M64 checks wait until they ask.

## First: the look comparison (throwaway)

One ROM showing the same city spreading in both looks, so the only difference
is the look.
- A fixed, hand-written 16x16 map with a river, coast, hills and forest, and a
  scripted growth sequence from 1 to about 40 city tiles, looping.
- L switches looks at the same moment in the sequence. Stick scrolls. A pauses.
  In 3D, C-up/down zooms.
- A toggle fills the screen with dense city, the worst case, and shows frame
  time.
- Includes the growth animation (scaffolding, then the building; in 3D it rises
  from the ground) and fields spreading ahead of houses, since these are what
  the user is choosing between.
- No rules, menus, saves or sound. Code is not kept; art may be.
- Equal care on both: same palette and same three densities.

**Choosing:** the user plays it on the M64 and picks the look they prefer. A
look that cannot hold 30 frames per second in the worst case is flagged to
them before they choose. The loser is dropped; version 1 ships one look.

## The game

### Map
- 48x48 tiles, random from a seed, one or two landmasses *(my call)*.
- Terrain: ocean, coast, grassland, plains, forest, hills, mountains.
  Rivers run along tiles as an overlay.
- Unexplored land is hidden. Once seen, it stays visible *(my call)*.
- The start position is guaranteed fresh water and at least 8 buildable tiles
  within 2 tiles.

### Turn
Move settlers, adjust cities if wanted, then end the turn with Start. All
cities grow, then the changes play out on the map. A session is 200 turns
*(my call)*; at the end, a summary screen shows the final map, total
population and city count, and the player may keep playing.

### Settlers
The player starts with two. A settler moves 2 tiles per turn (1 in forest or
hills), cannot enter ocean or mountains, and founds a city on land at least 3
tiles from another city center.

### Cities and spread
- A city is a **set of map tiles**, starting with its center.
- Each city tile has a density: 1 huts, 2 houses, 3 dense town.
- Population is the sum of its tiles' densities.
- Each citizen works **one** unbuilt tile within 2 tiles of any city tile,
  chosen automatically: most food first until the city has a surplus of 2, then
  highest total yield. The city center always yields 2/1/1 without a worker. A
  tile serves one city, the nearest; ties go to the older city.
- Each population eats 1 food. Surplus fills a food store; when full, the
  city grows by 1. The store needed is 6 + 1.8 x population (tuned from
  6 + population, which overshot the target below).
- **Growth step, outward first:** two of every three growths claim an adjacent
  buildable tile; the third raises the density of the oldest eligible tile. If
  one kind is impossible, do the other. A tile is eligible to get denser when
  at least 3 of its 4 neighbors are unbuildable or at least as dense as it is
  (changed while building, so houses ring the dense center).
- New tiles are scored: river +3, coast +2, grassland or plains +2, forest 0,
  hills -1, next to a road +2, each neighboring tile already in the city +1,
  plus a small seeded random amount. Ocean and mountains are never claimed.
- This makes cities follow rivers and coasts and wrap around hills. Paving
  over farmland also removes its food, which is the central tension.
- **Roads are automatic.** When the edges of two cities come within 6 tiles, a
  road joins their centers if a land route exists. The road score then draws
  them toward each other. The player never builds roads.
- **Target:** a well-placed city covers 30 to 40 tiles by about turn 150.
- Land around a city that it is working shows as fields, so farmland visibly
  spreads ahead of houses.
- A food deficit drains the store. At zero, the city loses 1 population and
  the newest tile steps down, eventually becoming ruins, then open land.
- When tiles of two cities touch, they stay separate cities and each gains
  +2 trade *(my call)*.

### Yields per turn (food / production / trade), starting values to tune

| Terrain | F | P | T |
|---|---|---|---|
| Grassland | 2 | 0 | 0 |
| Plains | 1 | 1 | 0 |
| Forest | 1 | 2 | 0 |
| Hills | 0 | 2 | 0 |
| Coast | 1 | 0 | 2 |
| River (added) | +1 | 0 | +1 |
| Ocean, mountains | 0 | 0 | 0 |

### Player choices in a city
Citizens work the land automatically. The player can:
- choose what to build: Settler (30 production, costs 2 population), Granary
  (40, growth keeps half the store), Market (60, +50% trade), Aqueduct (80,
  needed past population 20), Walls and Monument (visual landmarks that raise
  the contentment limit by 12 each, 50);
- place a **growth flag** on a nearby tile, giving +4 to spread toward it.
  This is the "override" to automatic growth.

Contentment limit: 12, plus the city's trade per turn, plus 12 each for Walls
and Monument, plus 6 per road link. A city at its limit pauses growth and shows
an icon until the limit rises. Inland cities rely on landmarks and roads;
coastal ones on trade. This is light pressure and should never permanently end
the spread of a well-run city. Trade also counts toward the final score.

### Controls *(my call)*
Stick or D-pad: move cursor. C-buttons: pan the map (asked for by the user).
A: select or confirm. B: back. R: next settler or city needing attention. Z: show land yields. Start: end turn.
L: pause menu (save, new map, quit).

### Look
- 32x16 px diamond tiles; buildings up to 32x32 px, overlapping
  upward. About 10 by 30 staggered tiles are visible.
- The view scrolls with the cursor.
- 4 variants of each density, plus coast, river and road edge pieces.
- Growth is animated: scaffolding, then the new building, over about half a
  second, with a soft sound. Off-screen growth is shown by a brief pan to the
  largest change that turn, skippable with B *(my call)*.
- Muted, warm palette; season tint is out of scope.

### Sound
A handful of effects and one calm looping track. Placeholders are acceptable
for version 1.

## Technical direction
- C with **libdragon, preview branch**, now named Reality Development Kit
  (RDK, github.com/n64brew/realitydevkit; the old repository is archived). Sprites draw through its rdpq library.
  Tiny3D and Pyrite64 are not used.
- Builds run in Docker, already installed on the Mac. The builder verifies the
  image works on Apple Silicon and pins the exact version.
- **Game rules are plain C with no N64 calls**, so they can be compiled and
  tested on the Mac.
- Sprite art comes from a script that generates PNGs, checked in as ordinary
  PNGs so the user can redraw any of them.
- Test in the Ares emulator. Deploying with sc64deployer over USB waits until the
  user asks for M64 checks.
- Target 30 frames per second while scrolling *(my call)*.
- Save: seed, map, cities, settlers and turn, with a version number and
  checksum. A bad save is reported and offers a new game.

## Build order
Each step ends in something to run in Ares (see Testing above).
1. Toolchain, and a test screen on the M64.
2. The look comparison. Done: sprites.
3. Real map in the chosen look, with scrolling.
4. Settlers, founding, and spread with animation. Run the rules on the Mac for
   200 turns over many random maps, and tune until the 30 to 40 tile target is
   met for both coastal and inland cities.
5. City choices, fields, buildings, contentment.
6. Saving, sound, summary screen, tuning.

Steps 3 and 4 are done: the user played them in Ares on 2026-12-23 and said the
pace and spread feel good, so those numbers stay. Steps 5 and 6 are next.

## Success
The user founds a city on the M64, plays 50 turns, and wants to see what it
looks like after 50 more.

## Left to the builder
Exact sprites and palettes, tuning of all numbers, file layout, map generator
method, and menu layout within the constraints above.
