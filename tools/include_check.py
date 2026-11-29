#!/usr/bin/env python3
"""include_check — an unused project #include, PROVEN by removing it and compiling.

The heuristic version of this gate (does the file mention any function the header declares?) produced 41 findings and
several were wrong: `wu_tests.h` supplies the CHECK macro, `wu_mesh.h` supplies the Mesh type, and a file can use a
header's types without calling a single one of its functions. A gate with false positives is worse than no gate, because
it teaches people to skim its output.

So this version proves each finding instead of asserting it: copy the translation unit, delete the include line, compile
syntax-only with the same include paths. If it still compiles, the include was genuinely unnecessary. If it fails, the
include stays and nothing is printed.

Cost is one compiler run per candidate. That is the price of a finding you can act on.
"""
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"[^\n]*\n', re.M)
CFLAGS = ["-std=c11", "-fsyntax-only", "-Isrc", "-Iwua", "-Ithird_party/Wua/src"]


def try_without(path, lineno_text):
    """Return True if the file compiles with that include line removed."""
    text = open(path, encoding="utf-8", errors="replace").read()
    stripped = text.replace(lineno_text, "", 1)
    with tempfile.NamedTemporaryFile("w", suffix=".c", delete=False, dir="/tmp") as tmp:
        tmp.write(stripped)
        tmppath = tmp.name
    try:
        r = subprocess.run(["gcc"] + CFLAGS + ["-I" + os.path.dirname(os.path.relpath(path, ROOT)) or "."] + [tmppath],
                           cwd=ROOT, capture_output=True, text=True)
        return r.returncode == 0
    finally:
        os.unlink(tmppath)


def main():
    findings = []
    checked = 0
    # src/ only, deliberately. The engine modules build under one flag set, so a removal proven here is proven. The
    # wua/ and tools/ hosts compile with -DWU_HAVE_WUA (and tools/ with per-target defines), so an include that
    # disappears cleanly under -fsyntax-only can still be load-bearing in the real build: `wu_film.h` and the `Wu` type
    # are both used only on that path. 55 of 57 findings were in those two directories and every one of them broke a
    # build when removed. A gate that reports what it cannot prove teaches people to skim it.
    for d in ("src",):
        base = os.path.join(ROOT, d)
        if not os.path.isdir(base):
            continue
        for name in sorted(os.listdir(base)):
            if not name.endswith(".c"):
                continue
            path = os.path.join(base, name)
            text = open(path, encoding="utf-8", errors="replace").read()
            own = name.replace(".c", ".h")
            for m in INCLUDE.finditer(text):
                inc = m.group(1)
                if os.path.basename(inc) == own or inc.startswith("../"):
                    continue
                checked += 1
                if try_without(path, m.group(0)):
                    findings.append(f"  {d}/{name}: {inc}")
    if findings:
        print("\n".join(findings))
        print(f"include_check: FAIL — {len(findings)} provably unused include(s) of {checked} project includes")
        return 1
    print(f"include_check: PASS ({checked} project includes; none removable)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
