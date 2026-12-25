#!/bin/sh
# Build .WET (the WPF-style applet framework) next to the engine, with Wua as its Lua.
#
# WET expects Wua at externals/wua (its own submodule). This links the sibling checkout that fetch_wua.sh already
# made, so the tree has ONE Lua, not two — two copies of a VM in the same build is how link errors that look like
# ghosts happen.
set -e
DEST=${1:-third_party}
TOKEN=${GH_TOKEN:-}
mkdir -p "$DEST"
cd "$DEST"
# PINNED. WET main has since split wet_controls*.c / wet_cil*.c into files the Makefile's link line
# does not name, so an unpinned clone fails to link wu3d_wet. Pin the commit this Makefile builds.
# Override with WET_PIN=... ; bump only with a green `make check` on the new commit.
WET_PIN=${WET_PIN:-8c6c5e3f3b86129ff125b98ef97c4759af99f14e}
if [ ! -d WET ]; then
    if [ -n "$TOKEN" ]; then
        URL="https://x:$TOKEN@github.com/waefrebeorn/WET.git"
    else
        URL="https://github.com/waefrebeorn/WET.git"
    fi
    git init -q WET
    git -C WET remote add origin "$URL"
    git -C WET fetch -q --depth 1 origin "$WET_PIN"
    git -C WET checkout -q FETCH_HEAD
fi
[ -d Wua/src ] || { echo "fetch_wet: run scripts/fetch_wua.sh first (WET needs Wua)" >&2; exit 1; }
rm -rf WET/externals/wua
mkdir -p WET/externals
ln -s ../../Wua WET/externals/wua
echo "wet ready: $(ls WET/*.c | wc -l) framework units, Lua from ../Wua"
