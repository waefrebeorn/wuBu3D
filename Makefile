CC ?= gcc
CFLAGS ?= -O3 -march=native -std=c11 -Wall -Wextra
WUA ?= third_party/Wua

wu3d: wu3d.c
	$(CC) $(CFLAGS) -o wu3d wu3d.c -lm -lpthread

host: wuapi.c wu3d.c
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -I$(WUA)/src -o wu3d_host wuapi.c $(WUA)/src/*.o -lm

run: wu3d
	./wu3d

example: host
	./wu3d_host examples/hello.lua /tmp/hello.ppm

clean:
	rm -f wu3d wu3d_host

.PHONY: run example clean
