#!/bin/bash
# How differently do the twelve peoples play? Cities, land, army, wars and more for each, and how often a simple
# classifier guesses the people from how it played. Needs NumPy.
#   [LEVEL=1] [GAMES=360] [FIRST=1] [JOBS=12] [WORLDS="0 1 4"] tools/peoples.sh
# GAMES is for each world. By chance, one guess in twelve is right (8.3%). To compare with an older version, run this
# there on the same maps. A difference in wins under about 5 points may be chance with 1,000 games.
cd "$(dirname "$0")/.." || exit 1
out=build/peoples parts=6 games=$(((${GAMES:-360} + 5) / 6))
rm -rf $out; mkdir -p $out
/usr/bin/cc -std=gnu17 -O3 -w -Isrc -Isrc/rules -Itools -o $out/run tools/peoples.c src/rules/*.c -lm || exit 1
for w in ${WORLDS:-0 1 4}; do for ((i = 0; i < parts; i++)); do
    echo "perl -e 'alarm 500; exec @ARGV' $out/run $games $((${FIRST:-1} + i * games)) $w ${LEVEL:-1} > $out/$w-$i.csv"
done; done | tr '\n' '\0' | xargs -0 -P "${JOBS:-12}" -n 1 sh -c || exit 1
python3 tools/peoples.py $out
