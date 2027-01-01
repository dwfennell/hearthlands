#!/bin/bash
# Do the rivals play better than they did? Two of today's meet two of an older version, over many games.
#   [WORLDS="0 1 4"] [LEVEL=1] [FIRST=1] tools/match.sh [git version: HEAD] [games on each kind of world: 180] [games at once: 6]
# The worlds are numbered as in worlds.h: 2, 3 and 5 are the large ones.
# LEVEL is the difficulty: 0 Gentle, 1 Fair, 2 Hard. FIRST is the first map.
# 50% means no better. With 180 games on each, a result within 4 points of that says nothing. Before
# believing one, run about 400 on each with a FIRST that was not used while trying things out.
set -e
cd "$(dirname "$0")/.."
ref=${1:-HEAD} games=${2:-180} jobs=${3:-6}
out=build/match; rm -rf $out; mkdir -p $out/old $out/runs
for f in $(git ls-tree --name-only "$ref" src/rules/ | grep -E '/(ai(_[a-z]+)?|aim)\.[ch]$'); do git show "$ref:./$f" > $out/old/$(basename "$f"); done
# Versions before 2026-12-30 declared war without a reason.
sed -i "" -E "s/war_declare\(g, ([a-z]+), ([a-z]+)\)/war_declare(g, \1, \2, 0)/" $out/old/*.c
flags="-std=gnu17 -O2 -w -Isrc -Isrc/rules"
for f in $out/old/*.c; do /usr/bin/cc $flags -Dai_start=old_ai_start -Dai_step=old_ai_step -c "$f" -o "${f%.c}.o"; done
# Hide everything else in the old ones, so that the two do not mix.
ld -r -exported_symbol _old_ai_start -exported_symbol _old_ai_step -o $out/old.o $out/old/*.o
/usr/bin/cc $flags -Dai_start=match_start -Dai_step=match_step -c src/rules/game.c -o $out/game.o
/usr/bin/cc $flags -Isrc -o $out/match tools/match.c $out/old.o $out/game.o $(ls src/rules/*.c | grep -v /game.c) -lm
part=$(((games + 5) / 6))
for world in ${WORLDS:-0 1 4}; do for i in 0 1 2 3 4 5; do echo "$out/match $world $((i * part + ${FIRST:-1})) $part ${LEVEL:-1} > $out/runs/$world-$i"; done; done | xargs -P "$jobs" -I{} sh -c "{}"
cat $out/runs/* | awk '
    BEGIN { split("land conquest exhibition score space league", kind, " "); split("land,islands,large land,large islands,continents,large continents", name, ",") }
    { n[$1] += $2; for (i = 4; i <= 15; i++) { v = $i; side = i > 9; w[$1, side] += v; k[side, (i - 4) % 6 + 1] += v } }
    END {
        for (i = 0; i < 6; i++) if (n[i]) { all += n[i]; won += w[i, 0]; printf "%-16s new wins %.1f%%\n", name[i + 1], 100 * w[i, 0] / n[i] }
        printf "%-16s new wins %.1f%% (+-%.1f) of %d games\n", "all", 100 * won / all, 50 / sqrt(all), all
        for (s = 0; s < 2; s++) { printf "%s:", s ? "old" : "new"; for (i = 1; i <= 6; i++) if (k[s, i]) printf " %s %d", kind[i], k[s, i]; print "" }
    }'
