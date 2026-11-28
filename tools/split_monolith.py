#!/usr/bin/env python3
"""Split wu3d.c into self-contained modules, mechanically, from explicit line ranges.

No code is retyped: each module's text is a slice of the monolith, so the split cannot silently
change behaviour. The ranges below were read off the section markers and the definition lines.

    python3 tools/split_monolith.py --check   # every line accounted for exactly once
    python3 tools/split_monolith.py           # writes src/*.h and src/*.c
"""
import os
import re
import sys

SRC = "wu3d.c"
OUT = "src"

# name -> (ranges, emits_tu)
MODULES = {
    "wu_math":     ([(40, 105), (884, 885)], False),
    "wu_frame":    ([(845, 883), (916, 918)], False),
    "wu_camera":   ([(799, 844), (1456, 1477)], True),
    "wu_shade":    ([(886, 915), (919, 993), (1124, 1188)], True),
    "wu_raster":   ([(994, 1123)], True),
    "wu_mesh":     ([(106, 270)], True),
    "wu_scene":    ([(271, 377)], True),
    "wu_layout":   ([(378, 454)], True),
    "wu_anim":     ([(455, 558)], True),
    "wu_cartoon":  ([(559, 676)], True),
    "wu_logic":    ([(677, 798)], True),
    "wu_text":     ([(1189, 1303)], True),
    "wu_grade":    ([(1304, 1322)], True),
    "wu_shadow":   ([(1323, 1414)], True),
    "wu_ink":      ([(1415, 1455)], True),
    "wu_render":   ([(1478, 1529), (1530, 1539), (2442, 2663)], True),
    "wu_tests":    ([(30, 39), (1540, 2389)], True),
    "wu_main":     ([(2390, 2441), (2664, 2774)], True),
}

HEAD = (1, 28)

# Each module's header pulls in exactly the headers its own declarations need.
DEPS = {
    "wu_math": [],
    "wu_frame": ["wu_math", "wu_camera"],
    "wu_camera": ["wu_math"],
    "wu_shade": ["wu_math", "wu_frame"],
    "wu_raster": ["wu_math", "wu_frame"],
    "wu_mesh": ["wu_math"],
    "wu_scene": ["wu_math", "wu_mesh"],
    "wu_layout": ["wu_math", "wu_scene"],
    "wu_anim": ["wu_math"],
    "wu_cartoon": ["wu_math"],
    "wu_logic": ["wu_math"],
    "wu_text": ["wu_math", "wu_scene", "wu_camera", "wu_frame"],
    "wu_grade": ["wu_math", "wu_frame"],
    "wu_shadow": ["wu_math", "wu_frame", "wu_scene"],
    "wu_ink": ["wu_math", "wu_frame"],
    "wu_render": ["wu_math", "wu_mesh", "wu_scene", "wu_camera", "wu_frame", "wu_shade", "wu_shadow",
                  "wu_ink"],
    "wu_tests": ["wu_math", "wu_mesh", "wu_scene", "wu_layout", "wu_anim", "wu_cartoon", "wu_logic",
                 "wu_camera", "wu_frame", "wu_shade", "wu_raster", "wu_text", "wu_grade", "wu_shadow",
                 "wu_ink", "wu_render"],
    "wu_main": ["wu_math", "wu_mesh", "wu_scene", "wu_camera", "wu_frame", "wu_text", "wu_grade",
                "wu_render", "wu_shadow", "wu_ink"],
}

STD_INCLUDES = ["<math.h>", "<stdint.h>", "<stddef.h>", "<stdlib.h>", "<string.h>", "<stdio.h>"]
TU_EXTRA = {"wu_render": ["<pthread.h>", "<time.h>"], "wu_tests": ["<stdio.h>"],
            "wu_main": ["<time.h>", "<pthread.h>"], "wu_shade": ["<time.h>"],
            "wu_camera": []}


def load():
    with open(SRC, encoding="utf-8") as fh:
        return fh.read().splitlines(keepends=True)


def slice_module(lines, ranges):
    out = []
    for a, b in ranges:
        out.extend(lines[a - 1:b])
    return "".join(out)


def drop_static(text):
    """A module boundary is a real boundary: exported functions lose `static`. Inline helpers keep it."""
    text = re.sub(r"^static (?!inline)(?=[A-Za-z_])", "", text, flags=re.MULTILINE)
    return text


def typedefs(text):
    out = []
    for m in re.finditer(r"^typedef (?:struct|enum)\b.*?^\} [A-Za-z_][A-Za-z0-9_]*;",
                         text, flags=re.MULTILINE | re.DOTALL):
        d = m.group(0)
        if d not in out:
            out.append(d)
    for m in re.finditer(r"^typedef [^;{\n]+;", text, flags=re.MULTILINE):
        d = m.group(0)
        if d not in out:
            out.append(d)
    return out


def protos(text):
    out = []
    pat = re.compile(r"^([A-Za-z_][A-Za-z0-9_ \t\*]*?)[\s\*]+([A-Za-z_][A-Za-z0-9_]*)\s*\(([^;{)]*(?:\)[^;{]*)?)\)\s*\{",
                     flags=re.MULTILINE)
    for m in pat.finditer(text):
        ret = re.sub(r"\s+", " ", m.group(1)).strip()
        name, args = m.group(2), re.sub(r"\s+", " ", m.group(3)).strip()
        if name in ("if", "for", "while", "switch", "return", "sizeof", "do"):
            continue
        out.append(f"{ret} {name}({args});")
    return out


def main():
    lines = load()
    total = len(lines)

    if "--check" in sys.argv:
        seen = {}
        for name, (ranges, _) in MODULES.items():
            for a, b in ranges:
                for i in range(a, b + 1):
                    if i in seen:
                        print(f"OVERLAP line {i}: {seen[i]} and {name}")
                    seen[i] = name
        missing = [i for i in range(HEAD[0], total + 1)
                   if i not in seen and i > HEAD[1]]
        print(f"covered={len(seen)} total={total} uncovered={len(missing)}")
        if missing:
            print("first uncovered:", missing[:12])
        return

    if not os.path.isdir(OUT):
        os.makedirs(OUT)

    for name, (ranges, emits_tu) in MODULES.items():
        body = drop_static(slice_module(lines, ranges))
        guard = "WU_" + name.upper() + "_H"
        hdr = [f"/* {name} — module of the wu3d engine. Ranges {ranges} of the former single TU. */",
               f"#ifndef {guard}", f"#define {guard}", ""]
        hdr += [f"#include {i}" for i in STD_INCLUDES[:4]]
        hdr += [f'#include "{d}.h"' for d in DEPS[name]]
        hdr += [""] + typedefs(body) + [""] + protos(body) + ["", f"#endif /* {guard} */", ""]
        with open(os.path.join(OUT, name + ".h"), "w", encoding="utf-8") as fh:
            fh.write("\n".join(hdr))
        if emits_tu:
            tu = [f"/* {name} implementation. */", "#define _POSIX_C_SOURCE 200809L",
                  f'#include "{name}.h"', ""]
            tu += [f"#include {i}" for i in TU_EXTRA.get(name, [])]
            tu += [""]
            tu += [ln for ln in body.splitlines() if not ln.lstrip().startswith("#include")]
            with open(os.path.join(OUT, name + ".c"), "w", encoding="utf-8") as fh:
                fh.write("\n".join(tu) + "\n")
        print(f"{name:11s} ranges={len(ranges)} header_protos={len(protos(body)):3d} tu={emits_tu}")


if __name__ == "__main__":
    main()
