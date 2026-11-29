#!/usr/bin/env python3
"""dupcheck — find functions written twice in src/.

Verification scripting, not shipped code: the user's rule is that Python is for verification and light scripting, and
this is the tool that measures a claim the C cannot measure about itself.

Two passes, because they catch different things:

  1. **Exact** — same function name defined in two places, or two names with byte-identical bodies. This is the
     unambiguous case: literally the same code twice.

  2. **Jaccard over token sets** — bodies that are not identical but share most of their identifiers and operators.
     This is what caught `clamp01`/`cl01` and `rnd`/`frnd` at 1.00: two clamps and two linear congruential generators in
     four files, which no compiler and no test would ever complain about.

A high Jaccard score is a question, not a verdict — `mesh_init` and `mesh_free` score 0.86 for being one line of each.
Read the pair before changing anything, and gate any merge on behaviour: the de-duplication of those four primitives
was proven by the suite staying at 385 and the render hash staying at 4b769e2962d17153.

Usage:  python3 tools/dupcheck.py [--threshold 0.85] [--min-tokens 8]
Exit code 1 if an exact duplicate or a Jaccard pair at or above the threshold exists.
"""
import argparse
import glob
import hashlib
import itertools
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, "src")

FUNC = re.compile(r"\n([A-Za-z_][\w \*]*?)\b(\w+)\(([^;{}]*)\)\s*\{")


def split_functions(text):
    """Yield (name, signature, body) for every definition at any nesting depth."""
    for m in FUNC.finditer(text):
        sig, name = m.group(1).strip(), m.group(2)
        i, depth = m.end() - 1, 0
        end = len(text)
        for j in range(i, len(text)):
            c = text[j]
            if c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0:
                    end = j + 1
                    break
        yield name, sig, text[i:end]


def normalise(body):
    body = re.sub(r"//[^\n]*", "", body)
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    return re.sub(r"\s+", " ", body).strip()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--threshold", type=float, default=0.85)
    ap.add_argument("--min-tokens", type=int, default=8)
    ap.add_argument("--allow", default=os.path.join(HERE, "dupcheck.allow"),
                    help="pairs listed here are documented and do not fail the gate")
    args = ap.parse_args()

    funcs = {}
    # .c AND .h: a duplicated `static inline` in a header is exactly as much double coding as one in a translation
    # unit, and the first version of this tool could not see it — a control appended to wu_num.h passed the gate.
    # EVERY C source in the tree, not just src/wu_*.c. The ABI functions were written twice — once in src/wuapi.c and once
    # in wua/wua_engine.c — and this gate reported 0 findings because it never opened a file outside src/. A duplicate
    # checker with a directory-shaped hole in it is worse than none: it certifies the thing it cannot see.
    units = sorted(glob.glob(os.path.join(SRC, "*.c")) + glob.glob(os.path.join(SRC, "*.h"))
                   + glob.glob(os.path.join(ROOT, "wua", "*.c")) + glob.glob(os.path.join(ROOT, "wua", "*.h")))
    for path in units:
        text = open(path, encoding="utf-8", errors="replace").read()
        for name, sig, body in split_functions(text):
            norm = normalise(body)
            funcs.setdefault(name, []).append({
                "file": os.path.basename(path),
                "sig": sig,
                "size": len(body),
                "hash": hashlib.md5(norm.encode()).hexdigest(),
                "tokens": set(re.findall(r"\w+", norm)),
            })

    bad = 0
    print(f"dupcheck: {len(funcs)} functions in {len(units)} files (.c and .h)")

    for name, defs in sorted(funcs.items()):
        if name == "main" and len(defs) > 1:
            # NOT a duplicate: `main` is the C entry point, and this tree ships two executables (wu3d and wu3d_host).
            # Printed rather than skipped quietly — a gate that silently ignores a name cannot be audited.
            print(f"  entry points: main defined in {[d['file'] for d in defs]} (separate binaries, not compared)")
            continue
        if len(defs) > 1:
            hashes = {d["hash"] for d in defs}
            kind = "IDENTICAL BODY" if len(hashes) == 1 else "SAME NAME"
            print(f"  {kind}: {name} -> {[(d['file'], d['size']) for d in defs]}")
            bad += 1

    # EXACT, across names: the same body under two different names. The same-name pass above cannot see this, and the
    # Jaccard pass misses it when the body is short — the control that appended two identical three-token functions to
    # a header passed the gate for exactly that reason.
    by_body = {}
    for name, defs in funcs.items():
        for d in defs:
            by_body.setdefault(d["hash"], []).append((name, d["file"], d["size"]))
    same_body = {h: v for h, v in by_body.items() if len({x[0] for x in v}) > 1}
    for h, v in sorted(same_body.items(), key=lambda kv: -kv[1][0][2]):
        print(f"  IDENTICAL BODY, different names: {v}")
        bad += 1
    if not same_body:
        print("  identical bodies under different names: none")

    pairs = []
    for a, b in itertools.combinations(sorted(funcs), 2):
        for da in funcs[a]:
            for db in funcs[b]:
                ta, tb = da["tokens"], db["tokens"]
                if len(ta) < args.min_tokens or len(tb) < args.min_tokens:
                    continue
                j = len(ta & tb) / len(ta | tb)
                if j >= args.threshold:
                    pairs.append((j, a, da["file"], b, db["file"], len(ta), len(tb)))

    allowed = set()
    if args.allow and os.path.exists(args.allow):
        for ln in open(args.allow):
            ln = ln.split("#")[0].split()
            if len(ln) == 2:
                allowed.add((ln[0], ln[1]))
                allowed.add((ln[1], ln[0]))

    undocumented = [p for p in pairs if (p[1], p[3]) not in allowed]
    if len(undocumented) != len(pairs):
        print(f"  documented API variants: {len(pairs) - len(undocumented)} (see {os.path.basename(args.allow)})")
    pairs = undocumented

    if pairs:
        print(f"  near-duplicates at Jaccard >= {args.threshold:g}: {len(pairs)}")
        for j, a, fa, b, fb, na, nb in sorted(pairs, reverse=True):
            print(f"    {j:.2f}  {a} ({fa}, {na} tok)  ~  {b} ({fb}, {nb} tok)")
        bad += len(pairs)
    else:
        print(f"  near-duplicates at Jaccard >= {args.threshold:g}: none")

    print(f"dupcheck: {'FAIL' if bad else 'PASS'} ({bad} finding(s))")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
