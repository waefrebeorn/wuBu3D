#!/usr/bin/env python3
"""dead_modules — stop the dead-module list from growing silently.

A module with no production call site is where an agent will re-implement something that already exists, because a
context window shows it the header and never shows it the callers. Fifteen modules are in that state today. Some of them
are legitimately dormant (a film has no characters to skin yet); none of them should be joined by a sixteenth without
somebody deciding so.

This gate does not demand zero. It demands that the set be KNOWN:
  * a module that becomes dead and is not in the baseline  -> FAIL (new dead code)
  * a module in the baseline that is now consumed          -> FAIL (stale baseline; delete the line)
Both directions matter: a baseline that only checks one way rots into a list of modules somebody once worried about.

The baseline lives in docs/dead_modules.baseline, one module name per line, with a reason in docs/UNUSED.md.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASELINE = os.path.join(ROOT, "docs", "dead_modules.baseline")


def dead_modules():
    out = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "usage_audit.py")],
                         cwd=ROOT, capture_output=True, text=True).stdout
    m = re.search(r"modules with NO production consumer: \d+ of \d+\n((?:\s+\w+\s+\d+ tests-only.*\n)+)", out)
    if not m:
        print("dead_modules: could not parse usage_audit output (the gate is broken, not the tree)")
        return None
    return sorted(line.split()[0] for line in m.group(1).strip().splitlines())


def main():
    dead = dead_modules()
    if dead is None:
        return 2
    if not os.path.exists(BASELINE):
        print(f"dead_modules: no baseline at {BASELINE}")
        return 2
    base = sorted(l.strip() for l in open(BASELINE) if l.strip() and not l.startswith("#"))
    new = [m for m in dead if m not in base]
    fixed = [m for m in base if m not in dead]
    if new:
        print(f"dead_modules: FAIL — {len(new)} module(s) newly dead: {', '.join(new)}")
        print("  Either wire it into the product or add it to docs/dead_modules.baseline WITH a reason in docs/UNUSED.md.")
        return 1
    if fixed:
        print(f"dead_modules: FAIL — baseline lists module(s) that now have a production consumer: {', '.join(fixed)}")
        print("  Delete those lines from docs/dead_modules.baseline — a stale exemption hides the next regression.")
        return 1
    print(f"dead_modules: PASS ({len(dead)} known-dormant modules, none new)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
