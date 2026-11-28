#!/usr/bin/env python3
"""test_census — is every test function in the tree actually reachable from test_all()?

The failure this exists for: a test file lands in `src/`, is compiled and linked, and is never called — so it
contributes nothing while the suite's reported total quietly means something else. Same shape as the unconnected LUT
and the EXR export pasted into the wrong loop: the unit is fine, the connection is missing.

Reachability, not a direct call. The first version of this tool looked only for calls inside `wu_tests.c` and flagged
`wu_test_y4m_7_a/_b/_c` as unrun — but those are the three parts of a split test, called by the sequencer
`wu_test_y4m_7()` which `test_all()` does call. A test reached through another test still runs; the tool was wrong, and
reported its own bug as a finding.

So: build the call graph across every `wu_tests*.c`, start at the calls made in `wu_tests.c`, and report the
definitions that are unreachable.

Exit 1 on any unreachable test.
"""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")

DEF = re.compile(r"^void\s+(wu_test_\w+)\s*\(\s*void\s*\)", re.M)
CALL = re.compile(r"\b(wu_test_\w+)\s*\(\s*\)")

defined = {}
edges = {}          # caller file -> set of test functions it calls
for path in sorted(glob.glob(os.path.join(SRC, "wu_tests*.c"))):
    text = open(path).read()
    base = os.path.basename(path)
    for m in DEF.finditer(text):
        defined.setdefault(m.group(1), []).append(base)
    # a call site is any `wu_test_x()` that is not the definition line itself
    calls = set()
    for m in CALL.finditer(text):
        line_start = text.rfind("\n", 0, m.start()) + 1
        if text[line_start:m.start()].lstrip().startswith("void "):
            continue                                    # this is the definition, not a call
        calls.add(m.group(1))
    edges[base] = calls

roots = edges.get("wu_tests.c", set())
reachable = set()
frontier = [r for r in roots if r in defined]
while frontier:
    name = frontier.pop()
    if name in reachable:
        continue
    reachable.add(name)
    for base in defined.get(name, []):
        for callee in edges.get(base, ()):
            if callee in defined and callee not in reachable:
                frontier.append(callee)

unrun = sorted(n for n in defined if n not in reachable)
print(f"test_census: {len(defined)} test functions defined, {len(reachable)} reachable from test_all()")
for name in unrun:
    print(f"  NOT RUN: {name} ({', '.join(defined[name])})")
if unrun:
    print("test_census: FAIL")
    sys.exit(1)
print("test_census: PASS (every test on disk is reachable from test_all)")
