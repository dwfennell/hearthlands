#!/bin/bash
# Puts game/game.z64 on a SummerCart64 that is plugged in, in place of the Posterity.z64 that is there.
#   tools/to_cart.sh <its md5, so that it is the file you meant>
# It first copies the old game and every save to tools/sc64, and reads the new one back to compare. It writes
# nothing else on the card. It needs sc64deployer in tools/sc64, from https://github.com/Polprzewodnikowy/SummerCart64
cd "$(dirname "$0")/../.." || exit 1
deployer=tools/sc64/sc64deployer rom=game/game.z64 kept=tools/sc64/backup-$(date +%Y-%m-%d-%H%M%S)
stop() { echo "STOP: $*"; exit 1; }
[ -x $deployer ] || stop "no $deployer"
[ -n "$1" ] && [ "$(md5 -q $rom)" = "$1" ] || stop "the game file is not the expected one"
pgrep -x sc64deployer > /dev/null && stop "someone else is using the cart"
$deployer list | grep -q SC64 || stop "no cart"
$deployer sd stat /Posterity.z64 > /dev/null || stop "no Posterity on this card"
mkdir -p "$kept/saves" || exit 1
$deployer sd download /Posterity.z64 "$kept/Posterity.z64" > /dev/null || stop "could not back up the old game"
list=$($deployer sd ls /saves) || stop "could not list the saves"
n=0
while IFS= read -r line; do
    case "$line" in f*) ;; *) continue ;; esac
    f=${line#*| }; f=${f#/}; case "$f" in ._*) continue ;; esac
    $deployer sd download "/saves/$f" "$kept/saves/$f" > /dev/null < /dev/null || stop "could not back up $f"
    n=$((n + 1))
done <<< "$list"
echo "backed up the old game ($(md5 -q "$kept/Posterity.z64")) and $n saves in $kept"
$deployer sd upload $rom /Posterity.z64 || stop "the copy failed; the old game is in $kept"
$deployer sd download /Posterity.z64 "$kept/check.z64" > /dev/null || stop "could not read it back"
cmp $rom "$kept/check.z64" || stop "the copy differs; the old game is in $kept"
rm "$kept/check.z64"
if [ -f "$kept/saves/Posterity.sav" ]; then
    $deployer sd download /saves/Posterity.sav "$kept/check.sav" > /dev/null && cmp "$kept/check.sav" "$kept/saves/Posterity.sav" || stop "the save changed; the old one is in $kept"
    rm "$kept/check.sav"
fi
echo "ON THE CART AND IDENTICAL: $1"
