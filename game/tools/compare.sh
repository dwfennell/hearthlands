#!/usr/bin/env bash
# Runs the rival league with several settings at once. Each argument is one set
# of -D flags; "" means as they are. Usage: GAMES=60 PLAYERS=4 WORLD=1 tools/compare.sh "" "-DTECH_SLOPE=150"
cd "$(dirname "$0")/.." && mkdir -p build/host
n=0
for flags in "$@"; do
    n=$((n + 1))
    rm -f build/host/compare$n.txt build/host/compare$n        # so that a failed run cannot show an old result
    ( /usr/bin/cc -std=gnu17 -O2 $flags -o build/host/compare$n tools/league.c src/rules/*.c &&
      build/host/compare$n "${GAMES:-60}" 1 "${PLAYERS:-4}" "${WORLD:-0}" > build/host/compare$n.txt ) &
done
wait
for i in $(seq 1 $n); do echo "### ${!i:-as is}"; cat build/host/compare$i.txt 2>/dev/null || true; echo; done
for i in $(seq 1 $n); do [ -s build/host/compare$i.txt ] || { echo "FAILED: ${!i:-as is}"; bad=1; }; done
exit ${bad:-0}
