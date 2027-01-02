#!/bin/bash
# Puts game/game.z64 on a SummerCart64 that is plugged in, in place of the Posterity.z64 that is there.
#   tools/to_cart.sh <its md5, so that it is the file you meant>
# It first copies the old game and every save to tools/sc64, and reads the new one back to compare. It writes
# nothing else on the card. n64-tools/cart does the work, and says where it looks for sc64deployer.
cd "$(dirname "$0")/../.." || exit 1
export N64_KEPT=tools/sc64
[ -n "$SC64_DEPLOYER" ] || export SC64_DEPLOYER=tools/sc64/sc64deployer
exec n64-tools/cart put game/game.z64 Posterity "$1"
