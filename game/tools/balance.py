#!/usr/bin/env python3
"""Adds up what several runs of league.c say. Used by balance.sh: balance.py <name> <files>"""
import re
import sys
from collections import Counter, defaultdict

name, files = sys.argv[1], sys.argv[2:]
WORLDS = {"0": "one land", "1": "islands", "2": "large land", "3": "large isles", "4": "continents", "5": "large conts"}
ways, by_world = Counter(), defaultdict(Counter)
peoples, turns, each = defaultdict(list), [], defaultdict(list)
for path in files:
    text, world = open(path).read(), path.rsplit("/", 1)[1].split("-")[0]
    games = re.search(r"games:(.*) median end turn (\d+)", text)
    turns.append(int(games[2]))
    for way, n in re.findall(r"([a-zA-Z]+) (\d+)", games[1]):
        ways[way] += int(n)
        by_world[world][way] += int(n)
    for people, share in re.findall(r"(\w+) (\d+)%", re.search(r"^wins:(.*)", text, re.M)[1]):
        peoples[people].append(int(share))
    for n, what in re.findall(r"([\d.]+) (wars|peaces|fights|captures)", re.search(r"^each game:(.*)", text, re.M)[1]):
        each[what].append(float(n))

mean = lambda values: sum(values) / len(values)
share = lambda count: "  ".join(f"{way} {100 * n / sum(count.values()):.0f}%" for way, n in count.items())
print(f"=== {name}: {sum(ways.values())} games, which mostly end around turn {min(turns)} to {max(turns)}")
print("won by      ", share(ways))
for world, count in sorted(by_world.items()):
    print(f"  {WORLDS[world]:<12}{share(count)}")
print("peoples win", "  ".join(f"{p} {mean(v):.0f}%" for p, v in peoples.items()))
print("each game  ", "  ".join(f"{mean(v):.1f} {what}" for what, v in each.items()))
