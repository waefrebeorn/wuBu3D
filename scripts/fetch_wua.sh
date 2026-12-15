#!/bin/sh
# Build Wua (slerm-Lua, github.com/waefrebeorn/Wua) next to the engine and leave its objects for linking.
# Wua is the scripting substrate of the ~WuBu~ world space, so this is a sibling repo, not a vendored
# third-party runtime: we link the user's own C11 Lua, never lua.org.
set -e
DEST=${1:-third_party}
TOKEN=${GH_TOKEN:-}
mkdir -p "$DEST"
cd "$DEST"
if [ ! -d Wua/src ]; then
    if [ -n "$TOKEN" ]; then
        git clone -q --depth 1 "https://${TOKEN}@github.com/waefrebeorn/Wua.git" Wua
    else
        git clone -q --depth 1 "https://github.com/waefrebeorn/Wua.git" Wua
    fi
fi
cd Wua
# build every object: `make` also builds Wua's own test binaries, which is fine and proves the
# runtime is healthy before we link it. Building one object and stopping leaves the rest undefined.
# `make` alone stops at Wua's first target (a single object); `make all` builds the runtime
# POSIX popen/fileno/pclose are hidden by -std=c11 unless the feature macro is set; without it
# GCC 14 turns the implicit declarations into errors in the host build.
make -s all CFLAGS="-std=c11 -O2 -Wall -Wextra -MMD -MP -ffp-contract=off -Isrc -Ithirdparty/wubuhive/include -D_POSIX_C_SOURCE=200809L"
n=$(ls src/*.o 2>/dev/null | wc -l)
[ "$n" -ge 8 ] || { echo "expected the whole Wua runtime, got $n objects" >&2; exit 1; }
echo "wua ready: $n objects in $DEST/Wua/src"
