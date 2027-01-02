# Posterity

A turn-based strategy game for the **Nintendo 64**, in the spirit of the first two
Civilizations. Found cities, watch them spread over the land, and hold
the land against up to three rivals who have plans of their own.

![Turn 83: red cities among hills with mines, fields, trading posts on a river and a marching army](docs/demo/shots/hero.png)

**[Read the manual](docs/manual/posterity-manual.pdf)**: 28 pages, from your first turns to every unit and wonder.

It is written in C with [libdragon](https://github.com/DragonMinded/libdragon) and
runs as an ordinary N64 ROM, tried in the Ares emulator and on a real console with a
SummerCart64.

## The game

- **Cities that spread by themselves.** Houses leave rivers and farms free, wrap
  around hills and grow denser as people move in.
- **29 kinds of unit, 18 buildings, 34 technologies.** Workers add farms, mines,
  lumber camps, fisheries or trading posts, and lay roads. Everyone goes twice as far
  along roads, and along rivers once they know Sailing. Cities joined by either trade with each other. With Steam they
  lay railroads, which carry their owner four times as far.
- **Squads.** Three soldiers of a kind can join and fight as one, which keeps late armies off the map.
- **Planes and modern ships.** Fighters and bombers fly from cities and carriers, strike and come home.
  Fighters, flak guns and warships shoot back. Destroyers, transports and battleships take over the sea.
  From frigates on, warships shell towns and soldiers on the shore.
- **Cities for the modern age.** Power plants run on coal or oil, hospitals help cities grow and heal
  soldiers, and stock exchanges and research labs crown what banks and universities began.
- **Borders** you can see, around all the land your cities reach. Once a people knows Feudalism, its land is closed to all but friends, allies
  and caravans while there is peace. With Navigation the water beside its houses is closed too.
- **Cities that age.** Thatched huts give way to brick and factory chimneys, then to concrete and glass.
- **Forts and castles** to hold a pass or a border, built by workers.
- **Wheat, horses and iron** worth settling for: more food, or cheaper soldiers. Later ideas
  show saltpeter, coal and oil that were in the land all along.
- **Seven governments.** Everyone starts as a Chiefdom. Monarchy fights harder, a Republic earns
  and learns more, and a Guild Council makes things faster. In the modern age Fascism, Democracy
  and Communism each take one of these further. All have a cost, and changing brings two turns
  of unrest.
- **Twenty wonders**, one of each in the world and one to a city. Eighteen help a whole people, two
  help only the city that built them, and three of them are about government. Gold can finish one. And **great people**, born where
  there is culture, who each do one great thing: study, build or trade.
- **Caravans** that trade for gold, more the further they go and half as much again in other
  peoples' cities while there is peace, by sea too once you know Navigation. The first one to a
  foreign city opens a trade office there. Or they add 40 production to a wonder one of your cities is building.
- **Villages with gifts, and raider camps** that send trouble until someone clears them.
- **A technology tree** that shows what each idea gives you and where it leads, with a prize
  for the first people to learn some of them.
- **A note on how the world stands** every 25 turns: who has the most land, and who is likely to win.
- **Rivals worth playing against.** Twelve peoples with different temperaments scout,
  settle, gather armies, lay siege, make peace and land troops from the sea. Each picks a way
  to win, builds what beats the armies it sees, and plays a siege through in its head before it
  sets out. They always earn what you would from
  the same land: on Gentle and Fair they make mistakes, and on Hard they play their best.
  Each likes some peoples more than others: win them over with gifts, make an ally, pay off a
  threat or call its bluff. Stonekin bring many siege engines, Ashfolk ride in early, and the
  Duskmarch wait until they are strong, then come for the weakest. They go to war for a reason, say so
  in a letter, and remember what you did to them. Their planes keep clear of your guns and fly from carriers.
- **One land, two continents or islands, usual or large.** Galleys carry four units and galleons six; war galleys,
  frigates and ironclads hunt them. Every map number makes a different world.
- **Up to four players on one console.** Take turns with one controller or one each,
  against each other and any rivals that fit in the four seats. The map stays hidden
  between turns, and everyone gets the news they missed.
- **Up or out.** Pick where each city grows: over new land, or taller on what it has.
  A marker shows where the next houses go, and you can move it. People work the land around
  them, or make things in town when there is none left. Covered farms move further out.
- **Hints for a first game**, each when it first matters. One button turns them off.
- **Twelve peoples with two traits each**, from a list of eight: Fierce soldiers attack harder,
  Scholarly cities learn faster, and so on. The first trait also decides how they play as rivals.
  Each also has one unit and one building of its own, like the Wolf Riders of the Ashfolk, who go
  further than other horsemen, or the Star Tower of the Lampwrights, a library that teaches more.
- **A history of your game**: a chart of land, people, science and soldiers, and of your wars. When the game is over it shows everyone.
- **Three save slots**, saved after every turn. Z on the title screen deletes a saved game.

There are five ways to win:

| Victory | How |
|---|---|
| Dominion | Hold enough of all the land: 62% of one land, 59% of islands and 61% of continents, or 50%, 47% and 47% when they are large. Keep it for 5 more turns |
| Conquest | Hold every people's first city, your own included |
| Space race | Build a launch site and the three parts of a ship, then hold that city for the 10 turns it travels, while everyone comes to stop you |
| Trade League | Learn Economics and keep trade offices open in 45% of all foreign cities for 12 turns. Caravans open them, and war shuts them |
| Score | Have the best one at turn 200 |

| | |
|---|---|
| ![Three red cities grown together from shore to shore among golden fields](docs/demo/shots/rise.png) | ![Red planes and tanks fight a purple army at Oakheart](docs/demo/shots/war.png) |
| ![An island full of fields and houses, with surf along its shore](docs/demo/shots/sea.png) | ![The city screen, with units and buildings to make](docs/demo/shots/city.png) |
| ![A great person in a long robe stands in Winterwell, under a yellow arrow](docs/demo/shots/great.png) | ![Two stone castles beside red Nightfall, facing teal soldiers](docs/demo/shots/fort.png) |
| ![The title screen, with gold letters and a cartridge sticker](docs/demo/shots/title.png) | ![The page of peoples: their list, and the leader, traits, unit and building of the one pointed at](docs/demo/shots/peoples.png) |
| ![The orders of a unit of warriors: a portrait, strength, health, experience, and what they can become](docs/demo/shots/soldier.png) | ![The orders of a caravan, and the cities it can trade with](docs/demo/shots/caravan.png) |

## Play it

There is no ready-made ROM here yet, so [build it](#build-it) first. Then, on a Mac
with [Ares](https://ares-emu.net) (`brew install --cask ares-emulator`):

    ./play

On other systems, open `game/game.z64` in Ares.

| N64 | `./play` keyboard | What it does |
|---|---|---|
| Stick | Arrows (two together for a diagonal) | Move the cursor, or point where the selected unit should go |
| C-buttons | W A S D | Look around the map |
| D-pad | I J K L | Up and down: closer or further. Left and right: your cities |
| A | Space | Go where you point; select; open a unit's orders or a city |
| B | X | Cancel, let go or go back; hold to hurry the rivals |
| R | R | Next idle city, then the next unit that needs you, then "Next turn?": again ends the turn; in a city, buy |
| C-buttons, in a city | W A S D | Pick where to grow: new land, or a house that can go taller |
| Z | Z | Soldiers hold and dig in, others wait this turn; in a city, let it choose for itself |
| L | Q | Menu: your realm, the world, cities, rivals, wonders, rule and help |
| Start | Return | End the turn at once, at any time |

With several players, the next one presses A when they are ready, on their own
controller or on the first. Peace between two players needs a yes from both.

Units only move when you press A, so a slip of the stick costs nothing. Point at an
enemy to see your chances, then A attacks. Land units can walk past your own
people, but not stop on them. Walk onto a galley to board it; point the galley at
the shore and press A to land. Soldiers who win fights become veterans.

## Build it

You need Docker. The first command takes several minutes, but only once.

    docker build -t n64-dev n64-tools/docker
    ./n64 make -C game              # makes game/game.z64

The rules make no N64 calls, so they can be tested without an emulator:

    make -C game -j4 test           # rules, rivals, saves and screens, on a Mac
    ./n64 make -C game -j4 memcheck # the same, looking for memory mistakes
    game/tools/tests.sh             # all the tests at once, in half a minute
    game/tools/balance.sh           # who wins, and how, when rivals play each other
    game/tools/peoples.sh           # how differently the twelve peoples play
    game/tools/match.sh             # do they play better than in the last commit?
    game/tools/n64check.sh          # builds and tries everything on the N64 side, in 10 minutes
    game/tools/read_save.sh <save>  # how the games in a save from a cartridge are going
    game/tools/to_cart.sh <md5>     # puts it on a SummerCart64, and keeps the old one and the saves

Each of them says at its top what else it can do. They are made for a Mac. `make -C game league GAMES=200`
tells more about the games than `balance.sh` does, down to when each idea is learned.

To see what a change does to the speed, build the benchmark and run it in Ares. It
plays the same three worlds every time and writes its timings to the log:

    ./n64 make -C game AUTOPLAY=1 BENCH=1
    ./play game-auto-bench

`HINTS=1` instead of `BENCH=1` makes one that begins a game with the hints on.
`SIGHTS=1` instead of `BENCH=1` (with `MENUS=1` for only the menu) makes one that plays itself and stops to photograph a
village, a camp, a raider, a great person, a caravan, a wonder, the governments and a fort. With
`ISLANDS=1` as well, it also looks for a galleon and an ironclad. `CONTINENTS=1` plays on continents.

## Find your way around

| Where | What |
|---|---|
| `game/src/rules/` | The whole game: map, cities, units, combat, rivals (`ai*.c`, starting from `ai.c`; the numbers they judge by are all in `ai_numbers.h`) |
| `game/src/rules/rules.h` | The numbers worth tuning |
| `game/src/view/` | What the player sees and does: menus, map drawing, saves |
| `game/src/n64/`, `game/src/main.c` | The parts that talk to the console |
| `game/tests/` | Tests for all of it |
| `game/tools/` | Tests, balance, new rivals against old, checks on the N64 side and the way to the cartridge: see "Build it" above |
| `n64-tools/` | The toolchain, and what runs the game in Ares and puts it on a cartridge. It is a copy of tools that several games share, so changes belong there and not here |
| `game/art/`, `game/sound/` | Scripts that make every picture and sound (Pillow, NumPy) |
| `docs/manual/` | The manual: `manual.md` has the words, `make_manual.py` makes the PDF |
| `docs/superpowers/specs/` | How the game was designed, and what balancing found |

Rivals think a little in every frame, so the picture keeps moving on their turn. The map
is drawn by `game/src/n64/drawlist.c`, which writes the graphics chip's commands itself:
one library call for each of a few hundred pictures took too long.

Built together with [Claude Code](https://claude.com/claude-code).
