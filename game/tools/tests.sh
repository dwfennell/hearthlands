#!/bin/bash
# Builds and runs every test at once: the same as "make test", but in about half a minute.
#   tools/tests.sh [suites at once: 6]
cd "$(dirname "$0")/.." || exit 1
jobs=${1:-6} out=build/tests
rm -rf $out; mkdir -p $out
suites=$(ls tests/test_*.c | sed 's#tests/##; s#\.c$##')
make -k -j"$jobs" $(printf 'build/host/%s ' $suites) > $out/build.log 2>&1 || { grep -E "error:|warning:" $out/build.log | sort -u | head -20; echo "BUILD FAILED"; exit 1; }
# One that crashes prints no total, so it has to say so itself.
printf '%s\n' $suites | xargs -P "$jobs" -I{} sh -c "build/host/{} > $out/{} 2>&1; grep -q ' passed, ' $out/{} || echo 'CRASHED {}' >> $out/{}"
grep -hE "^FAIL|^CRASHED|tests/.*:[0-9]+|runtime error" $out/test_* | head -40
cat $out/test_* | awk '/ passed, / { p += $1; f += $3; n++ } /^CRASHED/ { c++ } END { print p + 0 " passed, " f + 0 " failed in " n + 0 " suites" (c ? ", " c " crashed" : ""); exit f + c > 0 }'
