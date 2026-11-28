CC ?= gcc
CFLAGS ?= -O3 -march=native -std=c11 -Wall -Wextra
WUA ?= third_party/Wua
OBJ = build
SRC = $(wildcard src/wu_*.c)
OBJS = $(patsubst src/%.c,$(OBJ)/%.o,$(SRC))

# The engine is 18 modules, each with its own header. A change to wu_shade.c recompiles wu_shade.c.
# There is no single translation unit to rebuild, which is the point: measured 0.10 s to rebuild one
# module against 1.74 s to rebuild the monolith this used to be.
wu3d: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) -lm -lpthread

$(OBJ)/%.o: src/%.c | $(OBJ)
	$(CC) $(CFLAGS) -Isrc -c $< -o $@

$(OBJ):
	mkdir -p $(OBJ)

# wu3d_host links the engine into the Lua/.WET host ABI
host: $(OBJS) wuapi.c
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -o wu3d_host wuapi.c $(OBJS) $(WUA)/src/*.o -lm

run: wu3d
	./wu3d

example: host
	./wu3d_host examples/hello.lua /tmp/hello.ppm

# Regenerate src/ from the historical single-TU file. Only meaningful if that file is present; it was
# removed from the tree because keeping it meant two copies of every function. `git show <old>:wu3d.c`
# recovers it if the split ever needs to be re-derived.
regenerate:
	python3 tools/split_monolith.py --check
	python3 tools/split_monolith.py

clean:
	rm -rf $(OBJ) wu3d wu3d_host

.PHONY: run example clean regenerate
