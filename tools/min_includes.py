#!/usr/bin/env python3
"""min_includes — which #include lines are actually unnecessary?

"Minimal includes" is a claim, and the only sound way to check it is to remove each include and ask the compiler
whether the file still compiles. Guessing from symbol names gets it wrong in both directions: a header can be needed
for a macro or a typedef that never appears in the source text, and a header can be present purely because it always
has been.

Method: for each translation unit, for each `#include "wu_*.h"` line, delete that one line, run
`gcc -fsyntax-only -std=c11 -Werror=implicit-function-declaration`, and record whether it still compiles. An include
whose removal compiles cleanly is unnecessary *by definition*.

Implicit-function-declaration is promoted to an error so a missing prototype cannot be mistaken for a working build —
without that flag, C89-style implicit declarations make almost every include look removable.

Usage:
    python3 tools/min_includes.py            # report only
    python3 tools/min_includes.py --apply    # drop the unnecessary lines, then rebuild and re-check
"""
import argparse
import glob
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
INC = re.compile(r'^#include "(wu_[A-Za-z0-9_]+\.h)"')


def compiles(text, path):
    """Write text to a temp file next to the original (so relative includes resolve) and syntax-check it."""
    d = os.path.dirname(path)
    fd, tmp = tempfile.mkstemp(suffix=".c", dir=d)
    try:
        with os.fdopen(fd, "w") as fh:
            fh.write(text)
        r = subprocess.run(
            ["gcc", "-fsyntax-only", "-std=c11", "-Isrc", "-Werror=implicit-function-declaration", tmp],
            cwd=ROOT, capture_output=True, text=True)
        return r.returncode == 0, r.stderr
    finally:
        os.unlink(tmp)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--apply", action="store_true")
    args = ap.parse_args()

    total_removed = 0
    for path in sorted(glob.glob(os.path.join(SRC, "wu_*.c"))):
        lines = open(path).read().split("\n")
        incl = [(i, m.group(1)) for i, ln in enumerate(lines) if (m := INC.match(ln))]
        if not incl:
            continue

        ok, err = compiles("\n".join(lines), path)
        if not ok:
            print(f"  {os.path.basename(path)}: does not compile as-is, skipping — {err.strip().splitlines()[:1]}")
            continue

        # GREEDY, one at a time, re-validated after every removal. Testing each include against the ORIGINAL file is
        # unsound: two headers can both declare `Clip`, so each looks removable alone and removing both breaks the
        # build — which is exactly what the first version did to wu_tests.c.
        removable = []
        cur = list(lines)
        changed = True
        while changed:
            changed = False
            here = [(i, m.group(1)) for i, ln in enumerate(cur) if (m := INC.match(ln))]
            for idx, name in here:
                trial = "\n".join(cur[:idx] + cur[idx + 1:])
                ok2, _ = compiles(trial, path)
                if ok2:
                    removable.append((len(removable), name))
                    cur = cur[:idx] + cur[idx + 1:]
                    changed = True
                    break

        if removable:
            print(f"  {os.path.basename(path)}: {len(removable)} of {len(incl)} unnecessary -> "
                  f"{', '.join(n for _, n in removable)}")
            total_removed += len(removable)
            if args.apply:
                open(path, "w").write("\n".join(cur))

    print(f"min_includes: {total_removed} unnecessary include line(s)"
          f"{' removed' if args.apply else ' (report only; pass --apply)'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
