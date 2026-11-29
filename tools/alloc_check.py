#!/usr/bin/env python3
"""alloc_check — every frame_alloc in a function must have a matching frame_release for the same variable.

Found by a real defect: extracting a test scope into its own file cut one line short and took the `frame_release(&lf)`
with it. The file still balanced its braces, still compiled, and still passed its own assertion — but the frame leaked
on every run, and an unrelated glow check later in the suite started failing because of it.

That is the signature of this class: nothing local looks wrong. The only cheap way to see it is to compare allocations
against releases per function, which is what this does.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIRS = ("src", "wua", "tools", "wet")
ALLOC = re.compile(r"frame_alloc\s*\(\s*&\s*(\w+)")
REL = re.compile(r"frame_release\s*\(\s*&\s*(\w+)")
FUNC = re.compile(r"^[A-Za-z_][\w \*]*\b(\w+)\s*\([^;]*\)\s*$")


def functions(path):
    """Yield (name, start_line, body) for top-level function definitions. Deliberately dumb: brace depth from 0."""
    lines = open(path, encoding="utf-8", errors="replace").read().split("\n")
    i = 0
    while i < len(lines):
        m = FUNC.match(lines[i]) or (FUNC.match(lines[i]) if not lines[i].startswith((" ", "\t", "}", "/*", "*")) else None)
        if m and i + 1 < len(lines) and lines[i + 1].strip().startswith("{"):
            depth = 0
            for j in range(i + 1, len(lines)):
                depth += lines[j].count("{") - lines[j].count("}")
                if depth == 0:
                    yield m.group(1), i + 1, "\n".join(lines[i:j + 1])
                    i = j
                    break
        i += 1


def main():
    bad = 0
    checked = 0
    for d in DIRS:
        base = os.path.join(ROOT, d)
        if not os.path.isdir(base):
            continue
        for name in sorted(os.listdir(base)):
            if not name.endswith(".c"):
                continue
            path = os.path.join(base, name)
            for fn, line, body in functions(path):
                allocs = ALLOC.findall(body)
                rels = REL.findall(body)
                missing = [v for v in allocs if rels.count(v) < allocs.count(v)]
                if missing:
                    bad += 1
                    print(f"  {d}/{name}:{line} {fn}() allocates {', '.join(sorted(set(missing)))} with no matching release")
                checked += 1
    if bad:
        print(f"alloc_check: FAIL — {bad} function(s) leak a frame")
        return 1
    print(f"alloc_check: PASS ({checked} functions, every frame_alloc has a frame_release)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
