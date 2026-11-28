#!/bin/sh
# Fetch and build the Lua 5.4 static library the host links against.
# Lua is vendored at build time rather than committed: it is 500 KB of source we did not write, and
# SLERM is about our own code being ours — the scripting runtime is a dependency, named and fetched.
set -e
VER=${LUA_VER:-5.4.7}
DEST=${1:-third_party}
mkdir -p "$DEST"
cd "$DEST"
if [ ! -f "lua-$VER/src/liblua.a" ]; then
    [ -f "lua-$VER.tar.gz" ] || curl -fsSL -o "lua-$VER.tar.gz" "https://www.lua.org/ftp/lua-$VER.tar.gz"
    tar xzf "lua-$VER.tar.gz"
    ( cd "lua-$VER" && make -s linux MYCFLAGS="-fPIC" )
fi
echo "lua ready: $DEST/lua-$VER/src/liblua.a"
