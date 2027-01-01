#!/bin/bash
# Tells how the games in a save from a cartridge are going. Needs Docker and Ares.
#   tools/read_save.sh <save>...
# The N64 build itself reads a copy of each, as saves have the N64's byte order. The saves stay as they are.
saves=(); for f in "$@"; do [ -f "$f" ] || { echo "no save $f"; exit 1; }; saves+=("$(cd "$(dirname "$f")" && pwd)/$(basename "$f")"); done
cd "$(dirname "$0")/../.." || exit 1
./n64 make -j8 -C game AUTOPLAY=1 REPORT=1 > game/build/report.log 2>&1 || { grep error game/build/report.log; exit 1; }
for f in "${saves[@]}"; do
    cp "$f" game/game-auto-report.ram
    ARES_MUTE=true ARES_DEFOCUS=Allow ./play game-auto-report > game/build/report.txt 2>&1 & ares=$!
    for ((i = 0; i < 30; i++)); do sleep 1; grep -aqE "REPORT END|assert|xception" game/build/report.txt && break; kill -0 $ares 2>/dev/null || break; done
    kill $ares 2>/dev/null; wait $ares 2>/dev/null
    echo "== $f"
    grep -aqE "REPORT END" game/build/report.txt || echo "IT DID NOT FINISH"
    grep -aoE "REPORT .*" game/build/report.txt | grep -v "^REPORT END" | cut -c8-
done
rm -f game/game-auto-report.ram
