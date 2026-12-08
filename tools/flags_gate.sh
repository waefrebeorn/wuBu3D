#!/bin/sh
# flags_gate — every flag on the film renderer must be provably connected to the output.
#
# Three of the defects this tree has hit were the same shape: a thing that existed, was correct in isolation, and was not
# wired to what ships. The LUT was complete and the film never called it. `--exr` was pasted into a render loop that was
# not the one running. `--boil=0.02` was wired and produced a sub-pixel shift nobody could see. Each passed every test
# that existed, because the unit was right and the connection was missing.
#
# So this gate renders and compares bytes:
#
#   no flags, twice        -> identical     (the renderer is deterministic)
#   --boil / --grade / --blur -> each differs from the baseline (the flag reaches the pixels)
#   --exr=N                -> writes a file AND leaves the picture byte-identical (an export must not perturb the film)
#
# A flag that parses and does nothing fails here. That is the point. Proven by building a renderer with `--boil` parsed
# and ignored (sed the guard to `if (0 && boil > 0.0f)`) and watching this gate fail on exactly that line.
#
# Note what "identical" means: identical within ONE build. The same film built -O2 and -O3 -march=native gave different
# baselines (91120e1f… vs 24610a52…) because FMA and vectorisation reorder float math — so every comparison here is
# between runs of the same binary, which is what a connected-flag gate needs and all it can honestly claim.
set -e
BIN=${1:-./film_lua}
OUT=${FLAGS_GATE_OUT:-/tmp/flags_gate} # /tmp, not $TMPDIR: the agent scratch disk writes ~2.4 s/MB
mkdir -p "$OUT"
# the --exr case writes into renders/, which is gitignored and therefore absent in a fresh clone: the gate then read
# "ERROR exr: no file was written" and failed on a tree that was fine. The directory is created here, once.
mkdir -p renders

run() { # run <name> <args...>
    name=$1; shift
    # Gate frame cap: every verdict here is same/differs md5 equality over the
    # SAME range, which is range-invariant. film_lua's size is compile-time
    # (WU_FILM_W/H); --from/--to is the lever. Wall time here is WRITE-bound
    # (y4m streaming), so 30 frames/render: full-length was ~10 min of mostly
    # disk. The exr run exports frame 25 (in range) so its y4m still compares
    # byte-equal to base -- the export must not perturb the picture.
    timeout 120 "$BIN" "$OUT/$name.y4m" "$OUT/$name.wav" --from=0 --to=29 "$@" >/dev/null 2>&1
}

run base
run base2
run boil --boil=0.05
run grade --grade=1.0
run blur  --blur
run spline --spline
run dust  --dust=600
run key   --key=0.60
run bounce --bounce=0.0
run spec   --spec=2.0 --rough=0.25
run exp    --exp=0.7
run dof    --dof=1.2:1.0
run exr   --exr=25

md5() { md5sum "$1" | cut -d' ' -f1; }
B=$(md5 "$OUT/base.y4m")

fail=0
same() { if [ "$(md5 "$OUT/$1.y4m")" = "$B" ]; then echo "  $1: identical to the baseline (as required)"; else echo "  ERROR $1: differs from the baseline but must not"; fail=1; fi; }
differs() { if [ "$(md5 "$OUT/$1.y4m")" != "$B" ]; then echo "  $1: changes the picture (as required)"; else echo "  ERROR $1: parsed but the picture is byte-identical — the flag is not connected"; fail=1; fi; }

echo "flags_gate: baseline $B"
same base2
differs boil
differs grade
differs blur
differs spline
differs dust
differs key
differs bounce
differs spec
differs exp
differs dof
if [ -f renders/film_frame025.exr ] && [ -s renders/film_frame025.exr ]; then
    echo "  exr: wrote renders/film_frame025.exr ($(wc -c <renders/film_frame025.exr) bytes)"
else
    echo "  ERROR exr: no file was written"; fail=1
fi
# the export is a side effect: the film it exports must be the film it would have written anyway
if [ "$(md5 "$OUT/exr.y4m")" = "$B" ]; then echo "  exr: picture unchanged by the export (as required)"; else echo "  ERROR exr: exporting changed the render"; fail=1; fi

if [ "$fail" = "0" ]; then echo "flags_gate: PASS (boil, grade, blur, spline, dust, key, bounce, spec, exp, dof connected; export side-effect free)"; else echo "flags_gate: FAIL"; exit 1; fi
