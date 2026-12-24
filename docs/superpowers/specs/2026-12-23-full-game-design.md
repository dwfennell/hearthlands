# Hearthlands, the full game: design

The user asked (2026-12-23) for a fun, balanced game with units, workers,
buildings and enemy AI, gave Claude every design call, and asked for a demo
artifact kept up to date. Testing stays in Ares. This replaces the "no rivals,
no combat, no technology" non-goals of the 2026-12-22 design; everything else
there still holds, above all: **watching cities spread is the point**.

## What makes it Hearthlands and not a Civ copy
- Land is won by spreading. **Dominion** (holding half or more of the land) wins.
- War happens on the city itself. An enemy standing on an outer tile burns it
  down a step each turn, and the city regrows when the enemy is driven off.
- A city falls only when its center does.

## Players
Up to 4: one human, up to 3 rivals. The world is one landmass, or islands: a
home for each player around a small free one. Each has two settlers, a warrior
and a scout. Wins: Dominion, Conquest (every capital), the Great
Exhibition (a wonder after the last technology), or highest score at turn 200.

## Units
One soldier and one civilian per tile. Attack, defense, moves, range and cost
are in rules.h. Fights are up to ten rounds; each round someone loses 2 of 10
health, with chances set by strength. The odds are shown before attacking.
Forest, hills, rivers, houses, walls and digging in help the defender. Ranged
units hit from 2 tiles and take nothing back. Every city has a militia.

## Boats
Galleys (Sailing) carry four land units and cannot fight back. War Galleys
(Navigation) and Frigates (Metallurgy) fight at sea; a Frigate also shells the
shore from two tiles away. Cities with a coast make them. A land unit on a sea
tile is aboard the boat there: it rides along, cannot act, and drowns with it.
Boarding and landing each end a unit's move, so an army ashore can be hit before
it strikes. Swords do not reach across the shoreline; bows and guns do.

Rivals explore by sea, settle new land, and gather an army at a port, wait for
enough of it to be aboard, and land near their target.

## Saving

Three slots, saved after every turn, in the ordinary 32 KB of save memory. A game
is 21 KB in memory; packed (`view/pack.c`) the largest of 60 whole games was 3.2 KB.
So each slot keeps two copies and overwrites the older one, and switching off in
the middle of a save costs at most a turn. A game saved before there were slots
becomes the first. New fields go at the end of a struct, and older saves then
still open.

A new game takes an empty slot; with none left, the title asks which to replace.

## Workers
One action, Improve, whose result depends on the land: farm, mine, lumber camp
or fishery. Also roads. Workers can run themselves. A spreading city paves over
its own farms, which is the central tension.

## Cities
Production builds units and buildings. Trade splits into gold and science.
Gold pays upkeep and can finish a build at once. Any city can run itself.
Contentment and aqueduct limits as in the first design.

## Rivals
They follow the player's rules on Normal: same costs, same fog, no free units.
Gentle and Hard only change their income, and all of them earn less among islands. Four temperaments. Each turn a rival:
1. sizes up the land, threats and everyone's strength,
2. picks a stance: expand, build, prepare, attack or defend,
3. runs each city, then each unit.
Work is cut into small steps, a few per frame, so the picture keeps moving.
Everyone turns on a player who is close to winning.

## Not in this version
Trading between players, hot-seat play.

## As built (2026-12-23)

Numbers settled by playing rivals against each other, 100 to 200 games at a time:

- Games end around turn 170: about 38% by Dominion, 45% by the Great
  Exhibition, 16% on score and 1% by Conquest.
- Conquest means holding every capital, the first city each people founded.
  As "last one standing" it never happened in any test. A simple player that
  wants nothing else now manages it in 42, 15 and 4% of Gentle games against
  one, two and three rivals.
- Each player may have 120 units, whoever else is left, so knocking someone out
  makes no room for more. The list holds 480. Upkeep is the real limit: with
  four rivals playing, someone is at 120 in about 4% of turns. A rival that
  only spams soldiers wins 20% of its games, against 22% when it plays normally.
- Every temperament wins 21 to 30% of its games (25% is fair).
- A player as good as a rival wins about 60% on Gentle, 23% on Fair and 3 to 6% on Hard.
- No rival declares war on a person before turn 50, 30 or 15 (Gentle, Fair,
  Hard). A person who declares war first gets no such protection.
- With no gold and no soldiers left to let go, buildings are sold.
- The Great Exhibition costs 1500, cannot be bought, and is announced to
  everyone. Playing alone ends with it too, or with the score at turn 200.
- A rival's turn is cut into pieces of at most 35 ms, about 7 ms a frame, so
  the picture and music keep going. Drawing takes about 7 ms of 16.
- Among islands, 200 games: 4% Dominion, 44% Exhibition, 52% on score. About 5
  cities a game are taken from the sea and 26 boats sunk. Temperaments win 16 to
  31%. Wars there are driven less by temper, because a fierce people that fought
  across the sea all game fell behind the builders.
- A player as good as a rival wins 39, 26 and 8% among islands.
- On score, a discovery is worth 16 points, a person 2 and a tile 1.

### Speed (2026-12-24)

Routes were most of a rival's turn. Each tile is now looked up once for a search,
and a search for one unit stops when it reaches that unit (`path_for`). Among
islands, the longest piece of a rival's turn went from 31 ms to 20 ms and a unit's
average from 3.1 ms to 1.7 ms. 40 whole games play out exactly as before. The
longest pieces left are the plans for the sea. The game takes 0.8 MB of the
console's 4 MB.

### Peoples and the setup screen (2026-12-24)

Each people has a temperament (only used when a rival plays them) and one bonus
(for anyone): Ashfolk attack +20%, Tidewardens gold +7%, Oakholders science +10%,
Stonekin production +10%, Sunfielders dig a turn faster, Frostmere defense +35%.
Wins over 2400 games on fresh maps, where 25% is fair (give or take 2):

| | Ashfolk | Tidewardens | Oakholders | Stonekin | Sunfielders | Frostmere |
|---|---|---|---|---|---|---|
| One land | 25% | 25% | 23% | 28% | 23% | 27% |
| Islands | 23% | 24% | 28% | 25% | 25% | 24% |

Frostmere first won too little and Sunfielders too much among islands (30%, 17%).
Sunfielder rivals now care less for science and are bolder; Frostmere rivals found
more cities and fight a little less, and their defense bonus went from 25% to 35%.

Then Ashfolk (weak among islands) got rivals keen on science, and the gold, science
and production bonuses came down from 10, 15 and 15%. Settings that looked best in
600 games often did not hold up on fresh maps: confirm with 1000 or more.

A stand-in player as good as a rival wins 57/22/4% on Gentle/Fair/Hard on one land,
and 36/22/10% on islands. Games from before peoples play on without a bonus.

### Several players (2026-12-24)

Four seats, people first, then rivals. People move one after another; when all have
moved (`Player_State.moved`), the world does. `Game.now` is the person at the
controller: every screen shows what that player knows, so nothing else in the view
needs to know that there are several. `view/seats.c` holds one `Player` for each and
passes on events, so everyone hears what happened to them while they were away.

- The map is hidden between two people, and while rivals move. Only A goes on, so
  mashing START cannot show the next player's map.
- Whichever controller presses A, their own or the first, plays that turn.
- Peace between people is an offer that waits for the other's turn.
- The fallen get one last look, then sit out.
- The balance between people and rivals has only been measured with one person.
