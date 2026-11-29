#!/usr/bin/env python3
"""header_check — does every header compile on its own?

"Keep every module self-contained" has a mechanical test: a translation unit whose entire content is
`#include "wu_x.h"` must compile. If it does not, the header is relying on some other header having been included
first, which means every consumer has to know an invisible include order — the exact coupling the rule exists to
prevent.

The failure mode is quiet: headers that are only ever included after `wu_math.h` look fine in every real build, and
the first person to include one on its own gets `unknown type name 'V3'` with no idea why.

Usage:  python3 tools/header_check.py [--fix]
"""
import argparse
import glob
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")

PROBES = {
    # the type a header is most likely to be missing, and the include that provides it
    "V3": '#include "wu_math.h"',
    "M4": '#include "wu_math.h"',
    "uint8_t": "#include <stdint.h>",
    "uint16_t": "#include <stdint.h>",
    "uint32_t": "#include <stdint.h>",
    "uint64_t": "#include <stdint.h>",
    "int8_t": "#include <stdint.h>",
    "size_t": "#include <stddef.h>",
    "FILE": "#include <stdio.h>",
    "va_list": "#include <stdarg.h>",
    "malloc": "#include <stdlib.h>",
    "free": "#include <stdlib.h>",
    "memcpy": "#include <string.h>",
    "memset": "#include <string.h>",
    "strlen": "#include <string.h>",
    "sqrtf": "#include <math.h>",
    "fabsf": "#include <math.h>",
    "tanf": "#include <math.h>",
}


def check(path, text=None):
    with tempfile.NamedTemporaryFile("w", suffix=".c", dir=SRC, delete=False) as f:
        f.write(text if text is not None else f'#include "{os.path.basename(path)}"\n')
        name = f.name
    try:
        r = subprocess.run(["gcc", "-fsyntax-only", "-std=c11", "-Isrc", name],
                           cwd=ROOT, capture_output=True, text=True)
        return r.returncode == 0, r.stderr
    finally:
        os.unlink(name)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--fix", action="store_true")
    args = ap.parse_args()

    # EVERY header, not just the wu_*.h family: `wuapi.h` (the plain-C ABI the .NET side binds to) was outside this glob,
    # so the gate reported 54 headers while 55 existed and quietly never looked at the one header with the most to lose.
    headers = sorted(glob.glob(os.path.join(SRC, "*.h")))
    broken = []
    for path in headers:
        ok, err = check(path)
        if ok:
            continue
        # what is it missing?
        text = open(path).read()
        missing = []
        for token, inc in PROBES.items():
            if token in err and inc not in text and inc not in missing:
                missing.append(inc)
        broken.append((os.path.basename(path), missing, err.strip().splitlines()[:1]))

    total = len(headers)
    if not broken:
        print(f"header_check: {total} headers, every one compiles alone")
        return 0

    print(f"header_check: {len(broken)} of {total} headers do NOT compile alone")
    for name, missing, first in broken:
        hint = ", ".join(missing) if missing else "unknown — read the error"
        print(f"  {name}: needs {hint}")
        if args.fix and missing:
            p = os.path.join(SRC, name)
            text = open(p).read()
            lines = text.split("\n")
            # insert after the include guard's #define, keeping the guard first
            at = next((i for i, ln in enumerate(lines) if ln.startswith("#define")), 0) + 1
            lines[at:at] = missing
            open(p, "w").write("\n".join(lines))
            print(f"    -> inserted {', '.join(missing)}")

    if args.fix:
        print("header_check: re-run without --fix to confirm")
    return 1


if __name__ == "__main__":
    sys.exit(main())
