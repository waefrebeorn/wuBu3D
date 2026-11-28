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
if [ ! -d WET ]; then
    if [ -n "$TOKEN" ]; then
        git clone -q --depth 1 "https://x:$TOKEN@github.com/waefrebeorn/WET.git" WET
    else
        git clone -q --depth 1 "https://github.com/waefrebeorn/WET.git" WET
    fi
fi
[ -d Wua/src ] || { echo "fetch_wet: run scripts/fetch_wua.sh first (WET needs Wua)" >&2; exit 1; }
rm -rf WET/externals/wua
mkdir -p WET/externals
ln -s ../../Wua WET/externals/wua
echo "wet ready: $(ls WET/*.c | wc -l) framework units, Lua from ../Wua"
