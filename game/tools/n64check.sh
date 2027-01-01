#!/bin/bash
# Everything to look at on the N64 build before it goes on a cartridge. Takes about 10 minutes. Needs Docker and Ares.
#   tools/n64check.sh
# It builds the game and the copies that play themselves, runs those without sound, looks for memory mistakes in the
# tests, and times the benchmark. Look at the pictures in game/build/n64check yourself: it only notices crashes.
cd "$(dirname "$0")/../.." || exit 1
out=game/build/n64check bad=0
rm -rf $out; mkdir -p $out
build() { ./n64 make -j8 -C game "$@" >> $out/build.log 2>&1 || { echo "ROM BUILD FAILED: $*"; grep -E "error" $out/build.log | head; exit 1; }; }
build; build AUTOPLAY=1 SIGHTS=1; build AUTOPLAY=1 MOVES=1; build AUTOPLAY=1; build AUTOPLAY=1 TOUR=1; build AUTOPLAY=1 SIGHTS=1 MENUS=1; build AUTOPLAY=1 BENCH=1
echo "built game/game.z64: $(md5 -q game/game.z64)"

# watch <rom> <seconds>: until then, or until the log says it is done. Stops only the copy of Ares that it started.
watch() {
    local log=$out/$1.log
    ARES_MUTE=true ARES_DEFOCUS=Allow ./play "$1" > "$log" 2>&1 & local ares=$!
    for ((i = 0; i < $2; i++)); do sleep 1; grep -aqE "BENCH done|assert|xception" "$log" && break; kill -0 $ares 2>/dev/null || break; done
    kill $ares 2>/dev/null; wait $ares 2>/dev/null
    python3 game/tools/shots.py "$log" "$out/$1" > /dev/null
    if grep -aqiE "assert|exception" "$log"; then echo "CRASHED $1"; elif ! grep -aqE "^(turn=|BENCH)" "$log"; then echo "NEVER RAN $1"; else echo "ran $1"; fi
}
memory() {
    ./n64 sh -c 'cd game; T=$(ls tests/test_*.c | sed "s#tests/##; s#\.c##"); make -j6 HOST=build/memcheck CHECKS=address,undefined $(printf "build/memcheck/%s " $T) > /dev/null || exit 1
        printf "%s\n" $T | xargs -P5 -I{} sh -c "build/memcheck/{} > build/memcheck/{}.log 2>&1 && echo ok {} || echo BAD {}"' > $out/memory.log 2>&1 || echo "BAD build" >> $out/memory.log
    echo "memory: $(grep -c "^ok" $out/memory.log) suites without mistakes of $(ls game/tests/test_*.c | wc -l | tr -d ' ')"; grep "^BAD" $out/memory.log
}
{
    memory &
    watch game-auto-sights 310 & watch game-auto-moves 104 & watch game-auto 175 & watch game-auto-tour 72 &
    wait
    watch game-auto-sights-menus 200
    watch game-auto-bench 180                       # alone, so that nothing else slows it down
} | tee $out/result.txt
grep -a "^BENCH" $out/game-auto-bench.log
grep -a "BENCH done" $out/game-auto-bench.log > /dev/null || { echo "THE BENCHMARK DID NOT FINISH"; bad=1; }
grep -qE "CRASHED|NEVER RAN|^BAD" $out/result.txt && bad=1
[ "$(grep -c "^ok" $out/memory.log)" = "$(ls game/tests/test_*.c | wc -l | tr -d ' ')" ] || bad=1
[ $bad = 0 ] && echo "ALL GOOD" || echo "SOMETHING IS WRONG"
exit $bad
