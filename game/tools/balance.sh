#!/bin/bash
# How often each people and each way to win comes out on top, over many games between rivals.
#   [LEVEL=1] [GAMES=300] [FIRST=1] [JOBS=12] [WORLDS="0 1 4"] tools/balance.sh ["name|edit;edit"]...
# LEVEL is the difficulty: 0 Gentle, 1 Fair, 2 Hard. WORLDS are numbered as in worlds.h: 2, 3 and 5 are the large ones.
# GAMES is for each world, FIRST the first map.
# An edit is a sed command, tried on copies of rules.h and the rivals' files. Without one, the game as it is:
#   tools/balance.sh "now|" "slower|s/(define TECH_SLOPE) .*/\1 150/"
# A people plays about a third of the games, so with 900 games its share is good to about 3 points.
# See whether a difference comes back with another FIRST before believing it.
cd "$(dirname "$0")/.." || exit 1
out=build/balance parts=6 games=$(((${GAMES:-300} + 5) / 6)) first=${FIRST:-1}
rm -rf $out; mkdir -p $out
[ $# -gt 0 ] || set -- "now|"
for v in "$@"; do
    name=${v%%|*} copy=$out/${v%%|*}
    mkdir -p "$copy/game/tools"; cp -R src "$copy/game/src"; cp tools/league.c tools/worlds.h "$copy/game/tools"
    edits=(); [[ $v == *"|"* ]] && IFS=';' read -ra edits <<< "${v#*|}"
    for e in "${edits[@]}"; do
        before=$(cat "$copy"/game/src/rules/*.[ch] | cksum)
        sed -i '' -E "$e" "$copy"/game/src/rules/rules.h "$copy"/game/src/rules/ai*.[ch]
        [ "$before" != "$(cat "$copy"/game/src/rules/*.[ch] | cksum)" ] || { echo "$name: nothing changed by $e"; exit 1; }
    done
    /usr/bin/cc -std=gnu17 -O3 -w -o "$copy/league" "$copy/game/tools/league.c" "$copy"/game/src/rules/*.c -lm || exit 1
    for w in ${WORLDS:-0 1 4}; do for ((i = 0; i < parts; i++)); do echo "'$copy/league' $games $((first + i * games)) 4 $w ${LEVEL:-1} > '$copy/$w-$i.txt'"; done; done >> $out/jobs
done
tr '\n' '\0' < $out/jobs | xargs -0 -P "${JOBS:-12}" -n 1 sh -c || exit 1
for v in "$@"; do python3 tools/balance.py "${v%%|*}" $out/"${v%%|*}"/*.txt || exit 1; done
