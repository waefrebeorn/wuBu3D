#!/bin/sh
# Build Wua (slerm-Lua, github.com/waefrebeorn/Wua) next to the engine and leave its objects for linking.
# Wua is the scripting substrate of the ~WuBu~ world space, so this is a sibling repo, not a vendored
# third-party runtime: we link the user's own C11 Lua, never lua.org.
set -e
DEST=${1:-third_party}
TOKEN=${GH_TOKEN:-}
mkdir -p "$DEST"
cd "$DEST"
# PINNED. Unpinned main is not buildable on Linux as of 2026-12-16 (wb_lv_host.c includes <direct.h>)
# and `make check` on a fresh clone failed at the WET link. A known-good commit is part of the build
# contract; bump this only with a green `make check` on the new commit. Override with WUA_PIN=... .
WUA_PIN=${WUA_PIN:-9fd2abad23a84e4fb91e4901e7484e7fe8dbd131}
if [ ! -d Wua/src ]; then
    if [ -n "$TOKEN" ]; then
        URL="https://${TOKEN}@github.com/waefrebeorn/Wua.git"
    else
        URL="https://github.com/waefrebeorn/Wua.git"
    fi
    git init -q Wua
    git -C Wua remote add origin "$URL"
    git -C Wua fetch -q --depth 1 origin "$WUA_PIN"
    git -C Wua checkout -q FETCH_HEAD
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
