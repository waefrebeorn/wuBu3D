#!/usr/bin/env python3
"""split_tests.py — cut src/wu_tests.c into a harness plus a few test translation units.

The test file was 3,402 lines and one function, which made it the largest file in the repo and the one every future
change had to load. It is also the file where a monolith costs the most: nothing else is recompiled when a test is
edited, and nothing else needs to be *read* to edit a test.

Two rules make the split safe, and both are the point:

  * **Cut only at top-level block boundaries.** The body of test_all is a sequence of `{ ... }` blocks, each with its
    own locals, so any boundary between them is a valid function boundary. Blocks are found by brace matching that
    respects strings, chars and comments — a naive brace count gets this wrong on the first printf with a quote.
  * **Split into contiguous RUNS, never by topic.** Grouping by domain would reorder the calls, and the tests print in
    call order. Contiguous runs keep the output byte-identical, which is the only real proof that a structural change
    changed nothing. `diff` on stdout before and after is the gate.

Each emitted file is named after the first CHECK prefix in its run, so the names describe what is in them.

    python3 tools/split_tests.py [--apply]
"""
import os
import re
import sys

SRC = "src/wu_tests.c"
HDR = "src/wu_tests.h"
TARGET_FILES = 8


def blocks(lines, start):
    """Yield (first_line, last_line) of each top-level block in test_all's body, 1-indexed, inclusive."""
    depth = 0
    begin = None
    i = start
    in_str = in_chr = in_line = in_block = False
    while i < len(lines):
        line = lines[i]
        j = 0
        while j < len(line):
            c = line[j]
            nxt = line[j + 1] if j + 1 < len(line) else ""
            if in_line:
                break
            if in_block:
                if c == "*" and nxt == "/":
                    in_block = False
                    j += 2
                    continue
                j += 1
                continue
            if in_str:
                if c == "\\":
                    j += 2
                    continue
                if c == '"':
                    in_str = False
                j += 1
                continue
            if in_chr:
                if c == "\\":
                    j += 2
                    continue
                if c == "'":
                    in_chr = False
                j += 1
                continue
            if c == "/" and nxt == "/":
                in_line = True
                break
            if c == "/" and nxt == "*":
                in_block = True
                j += 2
                continue
            if c == '"':
                in_str = True
            elif c == "'":
                in_chr = True
            elif c == "{":
                if depth == 0:
                    begin = i
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0 and begin is not None:
                    yield (begin, i)
                    begin = None
            j += 1
        in_line = False
        i += 1


def prefix_of(text):
    m = re.search(r'CHECK\([^;]*?"([a-z0-9]+):', text, re.S)
    return m.group(1) if m else "misc"


def main():
    apply = "--apply" in sys.argv
    lines = open(SRC).read().splitlines(keepends=True)

    # the body of test_all is everything after its opening brace
    fn = next(i for i, l in enumerate(lines) if l.startswith("void test_all(void)"))
    body_start = next(i for i in range(fn, len(lines)) if lines[i].rstrip().endswith("{")) + 1
    # and before the final closing brace of the file
    body_end = max(i for i, l in enumerate(lines) if l.strip() == "}")

    blks = [b for b in blocks(lines, body_start) if b[1] < body_end]
    print("blocks: %d (lines %d..%d)" % (len(blks), body_start, body_end))

    total = sum(e - s + 1 for s, e in blks)
    per = total // TARGET_FILES
    runs, cur, size = [], [], 0
    for s, e in blks:
        cur.append((s, e))
        size += e - s + 1
        if size >= per and len(runs) < TARGET_FILES - 1:
            runs.append(cur)
            cur, size = [], 0
    if cur:
        runs.append(cur)
    print("runs: %d, sizes: %s" % (len(runs), [sum(e - s + 1 for s, e in r) for r in runs]))

    # the preamble stops BEFORE `void test_all(void)` and its brace: slicing at body_start would keep the
    # function header and emit a second test_all, which the compiler reports as "expected declaration at end of input"
    fn_line = next(i for i, l in enumerate(lines) if l.startswith("void test_all(void)"))
    preamble = "".join(lines[:fn_line]).rstrip() + "\n"
    if not apply:
        for r in runs:
            txt = "".join("".join(lines[s:e + 1]) for s, e in r)
            print("  run %-12s %5d lines  first: %s" % (prefix_of(txt), len(txt.splitlines()), txt.splitlines()[0].strip()[:60]))
        return 0

    # ---- shared harness header: every include the tests use, in one place, plus the externs ----
    incs = [l for l in lines[:body_start] if l.startswith("#include")]
    helpers_start = next(i for i, l in enumerate(lines) if l.startswith("/* ------") )
    helpers = "".join(lines[helpers_start:body_start])
    with open(HDR, "w") as f:
        f.write("/* wu_tests.h — the shared harness for the test translation units.\n\n"
                "The tests used to be one 3,400-line function in one file. They are now one file per contiguous run of\n"
                "blocks plus this header, which exists so every test unit sees the same includes and the same counters\n"
                "and none of them needs a private copy. Includes are deliberately ALL of them: a test file that has to\n"
                "work out which header a symbol comes from is a test file nobody edits.\n*/\n"
                "#ifndef WU_WU_TESTS_H\n#define WU_WU_TESTS_H\n\n")
        for l in incs:
            f.write(l if l.endswith("\n") else l + "\n")
        f.write("\n#include <stdio.h>\n#include <string.h>\n#include <stdlib.h>\n\n"
                "extern int g_pass, g_fail;\n\n")
        # Prototypes, NOT the definitions: the helpers stay defined once in wu_tests.c, and a header included by
        # eight translation units must not define anything or the link gets eight copies of run_fixed.
        for l in helpers.splitlines():
            st = l.rstrip()
            if not st or st.startswith(("/*", " ", "\t", "#", "}", "{")):
                continue
            if st.endswith(")") and "(" in st:                       # a definition signature
                f.write(st + ";\n")
            elif st.endswith(";") and "(" not in st:                  # a variable definition
                f.write("extern " + st + "\n")
        f.write("\n#endif /* WU_WU_TESTS_H */\n")

    calls = []
    for k, r in enumerate(runs):
        txt = "".join("".join(lines[s:e + 1]) for s, e in r)
        name = "%s_%d" % (prefix_of(txt), k)
        path = "src/wu_tests_%s.c" % name
        body = []
        for s, e in r:
            body.append("".join(lines[s:e + 1]))
        with open(path, "w") as f:
            f.write("/* wu_tests_%s — test blocks %d..%d of the former single test function.\n"
                    "   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's\n"
                    "   output is unchanged by the split. */\n" % (name, k + 1, len(runs)))
            f.write('#include "wu_tests.h"\n\n')
            f.write("void wu_test_%s(void)\n{\n" % name)
            f.write("".join(body))
            f.write("}\n")
        calls.append("wu_test_%s" % name)
        print("wrote", path, len(body), "chunks")

    # ---- the harness keeps the preamble and calls the units in the original order ----
    with open(SRC, "w") as f:
        f.write(preamble)
        for c in calls:
            f.write("void %s(void);\n" % c)
        f.write("\nvoid test_all(void)\n{\n")
        for c in calls:
            f.write("    %s();\n" % c)
        f.write("}\n")
    print("rewrote", SRC, "with", len(calls), "calls")
    return 0


if __name__ == "__main__":
    sys.exit(main())
