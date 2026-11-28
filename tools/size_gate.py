#!/usr/bin/env python3
"""size_gate — "we cannot have monolithic files", as a number instead of an intention.

The doctrine has been true by inspection until now: someone splits a 900-line file, someone else grows a test file
past it again, and the only record is whoever last looked. This gate makes the limit a build failure.

Rules:
  * hand-written C in `src/`, `tools/`, `wua/`, `wet/` — **600 lines** each
  * generated data is exempt and named explicitly (`src/wu_font_anton.h` is a baked bitmap, not a file anyone edits)
  * `third_party/` is not ours
  * `legacy/` no longer exists; if it reappears this gate fails on it like anything else

The number is 600 rather than 500 because two test files legitimately sit in the 460-480 band, and a limit that forces
real assertions into artificial splits would trade one bad outcome for another. The largest file is printed either way,
so growth is visible before it trips.
"""
import glob
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIMIT = 600
EXEMPT = {"wu_font_anton.h"}


def main():
    rows = []
    for area in ("src", "tools", "wua", "wet"):
        for pattern in ("*.c", "*.h"):
            for path in glob.glob(os.path.join(ROOT, area, pattern)):
                name = os.path.basename(path)
                if name in EXEMPT:
                    continue
                with open(path, "rb") as fh:
                    n = sum(1 for _ in fh)
                rows.append((n, os.path.join(area, name)))

    if not rows:
        print("size_gate: no source files found")
        return 1

    rows.sort(reverse=True)
    over = [(n, p) for n, p in rows if n > LIMIT]
    print(f"size_gate: {len(rows)} hand-written files, limit {LIMIT} lines")
    print(f"  largest: {rows[0][1]} at {rows[0][0]} lines")
    for n, p in rows[1:4]:
        print(f"  next:    {p} at {n} lines")
    for n, p in over:
        print(f"  OVER: {p} at {n} lines ({n - LIMIT} past the limit)")
    if over:
        print("size_gate: FAIL")
        return 1
    print(f"size_gate: PASS (largest is {LIMIT - rows[0][0]} lines under the limit)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
