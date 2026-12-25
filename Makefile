# ccache: when it is installed, wrap the default gcc/cc so objects survive `clean` and repeated builds.
# Measured on this repo (118 objects, make -j4 wu3d): clean build 7.67 s -> 0.94 s warm, and a one-file
# rebuild 1.63 s -> 0.75 s (now link-dominated). CCACHE=0 opts out; an explicit CC=clang is left alone.
ifneq ($(CCACHE),0)
ifeq ($(filter-out gcc cc,$(if $(CC),$(CC),gcc)),)
CC := $(if $(shell command -v ccache 2>/dev/null),ccache )$(if $(CC),$(CC),gcc)
endif
endif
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
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(WWW_SRC) -lm -lpthread

# -MMD -MP: without generated header dependencies, changing a header rebuilt nothing and a stale object
# hid a broken call site until a clean clone failed. That is exactly what happened with shade_tri_x's alpha
# parameter, so the dependency files are not optional here.
$(OBJ)/%.o: src/%.c | $(OBJ)
	$(CC) $(CFLAGS) -Isrc -MMD -MP -c $< -o $@

-include $(OBJS:.o=.d)

$(OBJ):
	mkdir -p $(OBJ)

# wu3d_host links the engine into the Lua/.WET host ABI. It owns main(), so wu_main.o (the demo's
# entry point) must not come along — with it the link is a duplicate-symbol error. The Wua headers live
# under $(WUA)/src, not src/, so the include path is explicit.
# Two exclusions, for the same reason twice: wu_main.o owns main(), and the wu_tests_* objects ARE the test harness —
# a host or a renderer that links them ships the suite inside the product (and collides on the assertion counters).
# libwu3d.so — the ABI as a SHARED LIBRARY, which is what a .NET `DllImport("wu3d")` actually loads. Until now the
# ABI existed only inside the wu3d_host executable, so the P/Invoke declarations in the docs had nothing to bind to.
# The engine objects are built without -fPIC and cannot be linked into a shared object, so the library gets its own
# PIC object tree — the same sources, one flag apart, never hand-written twice.
PICOBJ = build_pic
PIC_SRC = $(filter-out src/wu_main.c $(wildcard src/wu_tests*.c),$(SRC))
PIC_OBJS = $(patsubst src/%.c,$(PICOBJ)/%.o,$(PIC_SRC)) $(PICOBJ)/wua_engine.o $(PICOBJ)/wua_bind.o

$(PICOBJ)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -fPIC -Isrc -I$(WUA)/src -MMD -MP -c $< -o $@

$(PICOBJ)/%.o: wua/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -fPIC -Isrc -Iwua -I$(WUA)/src -MMD -MP -c $< -o $@

# PIC objects need the same generated header deps as the main build: without them a stale PIC object
# compiled against an old struct layout links cleanly and crashes at runtime (abi_gate segfault, 2026-12-08).

# Wua ships prebuilt objects that were compiled without -fPIC, and a non-relocatable object cannot go into a shared
# object (R_X86_64_PC32 against stdout). Same sources, recompiled PIC — six files, and the alternative was to drop
# scripting out of the library to avoid a linker error, which is a worse library.
PIC_WUA_SRC = $(wildcard $(WUA)/src/*.c)
PIC_WUA_OBJS = $(patsubst $(WUA)/src/%.c,$(PICOBJ)/wua/%.o,$(PIC_WUA_SRC))

-include $(PIC_OBJS:.o=.d) $(PIC_WUA_OBJS:.o=.d)
# The hive budget is linked by Wua itself but is not in $(WUA)/src/*.o; the host and the shared
# library both need it, and the library needs a PIC copy (the shipped Wua object is non-PIC).
WUA_HIVE_O = $(WUA)/thirdparty/wubuhive/src/wb_budget.o
WUA_HIVE_PIC_O = $(PICOBJ)/wubuhive/wb_budget.o
$(PICOBJ)/wubuhive/%.o: $(WUA)/thirdparty/wubuhive/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -fPIC -I$(WUA)/thirdparty/wubuhive/include -c $< -o $@

$(PICOBJ)/wua/%.o: $(WUA)/src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -fPIC -Isrc -I$(WUA)/src -I$(WUA)/thirdparty/wubuhive/include -D_POSIX_C_SOURCE=200809L -ffp-contract=off -MMD -MP -c $< -o $@

# `lib` passed on a warm tree and failed on a cold one: PIC_WUA_SRC is a wildcard evaluated when this file is READ, so on
# a fresh checkout it is empty — and the library then links build_pic/wua/*.o that were never scheduled ("cannot find
# build_pic/wua/wb_lv_arena.o") a moment after the fetch recipe ran. Fetching has to happen before the wildcard is
# evaluated, which means one recursive make. Verified from a clean clone: `make check` now builds the library first try.
.PHONY: lib
lib:
	@test -f $(WUA)/src/wb_lv_value.c || sh scripts/fetch_wua.sh third_party
	@$(MAKE) --no-print-directory libwu3d.so

libwu3d.so: $(PIC_OBJS) $(PIC_WUA_OBJS) $(WUA_HIVE_PIC_O)
	sh scripts/fetch_wua.sh third_party
	$(CC) -shared -fPIC -Wl,--version-script=tools/libwu3d.map -o $@ $(PIC_OBJS) $(WWW_SRC) $(PIC_WUA_OBJS) $(WUA_HIVE_PIC_O) -lm

HOST_OBJS = $(filter-out $(OBJ)/wu_main.o,$(OBJS))
SHIP_OBJS = $(filter-out $(OBJ)/wu_main.o $(OBJ)/wu_tests.o $(OBJ)/wu_tests_%.o,$(OBJS))
# WWW_SRC: the www audio stage (wb_atmos and friends) is linked by hand into recipes, not via OBJS
# (src/www/*.c does not match the $(OBJ)/%.o: src/%.c pattern). twobit always named it; every other
# SHIP/HOST/PIC recipe that omitted it failed to link once wu_film.c called wb_atmos (GAPS 81). One
# variable, appended at every such recipe, so the link set cannot drift one target at a time again.
WWW_SRC = $(wildcard src/www/*.c)
host: $(OBJS) wua/wua_engine.c wua/wua_bind.c wua/wua_tests.c wua/wua_main.c
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -Iwua -I$(WUA)/src -o wu3d_host wua/wua_engine.c wua/wua_bind.c \
	      wua/wua_tests.c wua/wua_main.c $(HOST_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

# shadeab: the shader A/B rig. Links tools/shade_old.c — the pre-item-11 shader, frozen as its own TU — next to the
# engine's wu_shade.c, so the two are measured against each other in one process, alternating, with the same linkage.
# It reports PROCESS CPU time, not wall: this container is throttled to a fifth of a core (measured cpu/wall 0.20),
# and a wall-clock benchmark here reports the throttle window.
.PHONY: shadeab
shadeab: $(OBJS) tools/shade_old.c tools/shadeab.c
	$(CC) $(CFLAGS) -Isrc -c tools/shade_old.c -o $(OBJ)/shade_old.o
	$(CC) $(CFLAGS) -Isrc -o shadeab tools/shadeab.c $(OBJ)/shade_old.o $(SHIP_OBJS) $(WWW_SRC) -lm

# fogctl: the item-12 negative control, and the "before" numbers for tools/shadeab.c. Same sources with
# WU_FOG_INLINE=0 (the public entry twice per fogged pixel, libm fmaxf), in its own object directory so the shipped
# objects are untouched. The suite has to FAIL its fog-op checks against this build; a gate that cannot fail is not a gate.
OBJCTL = $(OBJ)/fog0
FOG0_OBJS = $(patsubst src/%.c,$(OBJCTL)/%.o,$(SRC))
SHIP0_OBJS = $(filter-out $(OBJCTL)/wu_main.o $(OBJCTL)/wu_tests.o $(OBJCTL)/wu_tests_%.o,$(FOG0_OBJS))
$(OBJCTL)/%.o: src/%.c | $(OBJCTL)
	$(CC) $(CFLAGS) -DWU_FOG_INLINE=0 -Isrc -MMD -MP -c $< -o $@
$(OBJCTL):
	mkdir -p $(OBJCTL)
.PHONY: fogctl
fogctl: wu3d_fog0 shadeab_fog0
wu3d_fog0: $(FOG0_OBJS)
	$(CC) $(CFLAGS) -DWU_FOG_INLINE=0 -o $@ $(FOG0_OBJS) -lm -lpthread
shadeab_fog0: $(FOG0_OBJS) tools/shade_old.c tools/shadeab.c
	$(CC) $(CFLAGS) -DWU_FOG_INLINE=0 -Isrc -c tools/shade_old.c -o $(OBJCTL)/shade_old.o
	$(CC) $(CFLAGS) -DWU_FOG_INLINE=0 -Isrc -o $@ tools/shadeab.c $(OBJCTL)/shade_old.o $(SHIP0_OBJS) -lm

# fogab: the fog term decomposed, nine variants interleaved in one process (tools/fogab.c).
.PHONY: fogab
# grad16: the 8-bit vs 16-bit gradient measurement behind the "is 16-bit worth it" decision. It had no target, so it
# was a tool nobody could build — dead code in the one directory the module gates do not scan.
grad16: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Dg_pass=g16_pass -Dg_fail=g16_fail -o grad16 tools/grad16.c $(SHIP_OBJS) $(WWW_SRC) -lm

fogab: $(OBJS) tools/fogab.c
	$(CC) $(CFLAGS) -Isrc -o $@ tools/fogab.c $(SHIP_OBJS) $(WWW_SRC) -lm

# shadowab: the shadow term decomposed (tools/shadowab.c) — the sampler chain a no-map pixel used to walk, the
# real lookup's price, and the two forms inside the shipped body, all interleaved in one process.
.PHONY: shadowab
shadowab: $(OBJS) tools/shadowab.c
	$(CC) $(CFLAGS) -Isrc -o $@ tools/shadowab.c $(SHIP_OBJS) $(WWW_SRC) -lm -lpthread

# shadowctl: the item-13 negative control. Same sources with WU_SHADOW_EARLY=0 — a pixel in a frame with no map
# walks shadow_at_n's normal-offset prologue and calls the sampler to be told 1.0f — in its own object directory,
# so the shipped objects are untouched. The suite has to FAIL its sampler-count checks against this build
# (`shade shadow: ... 0 times` reads 4096), and print the before count. A gate that cannot fail is not a gate.
OBJSH = $(OBJ)/shadow0
SHOBJS = $(patsubst src/%.c,$(OBJSH)/%.o,$(SRC))
$(OBJSH)/%.o: src/%.c | $(OBJSH)
	$(CC) $(CFLAGS) -DWU_SHADOW_EARLY=0 -Isrc -MMD -MP -c $< -o $@
$(OBJSH):
	mkdir -p $(OBJSH)
.PHONY: shadowctl
shadowctl: wu3d_shadow0
wu3d_shadow0: $(SHOBJS)
	$(CC) $(CFLAGS) -DWU_SHADOW_EARLY=0 -o $@ $(SHOBJS) $(WWW_SRC) -lm -lpthread

# vecctl: the item-14 negative control. Same sources with WU_SHADOW_VEC=0 — the 3x3 block walks the nine scalar
# taps, the vector path is never entered — in its own object directory, so the shipped objects are untouched. The
# suite has to FAIL its path-count checks against this build (`... 0 (want 4096)` twice) and pass every bit-identity
# check, because the scalar loop is the oracle. A gate about which path ran has to be able to report the other one.
OBJV = $(OBJ)/vec0
VOBJS = $(patsubst src/%.c,$(OBJV)/%.o,$(SRC))
$(OBJV)/%.o: src/%.c | $(OBJV)
	$(CC) $(CFLAGS) -DWU_SHADOW_VEC=0 -Isrc -MMD -MP -c $< -o $@
$(OBJV):
	mkdir -p $(OBJV)
.PHONY: vecctl
vecctl: wu3d_vec0
wu3d_vec0: $(VOBJS)
	$(CC) $(CFLAGS) -DWU_SHADOW_VEC=0 -o $@ $(VOBJS) $(WWW_SRC) -lm -lpthread

# aoctl: the item-15 negative control. WU_AO_NO_NORMAL orients the hemisphere by the VIEW direction instead of the
# surface normal — the mistake a screen-space estimate makes when it has a depth buffer and no normals. On an open
# floor half the hemisphere then points into the floor, every one of those shell points lands behind the depth
# buffer, and the plane that must read exactly 1.000 darkens. The suite has to FAIL its "open plane" check against
# this build and pass it against the shipped one; a gate about orientation has to be able to report the other one.
OBJA = $(OBJ)/ao0
AOBJS = $(patsubst src/%.c,$(OBJA)/%.o,$(SRC))
$(OBJA)/%.o: src/%.c | $(OBJA)
	$(CC) $(CFLAGS) -DWU_AO_NO_NORMAL -Isrc -MMD -MP -c $< -o $@
$(OBJA):
	mkdir -p $(OBJA)
.PHONY: aoctl
aoctl: wu3d_ao0
wu3d_ao0: $(AOBJS)
	$(CC) $(CFLAGS) -DWU_AO_NO_NORMAL -o $@ $(AOBJS) $(WWW_SRC) -lm -lpthread

# skyctl: the item-16 negative control. WU_SKY_NO_RAY makes sky_ray() return the camera's forward direction for every
# pixel — the sky as a flat plate of clear colour, which is exactly what the engine had. The pure-function tests (the
# gradient's endpoints, the disc's solid angle) still pass, because they never go through a ray; the checks that read
# the WRITTEN FRAME — a vertical gradient, a disc that lands where cam_project says — have to fail. A gate about a
# backdrop has to be able to report the thing it replaced.
OBJSKY = $(OBJ)/sky0
SKYOBJS = $(patsubst src/%.c,$(OBJSKY)/%.o,$(SRC))
$(OBJSKY)/%.o: src/%.c | $(OBJSKY)
	$(CC) $(CFLAGS) -DWU_SKY_NO_RAY -Isrc -MMD -MP -c $< -o $@
$(OBJSKY):
	mkdir -p $(OBJSKY)
.PHONY: skyctl
skyctl: wu3d_sky0
wu3d_sky0: $(SKYOBJS)
	$(CC) $(CFLAGS) -DWU_SKY_NO_RAY -o $@ $(SKYOBJS) -lm -lpthread

# skyab: the sky pass alone, gradient vs disc vs halo, at the demo's resolution.
.PHONY: skyab
skyab: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -o skyab tools/skyab.c $(SHIP_OBJS) $(WWW_SRC) -lm

# aoab: the AO pass alone, on an analytic corner, at four sample counts.
.PHONY: aoab
aoab: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -o aoab tools/aoab.c $(SHIP_OBJS) $(WWW_SRC) -lm

# shadebench: shade_pixel alone, no G-buffer and no rasteriser — "is the cost the shader or the buffers".
.PHONY: shadebench
shadebench: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Dg_pass=sb_pass -Dg_fail=sb_fail -o shadebench tools/shadebench.c $(SHIP_OBJS) $(WWW_SRC) -lm

# tilebench: the scene item 6 was judged on, and the raster/shade/fog decomposition.
.PHONY: tilebench
tilebench: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Dg_pass=tb_pass -Dg_fail=tb_fail -o tilebench tools/tilebench.c $(SHIP_OBJS) $(WWW_SRC) -lm -lpthread

# film_lua: the renderer with the edit loadable from a Wua script. Same engine objects, plus the VM, plus the film
# bindings — so `--lua=examples/film.lua` renders the picture from the record the host already renders the sound from.
.PHONY: film_lua
film_lua: $(OBJS) wua/wua_engine.c wua/wua_bind.c
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -Iwua -I$(WUA)/src -DWU_HAVE_WUA -o film_lua $(LUA_HOST_C) \
	      wua/wua_engine.c wua/wua_bind.c $(SHIP_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

# film_lua_nostage: item 26's negative control. The SAME sources with the record's staging compiled out, so the same
# three shots that differ only in their mark render ONE picture — which is what makes the difference the record's.
.PHONY: film_lua_nostage
film_lua_nostage: $(OBJS) wua/wua_engine.c wua/wua_bind.c
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -Iwua -I$(WUA)/src -DWU_HAVE_WUA -DWU_NO_FILM_STAGE -o film_lua_nostage $(LUA_HOST_C) \
	      wua/wua_engine.c wua/wua_bind.c $(SHIP_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

# stage_gate: item 26. A shot says where its cast stands, and the cast's contact patch is part of the body rather than a
# blob at the world origin. Four claims: three shots that differ only in their mark render three different pictures at
# the requested framing; the control (staging compiled out) renders them as ONE picture; a shot with staging off is
# byte-identical across the two builds (zero is a no-op); and the mesh at each mark is the origin mesh translated.
.PHONY: stage_gate
stage_gate: film_lua film_lua_nostage cast_place_probe
	@sh tools/stage_gate.sh ./film_lua ./film_lua_nostage ./cast_place_probe

CAST_OBJS = build/film_cast.o build/film_cast_body.o build/film_cast_pose.o build/film_cast_torso.o
.PHONY: cast_place_probe
cast_place_probe: $(CAST_OBJS) $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o cast_place_probe tools/cast_place_probe.c $(CAST_OBJS) $(SHIP_OBJS) $(WWW_SRC) -lm

# grasp_gate: the solver's own invariants (no penetration, curl only on contact) plus its failure controls.
# grasp_probe --check is numeric; the default mode renders the hand-over-primitives proof frames.
.PHONY: grasp_probe grasp_gate
grasp_probe: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o grasp_probe tools/grasp_probe.c $(filter-out tools/toon.c,$(FILM_HOST_SRCS)) $(SHIP_OBJS) $(WWW_SRC) -lm
grasp_gate: grasp_probe
	@./grasp_probe --check

# dog_gate: the quadruped's paw FK invariants (stance on the ground, support through the gait, folded
# when lying, dangling when carried). dog_probe's default mode renders the five pose stills.
.PHONY: dog_probe dog_gate
dog_probe: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o dog_probe tools/dog_probe.c $(filter-out tools/toon.c,$(FILM_HOST_SRCS)) $(SHIP_OBJS) $(WWW_SRC) -lm
dog_gate: dog_probe
	@./dog_probe --check

# monitor_gate: each painted screen state contains its subject (gray clay viewport, red playhead,
# green export bar, blue upload bar) and the four states differ. Default mode renders the pond stills.
.PHONY: monitor_probe monitor_gate
monitor_probe: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o monitor_probe tools/monitor_probe.c $(filter-out tools/toon.c,$(FILM_HOST_SRCS)) $(SHIP_OBJS) $(WWW_SRC) -lm
monitor_gate: monitor_probe
	@./monitor_probe --check
# underwater_gate: far warm rock shifts teal and loses red through the water column (per-channel
# absorption), the far bed goes murk-teal, and the bubble stream adds pale pixels. Default mode
# renders the inverted-cast pond still for the eye.
.PHONY: underwater_probe underwater_gate
underwater_probe: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o underwater_probe tools/underwater_probe.c $(filter-out tools/toon.c,$(FILM_HOST_SRCS)) $(SHIP_OBJS) $(WWW_SRC) -lm
underwater_gate: underwater_probe
	@./underwater_probe --check
# puff_gate: warm-white pixels in front of the mouth jump with the puff stream on (same formula
# as toon_props). Default mode renders the head close-up still for the eye.
.PHONY: puff_probe puff_gate
puff_probe: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o puff_probe tools/puff_probe.c $(filter-out tools/toon.c,$(FILM_HOST_SRCS)) $(SHIP_OBJS) $(WWW_SRC) -lm
puff_gate: puff_probe
	@./puff_probe --check
# classroom_gate: the chalkboard/poster/clock tiles drew legible ink in a dressed room render.
.PHONY: classroom_probe classroom_gate
classroom_probe: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o classroom_probe tools/classroom_probe.c $(filter-out tools/toon.c,$(FILM_HOST_SRCS)) $(SHIP_OBJS) $(WWW_SRC) -lm
classroom_gate: classroom_probe
	@./classroom_probe --check
# gag_gate: scale-gag inserts drew (chart ticks ink, calendar red, pocket-sign count diff 0->1).
.PHONY: scale_gag_probe gag_gate
scale_gag_probe: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o scale_gag_probe tools/scale_gag_probe.c $(filter-out tools/toon.c,$(FILM_HOST_SRCS)) $(SHIP_OBJS) $(WWW_SRC) -lm
gag_gate: scale_gag_probe
	@./scale_gag_probe --check

# keyboard_gate: the key field's real extents (15u row, 6 rows, keycap tops at KB_TOP_Y, spacebar
# centred on its slot) measured from the built meshes. Default mode renders the platform stills.
.PHONY: keyboard_probe keyboard_gate
keyboard_probe: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o keyboard_probe tools/keyboard_probe.c $(filter-out tools/toon.c,$(FILM_HOST_SRCS)) $(SHIP_OBJS) $(WWW_SRC) -lm
keyboard_gate: keyboard_probe
	@./keyboard_probe --check

# film_sky_gate: item 17's gate. The record carries a backdrop per shot; this proves the pass reaches the picture and
# that the check can fail. film_lua_nosky is the SAME sources with the sky call compiled out — a control that cannot be
# produced by a flag the gate forgot to pass.
.PHONY: film_sky_gate
film_sky_gate: film_lua film_lua_nosky
	@sh tools/film_sky_gate.sh ./film_lua ./film_lua_nosky

.PHONY: film_lua_nosky
film_lua_nosky: $(OBJS) wua/wua_engine.c wua/wua_bind.c
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -Iwua -I$(WUA)/src -DWU_HAVE_WUA -DWU_FILM_NO_SKY -o film_lua_nosky $(LUA_HOST_C) \
	      wua/wua_engine.c wua/wua_bind.c $(SHIP_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

# gait_gate: item 18's gate. The walk lives in tools/ (film_gait.c), so the unit suite cannot own it — it owns the rig
# (wu_tests_rig_33). This builds the walk twice: the shipped build, which places the ankle and solves the knee with
# `ik2`, and a control with the solver compiled out that swings the legs as angles with the knees locked. The planted
# foot must not move in the first and must skate in the second, on the same clip and the same body.
.PHONY: gait_gate
gait_gate: build/gait_gate build/gait_gate_noik
	@sh tools/gait_gate.sh build/gait_gate build/gait_gate_noik

build/gait_gate: $(OBJS) tools/gait_gate.c tools/film_cast.c tools/film_cast2.c tools/film_cast_body.c tools/film_cast_pose.c tools/film_cast_torso.c tools/film_gait.c
	$(CC) $(CFLAGS) -Isrc -Itools -Dg_pass=gg_pass -Dg_fail=gg_fail -o $@ tools/gait_gate.c tools/film_cast.c tools/film_cast2.c tools/film_cast_body.c tools/film_cast_pose.c tools/film_cast_torso.c tools/film_gait.c $(SHIP_OBJS) $(WWW_SRC) -lm -lpthread

build/gait_gate_noik: $(OBJS) tools/gait_gate.c tools/film_cast.c tools/film_cast2.c tools/film_cast_body.c tools/film_cast_pose.c tools/film_cast_torso.c tools/film_gait.c
	$(CC) $(CFLAGS) -Isrc -Itools -Dg_pass=gg_pass -Dg_fail=gg_fail -DWU_GAIT_NO_IK -o $@ tools/gait_gate.c tools/film_cast.c tools/film_cast2.c tools/film_cast_body.c tools/film_cast_pose.c tools/film_cast_torso.c tools/film_gait.c $(SHIP_OBJS) $(WWW_SRC) -lm -lpthread

# street_gate: items 19 + 20. The lane left film_sets.c, and nothing moved.
#
# Item 19's version compared nine frames against hashes captured once, from the unsplit build of that day. That works
# exactly until someone retunes a set: b6a1481 moved the city's fog from 0.018 to 0.009 — a deliberate art change, in a
# different file — and the four city hashes went red on a tree that rendered correctly, so the published message that
# said "make check EXIT=0" was describing a run that had not happened. A gate that has to be re-baselined by hand after
# every legitimate change is a gate that gets re-baselined without being read.
#
# So the baseline is now BUILT, not stored: the gate concatenates the two translation units back into one — the split's
# own inverse — and requires the shipped build and the unsplit build of the same sources to render the reference frames
# byte for byte. Nothing to re-baseline, and the claim is stronger than the stored hashes ever were: it compares the
# tree with itself, at every run, including runs after someone else has changed a fog.
# det_gate: one frame is a pure function of the film and its frame number (item 27). Two builds of the same
# sources that differ only in how toon.c's automatic variables are initialised must render the same pixels.
.PHONY: det_gate
det_gate: toon toon_auto
	@sh tools/det_gate.sh

.PHONY: street_gate
street_gate: why film2 toon why_unsplit film2_unsplit toon_unsplit build/film2_nostreet propsprobe propsprobe_unsplit \
             build/film_sets.o build/film_street.o build/film_street_city.o build/film_street_sky.o build/film_street_crowd.o build/film_street_props.o
	@sh tools/street_gate.sh

# The toon host, in the four translation units it is actually made of: the staging (toon.c), the screen-space
# overlays (toon_hud.c), the title devices that left the staging loop in item 25 (toon_titles.c) and the sky plate
# (toon_sky.c). Every recipe that used to name the first two by hand names this instead, so the next device to leave
# toon.c is one edit here and no edit in fifteen recipes.
TOONSRC = tools/toon.c tools/toon_actor.c tools/toon_actor_pose.c tools/toon_ink.c tools/toon_hud.c tools/toon_titles.c tools/toon_sky.c tools/toon_vis.c tools/toon_solve.c \
	  tools/film_clutter.c tools/toon_env.c tools/toon_looks.c tools/toon_stage.c tools/toon_stage_sanitize.c tools/toon_camera.c tools/toon_grasp.c tools/film_gag.c tools/toon_props.c tools/toon_tet.c tools/film_exr.c

# The sources every film host links. The non-PHONY binaries below — the unsplit twins and the props probes — name them
# in the recipe but, until item 23, not in the prerequisite line. That is not a style point. Item 23's first `make
# check` compared a `why` relinked from the live session's new tools/film_light.c with a `why_unsplit` built twenty
# minutes earlier, because make saw no reason to rebuild one side of the comparison; the gate reported "the split
# changed the picture" when it had compared two different programs. That is a false FAIL, and the same staleness is a
# false PASS whenever the sources drift the other way. A gate that may compare two different programs is not a gate.
# HOST SOURCE LISTS, DEFINED ONCE (GAPS 81). Every film-host recipe used to hand-list the same 19-24 .c files;
# each copy drifted separately (www omitted, film_shadow.c omitted, film_street_rail.c omitted, film_gait.c
# omitted) and the link errors arrived one target at a time. A recipe that needs the host links these variables.
HOST_C_CORE = tools/film_sets.c tools/film_sets_woods.c tools/film_classroom.c tools/film_levels.c tools/film_street.c tools/film_street_rail.c tools/film_street_city.c tools/film_street_sky.c tools/film_street_crowd.c tools/film_street_props.c tools/film_street_dress.c tools/film_street_box.c tools/film_street_ground.c
# The unsplit amalgam's concatenation order is LOAD-BEARING: it is one TU, so file order decides cross-file
# inlining (and with it floating-point contraction), which street_gate's byte-identical claim measures. This is
# the pre-split order (street files in their original sequence, sets last) with the extracted box/ground TUs at
# the positions their code occupied inside film_street.c/film_street_city.c. Do not "tidy" it into HOST_C_CORE
# order -- that changed a lamp pixel at why frame 950 and failed the gate honestly.
STREET_AMALGAM_SRCS = tools/film_street_box.c tools/film_street.c tools/film_street_rail.c tools/film_street_city.c tools/film_street_ground.c tools/film_street_sky.c tools/film_street_crowd.c tools/film_street_props.c tools/film_street_dress.c tools/film_sets.c tools/film_sets_woods.c tools/film_classroom.c tools/film_levels.c
HOST_TAIL = tools/film_light.c tools/film_post.c tools/film_finish.c tools/film_grade.c tools/film_cast.c tools/film_cast2.c tools/film_cast_body.c tools/film_cast_pose.c tools/film_cast_torso.c tools/film_gait.c tools/film_framing.c tools/film_shadow.c tools/film_dog.c tools/film_monitor.c tools/film_keyboard.c
HOST_TAIL_NOCAST = $(filter-out tools/film_cast.c tools/film_cast2.c tools/film_cast_body.c tools/film_cast_pose.c tools/film_cast_torso.c,$(HOST_TAIL))
TOON_VIS_ETC = $(filter-out tools/toon.c tools/toon_actor.c tools/toon_ink.c tools/toon_hud.c tools/toon_titles.c tools/toon_sky.c,$(TOONSRC))
# toon_grasp.c is here because film_street.c calls grasp_add: FILM_HOST_C gets it via TOONSRC, LUA_HOST_C did not and failed to link
LUA_HOST_EXTRA = tools/film_cut.c tools/film_cut_setup.c tools/film_draw.c tools/film_camera.c tools/film_opts.c tools/film_exr.c tools/film_desc.c tools/toon_grasp.c
LUA_HOST_C = $(LUA_HOST_EXTRA) $(HOST_C_CORE) $(HOST_TAIL)
FILM_HOST_C = $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL)
# CAST_OBJS is defined above cast_place_probe (its first prerequisite use -- prereq lists expand at read time)
FILM_HOST_SRCS = $(FILM_HOST_C) tools/film_sets_priv.h tools/film_sets.h

# the split's inverse, generated at gate time: film_street.c's bodies followed by film_sets.c's, one TU. It compiles
# because the two files share only through film_sets_priv.h (guarded) and define no common static; if a future edit gives
# them one, this build fails loudly here rather than the gate quietly testing nothing.
build/unsplit/film_sets_unsplit.c: $(STREET_AMALGAM_SRCS) tools/film_sets_priv.h
	@mkdir -p build/unsplit
	cat $(STREET_AMALGAM_SRCS) > $@

build/unsplit/film_sets_unsplit.o: build/unsplit/film_sets_unsplit.c
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

why_unsplit: $(OBJS) build/unsplit/film_sets_unsplit.o $(FILM_HOST_SRCS)
	$(CC) $(CFLAGS) -Isrc -Itools -DTOON_SCRIPT_FILE='"why_script.h"' -o $@ $(TOONSRC) build/unsplit/film_sets_unsplit.o \
	      $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm


film2_unsplit: $(OBJS) build/unsplit/film_sets_unsplit.o $(FILM_HOST_SRCS)
	$(CC) $(CFLAGS) -Isrc -Itools -DTOON_SCRIPT_FILE='"film2_script.h"' -o $@ $(TOONSRC) build/unsplit/film_sets_unsplit.o \
	      $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm


toon_unsplit: $(OBJS) build/unsplit/film_sets_unsplit.o $(FILM_HOST_SRCS)
	$(CC) $(CFLAGS) -Isrc -Itools -o $@ $(TOONSRC) build/unsplit/film_sets_unsplit.o \
	      $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm


build/film_sets.o: tools/film_sets.c tools/film_sets_woods.c tools/film_classroom.c tools/film_sets_priv.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/film_street.o: tools/film_street.c tools/film_sets_priv.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/film_street_city.o build/film_street_sky.o build/film_street_crowd.o: tools/film_street_city.c tools/film_street_sky.c tools/film_street_crowd.c tools/film_sets_priv.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/film_street_props.o: tools/film_street_props.c tools/film_street_dress.c tools/film_sets_priv.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

# ---- item 24: the figure left film_cast.c and the HUD left toon.c ------------------------------
#
# Same idiom as build/unsplit/film_sets_unsplit.c: the inverse of the split is GENERATED at gate time by catting the
# moved file back in front of the file it left, so the gate compares this tree against itself and never against a hash
# someone captured on an afternoon the art has since moved past. If a future edit gives the two halves a common static
# or a duplicate include, the inverse build fails here, loudly, instead of the gate quietly comparing two programs.
build/unsplit/film_cast_body_unsplit.c: tools/film_cast_body.c tools/film_cast.c tools/film_cast2.c tools/film_cast_torso.c tools/film_cast_pose.c tools/film_cast_body.h
	@mkdir -p build/unsplit
	cat tools/film_cast_body.c tools/film_cast.c tools/film_cast2.c tools/film_cast_torso.c tools/film_cast_pose.c > $@

build/unsplit/film_cast_body_unsplit.o: build/unsplit/film_cast_body_unsplit.c
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/unsplit/toon_hud_unsplit.c: tools/toon_sky.c tools/toon_titles.c tools/toon_hud.c tools/toon_actor.c tools/toon_ink.c tools/toon.c \
                                   tools/toon_sky.h tools/toon_titles.h tools/toon_hud.h tools/toon_actor.h tools/toon_ink.h
	@mkdir -p build/unsplit
	cat tools/toon_sky.c tools/toon_titles.c tools/toon_hud.c tools/toon_actor.c tools/toon_ink.c tools/toon.c > $@

build/unsplit/toon_hud_unsplit.o: build/unsplit/toon_hud_unsplit.c
	$(CC) $(CFLAGS) -Isrc -Itools -DTOON_SCRIPT_FILE='"why_script.h"' -c $< -o $@

# Objects for the gate symbol claims: the split has to be visible in the .o files, not only in the line counts.
build/film_cast.o: tools/film_cast.c tools/film_cast2.c tools/film_cast.h tools/film_cast_body.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/film_cast_body.o: tools/film_cast_body.c tools/film_cast_body.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/film_cast_pose.o: tools/film_cast_pose.c tools/film_cast_priv.h tools/film_cast.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/film_cast_torso.o: tools/film_cast_torso.c tools/film_cast_body.h tools/film_cast.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/toon.o: tools/toon.c tools/toon_hud.h tools/toon_titles.h tools/toon_sky.h tools/toon_actor.h tools/toon_ink.h tools/toon_script.h tools/film_cast.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/toon_stage.o: tools/toon_stage.c tools/toon_stage.h tools/toon_env.h tools/toon_script.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/toon_camera.o: tools/toon_camera.c tools/toon_stage.h tools/toon_env.h tools/toon_script.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/toon_hud.o: tools/toon_hud.c tools/toon_hud.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/toon_titles.o: tools/toon_titles.c tools/toon_titles.h tools/toon_hud.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

build/toon_ink.o: tools/toon_ink.c tools/toon_ink.h
build/toon_sky.o: tools/toon_sky.c tools/toon_sky.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -c $< -o $@

# why_onepiece: the why reel with BOTH splits inverted, one translation unit each. Compared frame for frame against
# the shipped why, which is the entire pixel claim of the split.
why_onepiece: $(OBJS) build/unsplit/toon_hud_unsplit.o build/unsplit/film_cast_body_unsplit.o $(FILM_HOST_SRCS)
	$(CC) $(CFLAGS) -Isrc -Itools -DTOON_SCRIPT_FILE='"why_script.h"' -o $@ build/unsplit/toon_hud_unsplit.o build/unsplit/film_cast_body_unsplit.o \
	      $(HOST_C_CORE) \
	      $(HOST_TAIL_NOCAST) \
	      $(TOON_VIS_ETC) $(SHIP_OBJS) $(WWW_SRC) -lm

# hudprobe: the three overlays called directly, so "moved" and "still paints" are two separate claims.
hudprobe: $(OBJS) tools/hudprobe.c tools/toon_hud.h
	$(CC) $(CFLAGS) -Isrc -Itools -o $@ tools/hudprobe.c tools/toon_hud.c $(SHIP_OBJS) $(WWW_SRC) -lm

.PHONY: split_gate
split_gate: why why_onepiece hudprobe build/film_cast.o build/film_cast_body.o build/toon.o build/toon_hud.o build/toon_stage.o
	@sh tools/split_gate.sh

# titlesprobe: the caption, the tag plates and the panel, called directly. Built twice - once in the shipped
# configuration (both switches off) and once with them on - so "the plates are off" and "the plates still work" are
# two measurements rather than one comment.
# capfit_gate: every film's longest card must clear 12 px on both sides and 3.2% of the frame height. Written after a
# contact sheet made an overflowing card look like a clipping defect, and a full-resolution crop of a misaligned y4m
# extraction made a fitting card look like it ran off both edges. capprobe draws the card and counts ink; no scene, no
# camera, no ten-minute shot planner.
capfit_gate: capprobe $(wildcard tools/*_script.h)
	@fail=0; skip=0; for f in tools/*_script.h; do \
	  out=$$(./capprobe --header=$$f); \
	  case "$$out" in *"no caption lines found"*) echo "  skip $$f (no TOON_WORD table)"; skip=$$((skip+1)); continue;; esac; \
	  echo "$$out" | tail -1 | grep -q PASS || { echo "  FAIL $$f"; echo "$$out" | tail -3; fail=1; }; \
	done; \
	if [ $$fail = 0 ]; then echo "capfit_gate: $(words $(wildcard tools/*_script.h)) headers, $$skip skipped, every longest card fits"; else exit 1; fi

capprobe: $(OBJS) tools/capprobe.c tools/toon_titles.h
	$(CC) $(CFLAGS) -Isrc -Itools -o $@ tools/capprobe.c tools/toon_titles.c tools/toon_hud.c $(SHIP_OBJS) $(WWW_SRC) -lm

titlesprobe: $(OBJS) tools/titlesprobe.c tools/toon_titles.h tools/toon_hud.h
	$(CC) $(CFLAGS) -Isrc -Itools -o $@ tools/titlesprobe.c tools/toon_titles.c tools/toon_hud.c $(SHIP_OBJS) $(WWW_SRC) -lm

titlesprobe_plates: $(OBJS) tools/titlesprobe.c tools/toon_titles.h tools/toon_hud.h
	$(CC) $(CFLAGS) -Isrc -Itools -DTOON_TAG_PLATES=1 -DTOON_HUD_PANEL=1 -o $@ tools/titlesprobe.c tools/toon_titles.c tools/toon_hud.c $(SHIP_OBJS) $(WWW_SRC) -lm

.PHONY: titles_gate
titles_gate: why why_onepiece titlesprobe titlesprobe_plates build/toon.o build/toon_titles.o build/toon_sky.o build/toon_stage.o build/toon_camera.o
	@sh tools/titles_gate.sh

# propsprobe: item 22's subject, rendered. The split moved the school bus and the 1934 crossing out of
# film_street.c, and no film in the tree switches the bus on (film 9's script needs a TTS pass to generate), so the
# published reels cannot prove the bus still draws. This probe is four city shots that differ in nothing but the two
# prop switches; street_gate renders one frame of each from this build and from the unsplit build.
propsprobe: $(OBJS) tools/props_probe.h $(FILM_HOST_SRCS)
	$(CC) $(CFLAGS) -Isrc -Itools -DTOON_SCRIPT_FILE='"props_probe.h"' -o propsprobe $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm

# parodyfilm — parody-frame reconstruction batch host (tools/parody_script.h): authored-camera
# archetype shots copied from the whole-series recap corpus. parody_gate renders one frame per
# archetype and measures framing bands (docs/research/PARODY_FRAMES.md).
parodyfilm: $(OBJS) tools/parody_script.h $(FILM_HOST_SRCS)
	$(CC) $(CFLAGS) -Isrc -Itools -DTOON_SCRIPT_FILE='"parody_script.h"' -o parodyfilm $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm
.PHONY: parody_gate
parody_gate: parodyfilm
	@sh tools/parody_gate.sh

planar_probe: $(OBJS)
	$(CC) $(CFLAGS) -o $@ tools/planar_probe.c $(HOST_OBJS) $(WWW_SRC) -lm -lpthread
tet_probe: $(OBJS)
	$(CC) $(CFLAGS) -o $@ tools/tet_probe.c $(HOST_OBJS) $(WWW_SRC) -lm -lpthread
tet_gate: tet_probe
	@sh tools/tet_gate.sh
# tet_film_gate: the F17 volumetric body staged as a film prop (WU_TET_TEST in toon_tet.c) --
# drops ~1m, settles with volume kept, never tunnels, is present as a compact blob, deterministic.
tet_film_gate: film2
	@sh tools/tet_film_gate.sh
tet_scale_gate: tet_scale
	@sh tools/tet_scale_gate.sh
tet_scale: $(OBJS)
	$(CC) $(CFLAGS) -o $@ tools/tet_scale.c $(HOST_OBJS) $(WWW_SRC) -lm -lpthread
tet_fracture_probe: $(OBJS)
	$(CC) $(CFLAGS) -o $@ tools/tet_fracture_probe.c $(HOST_OBJS) $(WWW_SRC) -lm -lpthread
tet_fracture_gate: tet_fracture_probe
	@sh tools/tet_fracture_gate.sh
tet_grad_probe: $(OBJS)
	$(CC) $(CFLAGS) -o $@ tools/tet_grad_probe.c $(filter-out build/wu_tet.o,$(HOST_OBJS)) $(WWW_SRC) -lm -lpthread

planar_gate: planar_probe
	@sh tools/planar_gate.sh



propsprobe_unsplit: $(OBJS) tools/props_probe.h build/unsplit/film_sets_unsplit.o $(FILM_HOST_SRCS)
	$(CC) $(CFLAGS) -Isrc -Itools -DTOON_SCRIPT_FILE='"props_probe.h"' -o propsprobe_unsplit $(TOONSRC) build/unsplit/film_sets_unsplit.o \
	      $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm


build/film2_nostreet: $(OBJS) $(TOONSRC) tools/film_sets.c tools/film_sets_woods.c tools/film_street.c tools/film_street_rail.c tools/film_street_city.c tools/film_street_sky.c tools/film_street_crowd.c tools/film_street_props.c tools/film_street_dress.c
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"film2_script.h"' -DWU_NO_STREET_LANE -o $@ $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# dof_gate: item 21's gate. The focus field has to reach the pixels, and the control — the same sources with the pass
# compiled out (-DWU_FILM_NO_DOF) — has to render the same bytes for every focus setting, which is what makes the
# difference the pass's.
.PHONY: dof_gate
dof_gate: film_lua film_lua_nodof
	@sh tools/dof_gate.sh ./film_lua ./film_lua_nodof

.PHONY: film_lua_nodof
film_lua_nodof: $(OBJS) wua/wua_engine.c wua/wua_bind.c
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -Iwua -I$(WUA)/src -DWU_HAVE_WUA -DWU_FILM_NO_DOF -o film_lua_nodof $(LUA_HOST_C) \
	      wua/wua_engine.c wua/wua_bind.c $(SHIP_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

# film_vert: the same film on a 9:16 canvas. Every reference short measured (docs/REF_SHORTS.md) is 720x1280 or
# 1080x1920, and a vertical film is not a crop of a wide one — the composition changes. 540x960 is the iteration size.
.PHONY: film_vert
film_vert: $(OBJS)
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -Iwua -I$(WUA)/src -DWU_HAVE_WUA -DWU_FILM_W=540 -DWU_FILM_H=960 -DWU_FILM_FPS=30 \
	      -o film_vert $(LUA_HOST_C) \
	      wua/wua_engine.c wua/wua_bind.c $(SHIP_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

# cmp_y4m: the pixel meter — score = fraction of channel samples within TOL of a reference (docs/METER.md).
.PHONY: cmp_y4m
cmp_y4m:
	$(CC) $(CFLAGS) -o cmp_y4m tools/cmp_y4m.c

# film_ref: the target's canvas and frame rate, driven by the measured profile — the build the pixel meter scores.
# 216x384 keeps a 9:16 frame cheap enough to render 84 seconds on this box.
.PHONY: film_ref
film_ref: $(OBJS)
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -Iwua -I$(WUA)/src -DWU_HAVE_WUA -DWU_FILM_W=216 -DWU_FILM_H=384 -DWU_FILM_FPS=30 \
	      -o film_ref $(LUA_HOST_C) \
	      wua/wua_engine.c wua/wua_bind.c $(SHIP_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

# film_full: the target's exact canvas and rate (1080x1920 @ 30), for the streamed meter. Output goes to stdout so
# cmp_stream can score it without ever writing 15.7 GB to disk.
.PHONY: film_full
film_full: $(OBJS)
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -Iwua -I$(WUA)/src -DWU_HAVE_WUA -DWU_FILM_W=1080 -DWU_FILM_H=1920 -DWU_FILM_FPS=30 \
	      -o film_full $(LUA_HOST_C) \
	      wua/wua_engine.c wua/wua_bind.c $(SHIP_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

# film_med: 540x960 @ 30 — the largest canvas whose whole 84 s fits in scratch as a y4m (2,525 x 1.55 MB = 3.9 GB),
# so the full-length comparison can be done with files and no streaming plumbing. A stepping stone to 1080x1920.
.PHONY: film_med
film_med: $(OBJS)
	sh scripts/fetch_wua.sh third_party
	$(CC) $(CFLAGS) -Isrc -Iwua -I$(WUA)/src -DWU_HAVE_WUA -DWU_FILM_W=540 -DWU_FILM_H=960 -DWU_FILM_FPS=30 \
	      -o film_med $(LUA_HOST_C) \
	      wua/wua_engine.c wua/wua_bind.c $(SHIP_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

# toon: the cartoon host. Owns staging (two characters, poses, mouths on the voice envelope) and
# renders the shot list that tools/toon_build.py generates from the measured TTS lines.
# The rest of what a toon host links, once: the toon TUs above plus the set, light and finish chain.
TOON_RENDER_SRCS = $(filter-out tools/toon.c,$(TOONSRC)) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC)

.PHONY: toon
toon: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -o toon $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm

# cast: the same host and link line, with the edit taken from a generated cast_script.h instead of
# toon_script.h. The catalog/levels film uses this target; toon stays the two-lead reference.
.PHONY: cast
cast: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"cast_script.h"' -o cast $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm

# castlib / cast_script_gen: the two document generators. castlib needs the mesh primitive objects;
# the script generator needs nothing but libc.
.PHONY: castlib cast_script_gen
castlib: tools/castlib.c tools/film_cast_body.c tools/film_cast_torso.c
	$(CC) $(CFLAGS) -Isrc -Itools tools/castlib.c tools/film_cast_body.c tools/film_cast_torso.c build/wu_mesh.o build/wu_mesh_prim.o build/wu_mesh_op.o -lm -o bin/castlib
cast_script_gen: tools/cast_script.c
	$(CC) $(CFLAGS) tools/cast_script.c -o bin/cast_script_gen

# wizard: the muse's C11 OBJ ingest + cast_test (WIZARD_GIFT). The ingest must be built by
# make, not by a remembered gcc line, and the 143-model contact sheet is a gate: a model that
# fails to load/render must fail the target, not pass silently.
WIZARD_BIN = build/cast_test
.PHONY: wizard_test
wizard_test: $(WIZARD_BIN)
	@./$(WIZARD_BIN) assets/cast_models /tmp/wizard_contact.ppm | tee /tmp/wizard_test.log
	@grep -q "0 fail" /tmp/wizard_test.log && echo "wizard_test: PASS (cast_test 0 fail)"
$(WIZARD_BIN): tools/wizard/cast_test.c tools/wizard/wu_obj.c tools/wizard/wu_obj.h
	@mkdir -p build
	$(CC) -std=c11 -O2 -o $@ tools/wizard/cast_test.c tools/wizard/wu_obj.c -lm

# wizard_all: the muse's whole wizard suite (test_all: level/DAE/PNG/timeline/particles/
# gait/graphics). The monitor builds the engine but not tools/wizard, so this target gates
# the wizard layer by name; a failure here is a real regression, not a render flake.
.PHONY: wizard_all
wizard_all:
	$(MAKE) -C tools/wizard test_all
	./tools/wizard/test_all


# det_gate's two builds: the SAME sources with toon.c's automatic variables initialised to zero and to a pattern.
# A deterministic renderer cannot tell them apart; if it can, some local is being read before it is written. That
# difference is the gate's signal and it is deterministic, unlike repeating one binary and hoping the stack differs.
.PHONY: toon_auto
toon_auto: toon_auto_zero toon_auto_pat
toon_auto_zero: $(OBJS) build/toon_auto_zero.o
	$(CC) $(CFLAGS) -Isrc -o $@ build/toon_auto_zero.o $(TOON_RENDER_SRCS) -lm
toon_auto_pat: $(OBJS) build/toon_auto_pat.o
	$(CC) $(CFLAGS) -Isrc -o $@ build/toon_auto_pat.o $(TOON_RENDER_SRCS) -lm
build/toon_auto_zero.o: tools/toon.c tools/toon_actor.h tools/toon_dial.h tools/toon_script.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -ftrivial-auto-var-init=zero -c tools/toon.c -o $@
build/toon_auto_pat.o: tools/toon.c tools/toon_actor.h tools/toon_dial.h tools/toon_script.h
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Isrc -Itools -ftrivial-auto-var-init=pattern -c tools/toon.c -o $@

# short: the same host, a different film. tools/short_build.py writes short_script.h from the narrator's own
# word timings, so the cut lands on the sentence and not on a guessed grid.
.PHONY: short
short: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"short_script.h"' -o short $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# why: the "why X" lane (docs/WHY_LANE.md) — same host, a script whose shots name their own set.
.PHONY: why
why: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"why_script.h"' -o why $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# film2: the second MAIN ST film — the town edits a character out of its own cast.
.PHONY: film2 film4
film2: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"film2_script.h"' -o film2 $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm

# lamphill: THE LAMP HILL (24 shots, woods set) — the script header existed with no binary target, so the woods
# set could not be rendered by name at all. Same link line as film2 with its own header.
.PHONY: lamphill
lamphill: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"thelamphill_script.h"' -o lamphill $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm

# threesets: the multi-set example (GAPS E "one set per film") — 9 beats cycling CITY/WOODS/CLASSROOM.
.PHONY: threesets
threesets: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"threesets_script.h"' -o threesets $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# twobit: the two-hander at the bus stop — nine lines, one set, one clock. This target did not exist: the binary was
# linked by hand in a session and never named in the build, so `make twobit` failed and every change to film_finish.c,
# film_draw.c or the cast was invisible until someone remembered the manual link line. A film that cannot be rebuilt by
# name is a film that silently stops tracking the engine.
.PHONY: twobit
twobit: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -DTOON_SCRIPT_FILE='"twobit_script.h"' -o twobit $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# film4: the standard-gauge explainer — the myth is the hook, the mechanism is the film.
.PHONY: film4
film4: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"film4_script.h"' -o film4 $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# filmgen: ANY film whose script header was generated from its document -- `make filmgen FILM=nine`.
# This is the target the rework was for: the film is data, the header is a cache, and no new C file appears per story.
.PHONY: filmgen

# THE CACHE NEEDS A RULE. The header is derived from films/$(FILM).json by bin/filmc, but nothing rebuilt it, so adding a
# field to ToonShot broke five films with "'ToonShot' has no member named 'crowd'" -- the renderer compiled against a stale
# cache while the document carried the new key. A derived file without a dependency is a file that lies.
bin/filmc: tools/filmc.c tools/filmc_emit.c tools/filmc_json.c tools/filmc_words.c tools/filmc_shots.c tools/filmc_envelope.c tools/filmc_types.h tools/filmc_priv.h
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/filmc tools/filmc.c tools/filmc_emit.c tools/filmc_json.c tools/filmc_words.c tools/filmc_shots.c tools/filmc_envelope.c -lm

bin/script_check: tools/script_check.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/script_check tools/script_check.c -lm

bin/usage_audit: tools/usage_audit.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/usage_audit tools/usage_audit.c

bin/disk_guard: tools/disk_guard.c
	@mkdir -p bin
	$(CC) -O2 -std=c11 -o $@ $< -lm

bin/dupcheck: tools/dupcheck.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/dupcheck tools/dupcheck.c

bin/opaque_check: tools/opaque_check.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/opaque_check tools/opaque_check.c

FILM_HDR = $(if $(FILM),tools/$(FILM)_script.h,)

# MAKE DELETED THE CACHE IT HAD JUST BUILT. A header produced by this pattern rule is, to make, an *intermediate* file:
# it is created to satisfy `filmgen`, used, and then removed -- so `make -B filmgen` for six films left three of the six
# script headers missing from the tree, and the next publish mirrored that deletion to GitHub (tools/thelamphill_script.h
# gone from main). A derived file that vanishes after a successful build is worse than one that is stale. .PRECIOUS says
# keep it.
.PRECIOUS: tools/%_script.h

tools/%_script.h: films/%.json bin/filmc tools/filmc_build.sh
	sh tools/filmc_build.sh $* $< $@

filmgen: bin/filmc $(FILM_HDR) $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"$(FILM)_script.h"' -o $(FILM) $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# film5: manhole covers — the round/square proof, with the first round props in the engine.
.PHONY: film5
film5: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"film5_script.h"' -o film5 $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# film6: stop signs — the octagon is the argument.
.PHONY: film6
film6: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"film6_script.h"' -o film6 $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# film7: hydrant colours — two codes, body and cap.
.PHONY: film7
film7: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"film7_script.h"' -o film7 $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# film8: the centre line — two inventors, one paint pot.
.PHONY: film8
film8: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"film8_script.h"' -o film8 $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# film10: crosswalk stripes — the paint is a legal status.
.PHONY: film10
film10: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"film10_script.h"' -o film10 $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# film9: school-bus yellow — one conference, one colour, one legibility test.
.PHONY: film9
film9: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -DTOON_SCRIPT_FILE='"film9_script.h"' -o film9 $(TOONSRC) $(HOST_C_CORE) $(HOST_TAIL) $(SHIP_OBJS) $(WWW_SRC) -lm



# script_gate: invariants over every generated *_script.h without rendering a frame (no zero-length captions, no
# overlaps, no cue the HUD cannot set, shot durations that sum to TOON_TOTAL).
.PHONY: script_gate
script_gate: bin/script_check
	bin/script_check

# host_gate: the ABI's own smoke test. It runs the Wua script path end to end, so a broken binding fails here rather than
# in somebody's P/Invoke stack trace.
.PHONY: host_gate
host_gate: host
	@./wu3d_host > /tmp/host_gate.log 2>&1 && grep -q "0 failed" /tmp/host_gate.log \
	 && echo "host_gate: PASS ($$(grep -o '[0-9]* passed' /tmp/host_gate.log | head -1), ABI + Wua end to end)"

# alloc_check: every frame_alloc needs its frame_release in the same function. Found by cutting a slice one line short
# and taking the release with it — the file still balanced, still compiled, still passed its own assertion, and leaked.
alloc_check: bin/alloccheck
	@bin/alloccheck

# include_check: a project #include that can be deleted and the file still compiles, PROVEN by deleting it and compiling.
# src/ only — the hosts build under -DWU_HAVE_WUA, where includes that look removable are load-bearing.
include_check: bin/inccheck
	@bin/inccheck

# opaque_check: a type with a constructor must not expose its fields. Handles are opaque, values are open — the rule and
# the measurement (including why an access COUNT is unusable) are in docs/OPAQUE.md.
opaque_check: bin/opaque_check
	@bin/opaque_check

# dead_modules: a module with no production consumer must be a decision, not an accident. Fails if the set grows OR if a
# baseline entry becomes consumed (a stale exemption hides the next regression).
dead_modules: bin/usage_audit
	@bin/usage_audit --gate

# abi_gate: bind to the ABI the way a P/Invoke declaration does — by name, at run time, out of the shared object. If
# libwu3d.so stops exporting wu_new/wu_prim, or the struct stops being opaque, this fails here instead of in a .NET
# MissingMethodException on somebody's machine.
.PHONY: abi_gate
abi_gate: lib
	$(CC) $(CFLAGS) -Isrc -o abi_probe tools/abi_probe.c -ldl
	@./abi_probe ./libwu3d.so && echo "abi_gate: PASS (dlopen + dlsym: wu_new, wu_prim, wu_free reachable by name)"

# lua_gate: the same film, declared twice, must render identical bytes. The C record and the Wua script described the
# same edit and disagreed on lighting for one shot — shot 2 inherited shot 1's exposure in C while the script started
# from zero — which is a drift no unit test could see because each description was internally consistent.
.PHONY: lua_gate
lua_gate: film_lua
	@O=$${TMPDIR:-/tmp}; mkdir -p "$$O"; \
	 ./film_lua "$$O/gate_c.y4m" "$$O/gate_c.wav" >/dev/null 2>&1; \
	 ./film_lua "$$O/gate_l.y4m" "$$O/gate_l.wav" --lua=examples/film.lua >/dev/null 2>&1; \
	 { cmp -s "$$O/gate_c.y4m" "$$O/gate_l.y4m" && echo "lua_gate: PASS (C record == Lua record, $$(wc -c <"$$O/gate_c.y4m") bytes)"; } || \
	 (echo "lua_gate: FAIL — the C record and examples/film.lua are different films"; false)

# size_gate: "no monolithic files" as a number. Fails on any hand-written file over 600 lines and prints the largest.
# In C now (tools/size_gate.c): it is a directory walk and a sort, and `make check` runs it on every pass on a box with
# one slow core where a Python start is the gate's whole cost. Output is byte-identical to the Python it replaced --
# `tools/size_gate.py` is still in the tree for that comparison and is not what the gate runs.
.PHONY: size_gate
size_gate: size_gate_tool
	@./size_gate .

size_gate_tool: tools/size_gate.c
	$(CC) $(CFLAGS) -o size_gate tools/size_gate.c

# pace: how long a shot lasts, read out of the generated shot table.
#
.PHONY: coverage
coverage: coverage_tool
	@./coverage tools/film2_script.h

coverage_tool: tools/coverage.c
	$(CC) $(CFLAGS) -o coverage tools/coverage.c -lm

# fresh: does every cut give the eye a new picture? Needs a clip and the shot durations, because the measurement is
# between shot midpoints: make fresh FRESH_SRC=clip FRESH_SHOTS=shots.txt (built from TOON_SHOT durations, in frames).
.PHONY: fresh
FRESH_SRC ?= /opt/data/cache/scratch/film2_excerpt_v17.mp4
FRESH_SHOTS ?= /tmp/shots_f2.txt
fresh: shot_fresh
	@ffmpeg -v error -i $(FRESH_SRC) -vf scale=90:160 -f rawvideo -pix_fmt gray - 2>/dev/null | ./shot_fresh 90 160 $(FRESH_SHOTS)

shot_fresh: tools/shot_fresh.c
	$(CC) $(CFLAGS) -o shot_fresh tools/shot_fresh.c

# regress: the image gate (GAPS 84). Renders a fixed six-frame slice of twobit and exact-compares every frame
# against the approved baseline in docs/regress_twobit.baseline - exit 1 on any byte change, any dimension or
# frame-count change. The dHash in the baseline is a descriptor only (how far a failure moved), never the verdict.
# Regenerate the baseline deliberately, never to make a red gate green: same render piped to the baseline path.
.PHONY: regress
regress: wu_regress twobit
	@mkdir -p /tmp/wu
	./twobit --w 200 --h 356 --from=710 --to=715 /tmp/wu/regress.y4m /tmp/wu/regress.wav >/dev/null
	./wu_regress /tmp/wu/regress.y4m docs/regress_twobit.baseline
	@rm -f /tmp/wu/regress.y4m /tmp/wu/regress.wav

wu_regress: tools/wu_regress.c
	$(CC) $(CFLAGS) -o wu_regress tools/wu_regress.c

# flicker_gate: temporal-defect measure (GAPS H). A locked-off dialogue segment of why (frames
# 60-92, inside one shot — measured: the cut at frame 93 flashes 35% across the boundary) must
# not shimmer: alignment-cancelled flashing area stays under the limit, and the selftest
# (alternating-frame brightness injected) must be caught.
.PHONY: flicker_gate
flicker_gate: wu_flicker why
	./why --w 270 --h 480 --from=60 --to=92 /tmp/wu/flicker.y4m
	./wu_flicker --limit=3.0 /tmp/wu/flicker.y4m
	./wu_flicker --selftest --limit=3.0 /tmp/wu/flicker.y4m
wu_flicker: tools/wu_flicker.c
	$(CC) $(CFLAGS) -o wu_flicker tools/wu_flicker.c

# workprint_gate: WU_WORKPRINT halves the raster (dims in the y4m header) with the wav byte-identical
# (synced sound at review resolution — the GAPS-H workprint workflow). If the env were ignored the
# dims would match the full render and the header grep fails.
.PHONY: workprint_gate
workprint_gate: why
	@mkdir -p /tmp/wu
	./why --w 270 --h 480 --from=60 --to=75 /tmp/wu/wp_full.y4m
	cp toon_cues.wav /tmp/wu/wp_full.wav
	WU_WORKPRINT=1 ./why --w 270 --h 480 --from=60 --to=75 /tmp/wu/wp_half.y4m
	head -c 200 /tmp/wu/wp_full.y4m | grep -aq "W270 H480"
	head -c 200 /tmp/wu/wp_half.y4m | grep -aq "W135 H240"
	cmp /tmp/wu/wp_full.wav toon_cues.wav
	@echo "workprint_gate: PASS (half-res dims, wav identical)"

# audio_regress: the audio gate (GAPS 85). Renders ONE frame at 64x114 and compares the mix: twobit writes the
# full film wav regardless of the frame range (verified byte-identical against a 180-frame render and against a
# 200x356 render), so the gate costs a fraction of a second of video and still hashes every sample of the mix.
# wu_audio_regress is Tier-1 exact (any sample change fails) with per-ear 400 ms RMS as the failure descriptor;
# itd_probe's and ild_probe's tables are diffed against their approved baselines in the same target, because ITD
# and ILD are function outputs and a printed table is the honest form of them. Regenerate baselines deliberately,
# never to green a red gate.
.PHONY: audio_regress
audio_regress: wu_audio_regress itd_probe ild_probe twobit
	@mkdir -p /tmp/wu
	./twobit --w 64 --h 114 --from=0 --to=0 /tmp/wu/aregress.y4m /tmp/wu/aregress.wav >/dev/null
	./wu_audio_regress /tmp/wu/aregress.wav docs/audio_regress_twobit.baseline
	./itd_probe > /tmp/wu/itd_now.txt
	diff docs/itd_table.baseline /tmp/wu/itd_now.txt && echo "itd: PASS table exact-match docs/itd_table.baseline"
	./ild_probe > /tmp/wu/ild_now.txt
	diff docs/ild_table.baseline /tmp/wu/ild_now.txt && echo "ild: PASS table exact-match docs/ild_table.baseline"
	@rm -f /tmp/wu/aregress.y4m /tmp/wu/aregress.wav /tmp/wu/itd_now.txt /tmp/wu/ild_now.txt

wu_audio_regress: tools/wu_audio_regress.c
	$(CC) $(CFLAGS) -o wu_audio_regress tools/wu_audio_regress.c -lm

itd_probe: tools/itd_probe.c src/www/wb_atmos.c src/www/wb_atmos.h
	$(CC) $(CFLAGS) -Isrc -o itd_probe tools/itd_probe.c src/www/wb_atmos.c -lm

ild_probe: tools/ild_probe.c src/www/wb_atmos.c src/www/wb_atmos.h
	$(CC) $(CFLAGS) -Isrc -o ild_probe tools/ild_probe.c src/www/wb_atmos.c -lm

# first_frame: the opening frame must be the picture, not a fade from black. Reuses LOOK_SRC (the excerpt) unless
# FIRST_SRC is given.
.PHONY: first_frame
FIRST_SRC ?= $(LOOK_SRC)
first_frame:
	@sh tools/first_frame_gate.sh $(FIRST_SRC)

# look: is the film's light and colour inside the band the 65 measured references occupy? Needs a rendered clip, so it
# runs on an excerpt rather than on the plan: make look LOOK_SRC=/path/to/excerpt.mp4
.PHONY: look
LOOK_SRC ?= /opt/data/cache/scratch/film2_excerpt_v15.mp4
.PHONY: lipsync
lipsync: audio_rms lipsync_score
	@sh tools/lipsync_gate.sh film2

audio_rms: tools/audio_rms.c
	$(CC) $(CFLAGS) -o audio_rms tools/audio_rms.c -lm

lipsync_score: tools/lipsync_score.c
	$(CC) $(CFLAGS) -o lipsync_score tools/lipsync_score.c -lm

# story: does the film say a story or a list? REPORT ONLY -- the thresholds are a hypothesis with no corpus behind
# them yet, and this target must never block a build on a guess. It prints the number so the next script can be
# written to a callback budget and the four films compared as they are.
.PHONY: story
story: story_shape_tool
	@for f in film2 why toon film10; do ./story_shape tools/$${f}_script.h 2>/dev/null | sed -n '1,4p'; done

story_shape_tool: tools/story_shape.c
	$(CC) $(CFLAGS) -o story_shape tools/story_shape.c

# cut_grammar: does the edit cut, or does it jump? Two shots that differ in neither size nor angle are a zoom with a
# frame boundary through it, and that is what the hold split produced until it swung instead of pushing.
.PHONY: cut_grammar
cut_grammar: cut_grammar_tool
	@./cut_grammar tools/film2_script.h

cut_grammar_tool: tools/cut_grammar.c
	$(CC) $(CFLAGS) -o cut_grammar tools/cut_grammar.c -lm

.PHONY: storyboard
storyboard:
	@sh tools/storyboard.sh film2 5 216

.PHONY: caption_gate
caption_gate:
	@sh tools/caption_gate.sh tools/film2_script.h

.PHONY: npc_near_gate
npc_near_gate:
	@sh tools/npc_near_gate.sh film2 119

.PHONY: pace pace_all
pace: pace_tool
	@bad=0; for h in tools/film2_script.h tools/why_script.h tools/toon_script.h tools/film10_script.h; do \
	  if [ -f "$$h" ]; then ./pace "$$h" || bad=1; fi; done; \
	  if [ $$bad -ne 0 ]; then echo "pace: FAIL at least one film is badly paced"; exit 1; fi

pace_all: pace
	@true

# test_census: every test file on disk must be reachable from test_all(). A test that is compiled and never called
# contributes nothing while the reported total still reads like it does.
# dupscan: the exact half of tools/dupcheck.py in C -- same name twice, or identical bodies under different names. The
# Jaccard half stays in Python because a near-duplicate is a question to read, not a verdict to gate on.
.PHONY: dupscan
dupscan: bin/dupscan
	@bin/dupscan src

bin/dupscan: tools/dupscan.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/dupscan tools/dupscan.c

# hardcode_gate: the scanner's per-file counts may not change without a deliberate re-bless (see the script).
.PHONY: hardcode_gate
hardcode_gate: bin/hardcode_scan
	@sh tools/hardcode_gate.sh

bin/hardcode_scan: tools/hardcode_scan.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/hardcode_scan tools/hardcode_scan.c

.PHONY: test_census
test_census: bin/test_census
	@bin/test_census src

bin/test_census: tools/test_census.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/test_census tools/test_census.c

# flags_gate: every film flag must change the output, and the EXR export must not. Fails on a flag that parses and does
# nothing — proven by breaking one and watching it fail.
.PHONY: flags_gate
flags_gate: film_lua
	@sh tools/flags_gate.sh ./film_lua

# wet_gate: the applet must read the same record the renderer renders. It used to build a fourth copy of the film in C;
# the gate points it at a modified script and requires its numbers to move, which a rebuilt record cannot do.
.PHONY: wet_gate
wet_gate: wet
	@sed 's/dur = 1.6/dur = 1.2/' examples/film.lua > /tmp/wet_alt.lua
	@a=$$(./wu3d_wet wet/film.wet 2>/dev/null | grep -c '4 shots, 6.40 s'); \
	 b=$$(./wu3d_wet wet/film.wet /tmp/wet_alt.lua 2>/dev/null | grep -c '4 shots, 6.00 s'); \
	 if [ "$$a" = "1" ] && [ "$$b" = "1" ]; then echo "wet_gate: PASS (applet tracks examples/film.lua: 6.40 s default, 6.00 s modified)"; \
	 else echo "wet_gate: FAIL (default=$$a modified=$$b)"; false; fi

# .WET applet host: the editor applet over the film record (see wet/wubu3d_wet.c)
.PHONY: wet
wet: $(OBJS)
	sh scripts/fetch_wua.sh third_party
	sh scripts/fetch_wet.sh third_party
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L -Ithird_party/WET -Ithird_party/WET/hosted -I$(WUA)/src -Iwua -Isrc \
	      -o wu3d_wet wet/wet_host.c wet/wubu3d_wet.c third_party/WET/wet_widget.c third_party/WET/wet_layout.c \
	      third_party/WET/wet_render.c third_party/WET/wet_controls.c third_party/WET/wet_app.c \
	      third_party/WET/wet_input.c third_party/WET/wet_backend_vbe.c third_party/WET/hosted/vbe_shim.c \
	      third_party/WET/wet_lua.c wua/wua_engine.c wua/wua_bind.c $(SHIP_OBJS) $(WWW_SRC) $(WUA)/src/*.o $(WUA_HIVE_O) -lm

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

# clean removes what a build made. clean-all also takes the intermediate trees and the binaries that every probe recipe
# drops at the root -- 209 MB of tree was 24 renders, an attic, QC screenshots and 497 .o files, and none of it was
# source. Renders live outside the tree (tools/space_audit.sh states the budget).
clean:
	rm -rf $(OBJ) *.o *.d wu3d wu3d_host

.PHONY: clean-all
clean-all: clean
	rm -rf build build_pic dist
	rm -f why why_unsplit film2 film2_unsplit toon toon_unsplit propsprobe propsprobe_unsplit \
	      film3 film3_unsplit film9 film9_unsplit film10 film10_unsplit

# lean: strip what ships. Symbols in a published binary are a size cost nobody watching a film ever pays for.
.PHONY: lean
lean:
	@for b in $$(find . -maxdepth 1 -type f -perm -u+x ! -name "*.sh" ! -name "*.py"); do \
	  if file "$$b" 2>/dev/null | grep -q ELF; then strip "$$b" 2>/dev/null && echo "  stripped $$b"; fi; \
	done; true

# "C11 only" as a gate rather than a claim. Every unit is syntax-checked under -std=c11 -pedantic, and any warning fails
# the target. It found 52: 47 variadic macros invoked without arguments, 4 GNU statement expressions and one pre-C23
# multi-level const conversion. Zero is the only passing score.
.PHONY: pedantic
# EVERY hand-written C file, not just the wu_*.c family in src/. `tools/` alone is 21 files — including the film host and
# the set builder, the two files edited most often — and none of them had ever been warning-checked. A warning gate that
# opens a quarter of the tree reports a clean that means "clean where I looked".
PEDANTIC_UNITS = $(wildcard src/*.c) $(wildcard tools/*.c) $(wildcard wua/*.c) $(wildcard wet/*.c)
pedantic:
	@fail=0; \
	for f in $(PEDANTIC_UNITS); do \
	  out=$$(gcc -std=c11 -pedantic -fsyntax-only -Isrc -Iwua -I$(WUA)/src "$$f" 2>&1 | grep "warning:"); \
	  if [ -n "$$out" ]; then echo "$$out"; fail=1; fi; \
	done; \
	if [ $$fail -ne 0 ]; then echo "pedantic: FAIL"; exit 1; fi; \
	echo "pedantic: clean — $(words $(PEDANTIC_UNITS)) translation units, 0 warnings"

# Every header must compile alone: a header that only works after something else was included makes every consumer
# carry an invisible include order. The negative control (a header using V3 with no wu_math.h) proves the check fails.
.PHONY: headers
headers: bin/hdrcheck
	@bin/hdrcheck

# The doctrine gates, in one command: ISO C11 with no warnings, self-contained headers, no function written twice.
.PHONY: check
encode_spec_gate:
	@sh tools/encode_spec_gate.sh
.PHONY: encode_spec_gate
hud_gate: why
	@sh tools/hud_gate.sh
.PHONY: hud_gate crowd_gate
crowd_gate: why
	@sh tools/crowd_gate.sh
.PHONY: blocking_gate
blocking_gate: why
	@sh tools/blocking_gate.sh
.PHONY: cloth_gate
cloth_gate: film2
	@sh tools/cloth_gate.sh
.PHONY: duck_probe duck_gate
duck_probe: $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o duck_probe tools/duck_probe.c $(SHIP_OBJS) $(WWW_SRC) -lm
duck_gate: duck_probe
	@./duck_probe
.PHONY: halo_gate
halo_gate: film2
	@sh tools/halo_gate.sh
.PHONY: petrify_gate
petrify_gate: film2
	@sh tools/petrify_gate.sh
.PHONY: dup_gate
dup_gate: threesets
	@sh tools/dup_gate.sh

brick_gate: film2
	@sh tools/brick_gate.sh

shrink_gate: twobit
	@sh tools/shrink_gate.sh

neck_gate: twobit
	@sh tools/neck_gate.sh

disguise_gate: film2
	@sh tools/disguise_gate.sh
.PHONY: footprint_gate
footprint_gate: film2
	@sh tools/footprint_gate.sh
.PHONY: rust_gate
rust_gate: film2
	@sh tools/rust_gate.sh
.PHONY: whistle_gate
whistle_gate: film2
	@sh tools/whistle_gate.sh
.PHONY: flame_gate
flame_gate: film2
	@sh tools/flame_gate.sh
# /tmp/wu is regenerable cache and gets purged; gates that render there must not
# fail because a previous run cleaned it.
tmpwu:
	@mkdir -p /tmp/wu
.PHONY: tmpwu
check: tmpwu pedantic headers size_gate capfit_gate test_census dead_modules alloc_check include_check opaque_check host_gate abi_gate lua_gate film_sky_gate gait_gate det_gate street_gate split_gate titles_gate stage_gate dof_gate wet_gate flags_gate script_gate vis_gate subject_gate pose_gate overlap_gate framing_gate dupscan regress audio_regress bin/dupcheck grasp_gate dog_gate monitor_gate underwater_gate puff_gate classroom_gate gag_gate flicker_gate workprint_gate encode_spec_gate hud_gate crowd_gate blocking_gate keyboard_gate hardcode_gate parody_gate cloth_gate duck_gate halo_gate petrify_gate planar_gate brick_gate shrink_gate neck_gate disguise_gate footprint_gate rust_gate whistle_gate flame_gate dup_gate tet_gate tet_film_gate tet_fracture_gate
# dupcheck's verdict has to reach make: `python3 tools/dupcheck.py | tail -2` ended in tail, and a pipe's exit status is
# tail's, so a 1.00 duplicate printed FAIL and `make check` exited 0. Found when it flagged this item's own two
# Fibonacci samplers in a clean clone whose log still said EXIT=0.
	# the perf gate runs alone: its ceiling measures the solver, not the box under -j4
	@$(MAKE) tet_scale_gate
	@bin/dupcheck > /tmp/dupcheck.log || { tail -3 /tmp/dupcheck.log; exit 1; }
	@tail -2 /tmp/dupcheck.log

# pose_gate: the visibility number must come from the body the lens drew, and the pre-item-29 datum (mask at yaw 0)
# must be REJECTED rather than measured. A negative control that runs inside the binary: revert the yaw argument and the
# control becomes indistinguishable from the measurement, which is the state the defect was in.
.PHONY: pose_gate
pose_gate: why film2 toon film10
	@sh tools/pose_gate.sh 4

# vis_gate: no shot may hide its subject. The only QA signal in this build that has been checked against frames a human
# looked at (0.98 legible, 0.25 head-over-a-wall, 0.01 shipped as scenery). It renders through the real binaries, so it also
# proves the default reframing works rather than that the source compiles.
.PHONY: vis_gate
# Three samples per SHOT, and every shot. Item 28 found the parser had never read a line of its own input; item 30
# found the sampler: six uniform indices per film landed in 24 of the fleet's 67 shots and never once in shot 0, so 64%
# of the film was passed on the strength of the 36% that happened to be hit. The plan comes from the cut now
# (cut_plan, src/wu_cut.c): first, middle and last frame of every shot, rendered in one process, with the shot's
# median as the verdict and the frame's own floor as the veto. It also re-renders one planned frame alone and requires
# the same reframe angle, because a shot's camera must not depend on which frame was asked for first.
vis_gate: why film2 toon film10
	@sh tools/vis_gate.sh 3

# subject_gate: the reframe solver must protect the body the frame's verdict names. Until item 31 it took one Actor
# and scored every shot on the lead's visibility, so `toon` shot 14 printed "subject 0.00" for a shot whose every
# measured frame read actor B at 1.00, and `why` shots 3 and 4 were orbited 25 and 50 degrees to rescue a body the
# gate was not grading. The autofix line prints the body and the sample now; this gate holds it to the vis line at
# that same frame. WU_RF_BODYA=1 is the control. It used to fail this gate and no longer does: measured at item 69's
# HEAD it passes with 19 near-ties, because no shot in the fleet is left where the two bodies differ by more than the
# tolerance. The control is in the binary and still runs -- the case it was built for is gone, which is a defect of the
# control, and OPEN item 5 says so.
# Both gates render the same cut plan of the same binaries and read it differently, so the pass itself is rendered
# once and shared (tools/vis_pass.sh): the cache is keyed by the binary's content hash, the frame list and every WU_*
# switch, and a hit is checked for a header and one vis line per frame before it is believed. subject_gate therefore
# costs seconds after vis_gate has run, not a second fleet render. WU_VIS_CACHE=off renders it twice again, which is
# how the item that added this measured itself.
.PHONY: subject_gate subjectctl
subject_gate: why film2 toon film10
	@sh tools/subject_gate.sh 3

subjectctl: why film2 toon film10
	@WU_RF_BODYA=1 sh tools/subject_gate.sh 3


# overlap_gate: two bodies in one frame, told apart by their own depth buffers instead of by the 10 cm tolerance that
# absorbs "the same body drawn twice". A body 6 cm behind another used to read 1.00 visible for both, because the band
# that covers the same body's draw-path residue also covers the other body. The probe stages four separations; the
# control (WU_OVL_FLAT=1) restores the single-mask arithmetic and must fail it. The arithmetic itself is the engine's
# (src/wu_mask.c) and the unit suite holds it (wu_test_mask_41), so this gate is the end-to-end half: real meshes,
# real deferred draws, the film's own door.
.PHONY: overlap_probe overlap_gate
overlap_probe: $(CAST_OBJS) $(OBJS)
	$(CC) $(CFLAGS) -Isrc -Itools -o overlap_probe tools/overlap_probe.c $(CAST_OBJS) $(SHIP_OBJS) $(WWW_SRC) -lm

overlap_gate: overlap_probe
	@sh tools/overlap_gate.sh


# framing_gate: the size the shot table asks for must be the size the frame gets, and a film must have more than one
# size. item 43 measured 23 shots of film2 landing 0.302..0.884 but in an uneven ladder with the 0.72 class missing
# entirely and three close-ups collapsed to 0.60, because the guard re-aimed every rejected shot to a hard 0.62. The
# gate reads the binary's own per-shot size line and is run with WU_GUARD_FIXED=1 as its control, which must fail.
.PHONY: framing_gate framingctl
framing_gate: film2
	@sh tools/framing_gate.sh film2

framingctl: film2
	@WU_GUARD_FIXED=1 sh tools/framing_gate.sh film2

.PHONY: run example clean regenerate pedantic headers check

# cutscan -- measure reference films without ffmpeg's scene filter, which is loud about being wrong only at INFO level.
bin/hdrcheck: tools/hdrcheck.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/hdrcheck tools/hdrcheck.c -lm

bin/scriptcheck: tools/scriptcheck.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/scriptcheck tools/scriptcheck.c -lm

bin/pixcount: tools/pixcount.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $<

bin/capscan: tools/capscan.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $<

bin/chanmean: tools/chanmean.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o $@ $<

bin/imgdiff: tools/imgdiff.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/imgdiff tools/imgdiff.c -lm


bin/alloccheck: tools/alloccheck.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/alloccheck tools/alloccheck.c

bin/inccheck: tools/inccheck.c
	@mkdir -p bin
	$(CC) $(CFLAGS) -o bin/inccheck tools/inccheck.c

cutscan: tools/cutscan.c
	$(CC) $(CFLAGS) -o bin/cutscan tools/cutscan.c -lm

.PHONY: cutscan
