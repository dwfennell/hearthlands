# Hearthlands

A turn-based strategy game for the Nintendo 64. Found cities and watch them
spread along rivers and coasts, then hold the land against up to three rivals.

You win by holding half the land, by holding every capital, by building the
Great Exhibition, or with the best score at turn 200. Play on one land, or among
islands, where galleys carry your settlers and armies over the sea.

## Play it on a Mac

Needs [Ares](https://ares-emu.net) (`brew install --cask ares-emulator`).

    ./play

| Keyboard | N64 | What it does |
|---|---|---|
| Arrows (two together for a diagonal) | Stick or D-pad | Move the cursor or the selected unit; walk into an enemy to attack, onto a galley to board it; push a galley at the shore to land |
| W A S D | C-buttons | Look around the map |
| Space | A | Select; open a unit's orders (found a city, build, attack) or a city |
| X | B | Let go or go back; hold to hurry the rivals |
| R | R | Next unit that needs you, then the next idle city; buy, in a city |
| Z | Z | Soldiers hold and dig in, others wait this turn; in a city, let it choose for itself |
| Q | L | Menu: research, taxes, cities, rivals, help |
| Return | Start | End the turn, at any time |

The game saves itself after every turn. There is room for three games.

## Build it

Needs Docker. The first command takes several minutes, once.

    docker build -t n64-dev docker
    ./n64 make -C game              # game/game.z64
    make -C game -j4 test           # rules, rivals and screens, on the Mac
    ./n64 make -C game -j4 memcheck # the same, looking for memory mistakes
    make -C game league GAMES=200   # rivals play each other, for balancing

`game/tools/compare.sh` runs the league with several settings at once; `WORLD=1`
plays it among islands.
`game/src/rules/rules.h` holds the numbers worth tuning. The pictures come from
`game/art/make_sprites.py` (needs Pillow) and the sounds and music from
`game/sound/make_sounds.py` (needs NumPy).
