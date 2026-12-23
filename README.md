# Hearthlands

A peaceful city-spread game for the Nintendo 64. Explore, found cities, and
watch them grow along rivers and coasts.

This is the first playable version: two settlers, two cities, no end.

## Play it on a Mac

Needs [Ares](https://ares-emu.net) (`brew install --cask ares-emulator`).

    ./play

| Keyboard | N64 | What it does |
|---|---|---|
| Arrows (two together for a diagonal) | Stick or D-pad | Move the cursor or the selected settler |
| W A S D | C-buttons | Look around the map |
| Space | A | Select a settler; found a city with it |
| X | B | Let go of a settler; skip the turn's animation |
| R | R | Go to the next settler |
| Return | Start | End the turn |

Point at a city to see its people, food and next growth.

## Build it

Needs Docker. The first command takes several minutes, once.

    docker build -t n64-dev docker
    ./n64 make -C game          # game/game.z64
    make -C game test           # rules and controls, on the Mac
    make -C game simulate       # plays 200 games, reports city sizes

`game/src/rules/rules.h` holds the numbers worth tuning. The sprites come from
`game/art/make_sprites.py`, which needs Pillow.
