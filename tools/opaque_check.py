#!/usr/bin/env python3
"""opaque_check — a type with a heap constructor must not expose its fields in a header.

The rule this project settled on by measurement: **handles are opaque, values are open.** A `X *x_new(...)` type is a
handle — callers hold a pointer and call functions. A `Frame` or a `V3` is a value — callers index its fields in hot
loops, and hiding them behind accessors costs indirection on every pixel.

The measurement behind that rule is in docs/OPAQUE.md. This gate protects the side of it that can regress silently: it is
easy to add a constructor to a struct that is still fully defined in its header, and nothing breaks — the header just
becomes a place where every caller can reach in. Converting that later is the expensive direction.

Cross-struct access counting is NOT a usable measurement (a struct with fields named x/y/z "has" hundreds of accesses in
files that never mention it), so this gate does not try to count; it checks the one property that is decidable from the
header alone.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
base = os.path.join(ROOT, "src")

# Both declaration forms: `typedef struct { ... } Name;` and `typedef struct Tag { ... } Name;`. The first version
# matched only the anonymous form, so `Frame` — declared with a tag — was never in the exposed set, and the negative
# control walked through the gate a second time.
DEFINED = re.compile(r"typedef\s+struct\s*\w*\s*\{(.*?)\}\s*(\w+)\s*;", re.S)


def main():
    exposed = {}          # struct name -> (header, field count)
    exempt = {}           # reason -> header, for types that stay open on purpose
    constructors = set()  # struct names with a X *x_new(...) style constructor
    for name in sorted(os.listdir(base)):
        path = os.path.join(base, name)
        if not name.endswith(".h"):
            continue
        text = open(path, encoding="utf-8", errors="replace").read()
        clean = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
        for m in DEFINED.finditer(clean):
            fields = len([l for l in m.group(1).split(";") if l.strip()])
            exposed[m.group(2)] = (name, fields)
        # Exemptions live in the header, next to the type, and are PRINTED on every run: `/* wu-opaque-exempt: reason */`
        for m in re.finditer(r"/\*\s*wu-opaque-exempt:\s*(.*?)\s*\*/", text, re.S):
            exempt[m.group(1)] = name
        # ANY function returning a pointer to the type, not just one named *_new: the first version keyed on the `_new`
        # suffix and the negative control (`Frame *frame_create_probe(...)`) walked straight through it. A gate whose
        # detection is a naming convention is defeated by the first person who names things differently.
        for m in re.finditer(r"\b(\w+)\s*\*\s*\w+\s*\(", clean):
            constructors.add(m.group(1))

    for reason, hdr in sorted(exempt.items()):
        print(f"  exempt ({hdr}): {' '.join(reason.split())}")
    bad = [n for n in sorted(constructors) if n in exposed and not any(n in r for r in exempt)]
    for n in bad:
        hdr, fields = exposed[n]
        print(f"  {n}: has a constructor and {fields} fields exposed in {hdr}")
    if bad:
        print(f"opaque_check: FAIL — {len(bad)} handle type(s) expose their fields")
        print("  Move the definition into the .c and add accessors, or drop the constructor and make it a value type.")
        return 1
    print(f"opaque_check: PASS ({len(constructors)} heap-constructed types, all opaque; "
          f"{len(exposed)} value types open by design)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
