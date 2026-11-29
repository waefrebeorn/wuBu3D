#!/usr/bin/env python3
"""usage_audit — which public functions does nothing outside their own module actually call?

`wu_lut` was complete, gated and unused: the engine could grade a frame and the film never asked it to. No test fails
when a finished component is simply not wired in, so the only way to find the next one is to count call sites.

For every function PROTOTYPED in a `src/wu_*.h`, count mentions in every `.c` other than the module that owns the
header. Three buckets:

  * **production** — called from a .c that is not a test. The feature is in the product.
  * **tests only** — called from `wu_tests_*`. Real code with no consumer: the LUT case exactly.
  * **nothing** — declared, defined, and never called anywhere. Either dead API or a feature nobody wired up.

Counts are textual (a call, a mention in a comment and a function pointer all look the same to grep), so treat the
lists as questions to read, not verdicts. That is the same rule as the Jaccard pass in dupcheck.

Usage:  python3 tools/usage_audit.py [--module wu_lut]
"""
import argparse
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")

PROTO = re.compile(r"^[A-Za-z_][\w \*]*?\b(\w+)\s*\([^;{}]*\)\s*;", re.M)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--module", help="only report this module (e.g. wu_dof)")
    args = ap.parse_args()

    headers = {os.path.basename(h): h for h in sorted(glob.glob(os.path.join(SRC, "wu_*.h")))}
    # tools/ counts as production: the film, the raster bench and the probes are the product's consumers. Leaving them
    # out made the first run report 211 "tests only" functions, including the whole of wu_post and wu_y4m, which
    # film_cut.c calls every frame. A scope error in the audit reads exactly like a finding.
    sources = sorted(glob.glob(os.path.join(SRC, "wu_*.c"))
                     + glob.glob(os.path.join(ROOT, "tools", "*.c")))
    APP = os.path.join(ROOT, "tools")

    prod, testonly, unused = [], [], []
    for hname, hpath in headers.items():
        stem = hname[:-2]
        owner_c = os.path.join(SRC, stem + ".c")
        if args.module and stem != args.module:
            continue
        text = open(hpath).read()
        names = sorted({m.group(1) for m in PROTO.finditer(text)})
        for fn in names:
            if fn in {"if", "for", "while", "switch", "return", "sizeof"}:
                continue
            calls_prod, calls_test = 0, 0
            for c in sources:
                if c == owner_c or c.endswith("_tests.c") and stem == "wu_tests":
                    continue
                t = open(c).read()
                n = len(re.findall(r"\b" + re.escape(fn) + r"\s*\(", t))
                if n == 0:
                    continue
                if os.path.basename(c).startswith(("wu_tests",)):
                    calls_test += n
                else:
                    calls_prod += n
            entry = (stem, fn, calls_prod, calls_test)
            if calls_prod:
                prod.append(entry)
            elif calls_test:
                testonly.append(entry)
            else:
                unused.append(entry)

    total = len(prod) + len(testonly) + len(unused)
    print(f"usage_audit: {total} public functions")
    print(f"  production  {len(prod):4}  called from a non-test unit")
    print(f"  TESTS ONLY  {len(testonly):4}  the wu_lut shape: implemented, gated, never shipped")
    print(f"  nothing     {len(unused):4}  declared and never called")

    # The MODULE rollup, computed rather than eyeballed. A module is dead only when NONE of its prototypes has a
    # production call site; counting module names that appear in the tests-only list instead gave "44 modules" against a
    # real figure of a fraction of that, because `wu_shade` appears there for a couple of helpers while `shade_pixel`
    # runs on every pixel of every frame.
    prod_by = {}
    for stem, _fn, _p, _t in prod:
        prod_by[stem] = prod_by.get(stem, 0) + 1
    seen = {stem for stem, _fn, _p, _t in prod + testonly + unused}
    dead = sorted(s for s in seen if prod_by.get(s, 0) == 0)
    print(f"\n  modules with NO production consumer: {len(dead)} of {len(seen)}")
    for stem in dead:
        n_test = sum(1 for s, _f, _p, _t in testonly if s == stem)
        n_none = sum(1 for s, _f, _p, _t in unused if s == stem)
        print(f"    {stem:16} {n_test:3} tests-only, {n_none:3} never called")

    if testonly:
        print("\n  tests only, by module:")
        by = {}
        for stem, fn, _, _ in testonly:
            by.setdefault(stem, []).append(fn)
        for stem in sorted(by, key=lambda s: -len(by[s])):
            print(f"    {stem:14} {len(by[stem]):3}  {', '.join(sorted(by[stem])[:6])}"
                  f"{' …' if len(by[stem]) > 6 else ''}")

    if unused:
        print("\n  never called, by module:")
        by = {}
        for stem, fn, _, _ in unused:
            by.setdefault(stem, []).append(fn)
        for stem in sorted(by, key=lambda s: -len(by[s])):
            print(f"    {stem:14} {len(by[stem]):3}  {', '.join(sorted(by[stem])[:6])}"
                  f"{' …' if len(by[stem]) > 6 else ''}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
