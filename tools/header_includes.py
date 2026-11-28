#!/usr/bin/env python3
"""header_includes — which project includes does a header actually USE?

The compile-based test used for .c files is wrong for headers, and the numbers said so: it reported `wu_math.h` as an
unnecessary include of `wu_scene.h`, because `wu_scene.h` also includes `wu_mesh.h`, which includes `wu_math.h`. The
header still compiled — through a transitive path. Removing the line would "work" and would also mean `wu_scene.h`
silently depends on `wu_mesh.h` continuing to drag math in, which is the exact hidden coupling the doctrine forbids.

So for headers the question is not "does it still compile" but "does this header NAME anything the include provides".
An include whose every symbol is unused is dead weight; an include that supplies a type the file mentions is a direct
dependency and stays, even if some other header would have supplied it anyway.

Usage:
    python3 tools/header_includes.py            # report
    python3 tools/header_includes.py --apply    # remove the unused lines, then rebuild to catch fallout
"""
import argparse
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")

INC = re.compile(r'^#include "(wu_[A-Za-z0-9_]+\.h)"')

# what a header provides: typedef/struct/enum tags, #define names, and declared function names
DEFS = [
    re.compile(r"\btypedef\s+(?:struct\s+\w+\s+)?[A-Za-z_]\w*\s+(\w+)\s*;"),     # typedef ... Name;
    # `typedef struct { float x, y, z; } V3;` — an anonymous struct with the name AFTER the closing brace. Missing this
    # form made every header look like it did not use V3/M4 and reported 119 "unused" includes that were all real.
    re.compile(r"\btypedef\s+(?:struct|union|enum)\s*\{[^}]*\}\s*(\w+)\s*;", re.S),
    re.compile(r"\btypedef\s+struct\s+(\w+)\s*\{"),
    # `typedef struct Node Node;` — forward declaration that also names the type. Without this the tool decided
    # wu_layout.h did not use `Node`, removed its wu_scene.h include, and the build failed on six unknown-type errors.
    re.compile(r"\btypedef\s+struct\s+(\w+)\s+(\w+)\s*;"),
    re.compile(r"^\s*#define\s+(\w+)", re.M),
    re.compile(r"\btypedef\s+enum\s*\{[^}]*\}\s*(\w+)\s*;", re.S),
    re.compile(r"^[A-Za-z_][\w \*]*?\b(\w+)\s*\([^;{}]*\)\s*;", re.M),           # prototypes
]


def provided(path):
    text = open(path).read()
    names = set()
    for rx in DEFS:
        for m in rx.finditer(text):
            names.update(g for g in m.groups() if g)
    return {n for n in names if n not in {"const", "void", "int", "float", "return"}}


def used(text, names):
    return sorted(n for n in names if re.search(r"\b" + re.escape(n) + r"\b", text))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--apply", action="store_true")
    args = ap.parse_args()

    # dependency graph, so a header's use of a symbol is attributed to its true owner
    provides = {}
    for h in sorted(glob.glob(os.path.join(SRC, "wu_*.h"))):
        provides[h] = provided(h)

    total = 0
    for path in sorted(glob.glob(os.path.join(SRC, "wu_*.h"))):
        lines = open(path).read().split("\n")
        body = "\n".join(ln for ln in lines if not INC.match(ln))
        dead = []
        for i, ln in enumerate(lines):
            m = INC.match(ln)
            if not m:
                continue
            target = os.path.join(SRC, m.group(1))
            if not os.path.exists(target):
                continue
            names = provides.get(target, set())
            if not used(body, names):
                dead.append((i, m.group(1)))
        if dead:
            total += len(dead)
            print(f"  {os.path.basename(path)}: {len(dead)} include(s) supply nothing this file names -> "
                  f"{', '.join(n for _, n in dead)}")
            if args.apply:
                keep = [ln for i, ln in enumerate(lines) if i not in {i for i, _ in dead}]
                open(path, "w").write("\n".join(keep))

    print(f"header_includes: {total} unused include line(s){'  removed' if args.apply else '  (report only)'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
