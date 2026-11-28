CC ?= gcc
CFLAGS ?= -O3 -march=native -std=c11 -Wall -Wextra
LUA_VER ?= 5.4.7

wu3d: wu3d.c
	$(CC) $(CFLAGS) -o wu3d wu3d.c -lm

host: wuapi.c wu3d.c
	sh scripts/fetch_lua.sh third_party
	$(CC) $(CFLAGS) -Ithird_party/lua-$(LUA_VER)/src -o wu3d_host wuapi.c \
		third_party/lua-$(LUA_VER)/src/liblua.a -lm -ldl

run: wu3d
	./wu3d

example: host
	./wu3d_host examples/hello.lua /tmp/hello.ppm

clean:
	rm -f wu3d wu3d_host

.PHONY: run example clean
