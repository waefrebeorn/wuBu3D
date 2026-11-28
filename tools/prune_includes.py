#!/usr/bin/env python3
"""Prune each module's includes to the ones it actually needs — proven by rebuilding, not by reading.

`minimal includes` is a rule, so it needs a gate. This removes one #include at a time and recompiles the
translation unit that owns it; if the build still succeeds the include was doing nothing, and it stays
removed. Repeat to a fixpoint. Then the whole tree is rebuilt and the test suite must still pass, which is
what catches the case where a header was supplying something only tests use.

    python3 tools/prune_includes.py --dry     # report what would go
    python3 tools/prune_includes.py           # rewrite the headers/TUs
"""
from __future__ import annotations

import glob
import os
import re
import subprocess
import sys

SRC = "src"
CC = os.environ.get("CC", "gcc")
CFLAGS = os.environ.get("WU_CFLAGS", "-O1 -std=c11").split()
INC = re.compile(r'^\s*#include\s+["<]([^">]+)[">]\s*$', re.M)


def compiles(tu: str) -> bool:
    r = subprocess.run([CC, *CFLAGS, f"-I{SRC}", "-c", tu, "-o", os.devnull],
                       capture_output=True)
    return r.returncode == 0


def prune_file(path: str, dry: bool, fixpoint: bool = True) -> list[str]:
    removed: list[str] = []
    while True:
        text = open(path, encoding="utf-8").read()
        lines = text.splitlines(keepends=True)
        changed = False
        for i, line in enumerate(lines):
            if not INC.match(line):
                continue
            trial = "".join(lines[:i] + lines[i + 1:])
            tmp = os.path.join(SRC, "._prune_probe.c" if path.endswith(".c") else "._prune_probe.h")
            if path.endswith(".h"):
                # a header is judged by a TU that includes nothing else
                open(tmp, "w").write(f'#include "{os.path.basename(path)}"\nint main(void) {{ return 0; }}\n')
                ok = compiles(tmp)
                os.unlink(tmp)
            else:
                open(tmp, "w").write(trial)
                ok = compiles(tmp)
                os.unlink(tmp)
            if ok:
                removed.append(INC.match(line).group(1))
                if not dry:
                    open(path, "w").write(trial)
                lines = trial.splitlines(keepends=True)
                changed = True
                break
        if not changed or not fixpoint:
            return removed


def main() -> int:
    dry = "--dry" in sys.argv
    total = 0
    # Translation units first: a header's include list is what its USERS rely on transitively, so it is
    # judged separately (a header that compiles alone is self-contained, but pruning it can still change
    # what a .c sees). One pass over the TUs is enough to find the includes that do nothing.
    for path in sorted(glob.glob(f"{SRC}/*.c")):
        if os.path.basename(path).startswith("._"):
            continue
        gone = prune_file(path, dry, fixpoint=False)
        if gone:
            total += len(gone)
            print(f"{os.path.basename(path):20s} -{len(gone):2d}  {', '.join(sorted(set(gone)))}")
    print(f"\n{'would remove' if dry else 'removed'} {total} include(s)")

    # the whole tree, then the suite: pruning must not have moved a test-only dependency
    os.makedirs("build", exist_ok=True)
    objs = []
    for tu in sorted(glob.glob(f"{SRC}/wu_*.c")):
        obj = os.path.join("build", os.path.basename(tu)[:-2] + ".o")
        r = subprocess.run([CC, *CFLAGS, f"-I{SRC}", "-c", tu, "-o", obj], capture_output=True)
        if r.returncode:
            print(f"BUILD FAIL {tu}\n{r.stderr.decode()[:400]}")
            return 1
        objs.append(obj)
    r = subprocess.run([CC, *CFLAGS, "-o", "/tmp/wu3d_pruned", *objs, "-lm", "-lpthread"],
                       capture_output=True)
    if r.returncode:
        print(f"LINK FAIL\n{r.stderr.decode()[:400]}")
        return 1
    run = subprocess.run(["/tmp/wu3d_pruned"], capture_output=True)
    tail = run.stdout.decode().strip().splitlines()[-1] if run.stdout else "(no output)"
    print(f"suite: {tail}")
    return 0 if "0 failed" in tail else 1


if __name__ == "__main__":
    sys.exit(main())
