#!/usr/bin/env python3
"""Split wu3d.c into self-contained modules, mechanically, from explicit line ranges.

This is build-time tooling, not runtime: the engine stays C11. Its job is that no line of the monolith
is retyped, so the split cannot quietly change behaviour — a module's text is a slice of the original.

Rules:
  * one header per module; the header declares that module's types and its exported functions only
  * header-only modules (math, the Frame contract) keep their bodies as `static inline`
  * in a TU module every top-level function loses `static`: the module boundary is the API boundary
  * `--check` proves each line of the old file is claimed by exactly one module

    python3 tools/split_monolith.py --check
    python3 tools/split_monolith.py
"""
import os
import re
import sys

SRC = "wu3d.c"
OUT = "src"

# name -> (ranges, kind); kind is "header" (header-only) or "tu" (header + translation unit)
MODULES = {
    "wu_math":     ([(26, 28), (40, 105), (884, 885)], "header"),
    "wu_frame":    ([(845, 873), (874, 883), (916, 918), (2392, 2417), (2419, 2426)], "tu"),
    "wu_camera":   ([(799, 844), (1456, 1477)], "tu"),
    "wu_shade":    ([(886, 915), (919, 993), (1124, 1145)], "tu"),
    "wu_raster":   ([(994, 1123)], "tu"),
    "wu_mesh":     ([(106, 270)], "tu"),
    "wu_scene":    ([(271, 377)], "tu"),
    "wu_layout":   ([(378, 454)], "tu"),
    "wu_anim":     ([(455, 558)], "tu"),
    "wu_cartoon":  ([(559, 676)], "tu"),
    "wu_logic":    ([(677, 798)], "tu"),
    "wu_text":     ([(1146, 1303)], "tu"),
    "wu_grade":    ([(1304, 1322)], "tu"),
    "wu_shadow":   ([(1323, 1414)], "tu"),
    "wu_ink":      ([(1415, 1455)], "tu"),
    "wu_render":   ([(1478, 1529), (1530, 1539), (2428, 2441), (2442, 2663)], "tu"),
    "wu_check":    ([(30, 39)], "header"),
    "wu_tests":    ([(1540, 2389)], "tu"),
    "wu_main":     ([(2664, 2774)], "tu"),
}

HEAD = (1, 28)

DEPS = {
    "wu_math": [],
    "wu_check": [],
    "wu_frame": ["wu_math", "wu_camera"],
    "wu_camera": ["wu_math"],
    "wu_shade": ["wu_math", "wu_frame"],
    "wu_raster": ["wu_math", "wu_frame", "wu_shade"],
    "wu_mesh": ["wu_math"],
    "wu_scene": ["wu_math", "wu_mesh"],
    "wu_layout": ["wu_math", "wu_scene"],
    "wu_anim": ["wu_math"],
    "wu_cartoon": ["wu_math"],
    "wu_logic": ["wu_math", "wu_scene"],
    "wu_text": ["wu_math", "wu_scene", "wu_camera", "wu_frame", "wu_shade", "wu_raster"],
    "wu_grade": ["wu_math", "wu_frame"],
    "wu_shadow": ["wu_math", "wu_frame", "wu_scene"],
    "wu_ink": ["wu_math", "wu_frame"],
    "wu_render": ["wu_math", "wu_mesh", "wu_scene", "wu_camera", "wu_frame",
                  "wu_shade", "wu_raster", "wu_shadow", "wu_ink", "wu_check"],
    "wu_tests": ["wu_math", "wu_mesh", "wu_scene", "wu_layout", "wu_anim", "wu_cartoon", "wu_logic",
                 "wu_camera", "wu_frame", "wu_shade", "wu_raster", "wu_text", "wu_grade", "wu_shadow",
                 "wu_ink", "wu_render", "wu_check"],
    "wu_main": ["wu_math", "wu_mesh", "wu_scene", "wu_camera", "wu_frame", "wu_text", "wu_grade",
                "wu_render", "wu_shadow", "wu_ink", "wu_check", "wu_tests"],
}

# Declarations no parser can infer from a definition: file-scope objects and const tables. Keeping them
# here (rather than editing generated headers by hand) is what makes regeneration safe.
# Forward declarations the module's own typedefs need BEFORE they are parsed. Without this, a
# `struct Engine *` inside a function-pointer typedef declares a scoped struct, and the real
# `typedef struct Engine {…} Engine;` further down becomes a different type.
PROLOGUE = {
    "wu_logic": ["struct Engine;"],
}

# The one TU that owns the test counters the header declares.
TU_PREFIX = {
    "wu_tests": ["int g_pass = 0, g_fail = 0;"],
}

OVERLAYS = {
    "wu_grade": ["extern const Grade GRADE_DAY, GRADE_NIGHT, GRADE_SUNSET, GRADE_HORROR;"],
    "wu_tests": ["extern int g_pass, g_fail;"],
}

STD = ["<math.h>", "<stdint.h>", "<stddef.h>", "<stdlib.h>"]
# Deliberately generous: tools/prune_includes.py then removes each one and rebuilds, so what survives is
# proven necessary rather than guessed.
BASE_EXTRA = ["<stdio.h>", "<string.h>"]
TU_EXTRA = {
    "wu_render": ["<pthread.h>", "<time.h>"],
    "wu_tests": ["<stdio.h>"],
    "wu_main": ["<time.h>", "<pthread.h>", "<stdio.h>", "<string.h>"],
    "wu_shade": ["<time.h>"],
    "wu_text": ["<stdio.h>", "<string.h>"],
    "wu_scene": ["<string.h>", "<stdio.h>"],
    "wu_mesh": ["<string.h>"],
    "wu_ink": ["<stdio.h>"],
}


def load():
    with open(SRC, encoding="utf-8") as fh:
        return fh.read().splitlines(keepends=True)


def grab(lines, ranges):
    out = []
    for a, b in ranges:
        out.extend(lines[a - 1:b])
    return "".join(out)


def decl_spans(text):
    """Spans of the declarations a header must carry: leading #defines, typedefs, and struct bodies.

    Returns [(start, end)] in source order. The TU is emitted with exactly these spans removed, which is
    what stops "conflicting types" — a struct defined in both the header and the TU is two structs.
    """
    spans = []
    for m in re.finditer(r"^#define (?:[^\n]*\\\n)*[^\n]*\n", text, flags=re.MULTILINE):
        spans.append((m.start(), m.end()))
    for kw in ("typedef", "struct"):
        i = 0
        while True:
            i = text.find(kw, i)
            if i < 0:
                break
            prev_ok = i == 0 or text[i - 1] in "\n;}"
            if not prev_ok:
                i += len(kw)
                continue
            depth, j = 0, i
            while j < len(text):
                ch = text[j]
                if ch == "{":
                    depth += 1
                elif ch == "}":
                    depth -= 1
                elif ch == ";" and depth == 0:
                    j += 1
                    break
                j += 1
            chunk = text[i:j]
            if kw == "struct" and "{" not in chunk:
                i = j
                continue
            spans.append((i, j))
            i = j
    spans.sort()
    merged = []
    for a, b in spans:
        if merged and a <= merged[-1][1]:
            merged[-1] = (merged[-1][0], max(merged[-1][1], b))
        else:
            merged.append((a, b))
    return merged


def type_decls(text):
    """Every top-level typedef, found by brace counting so a one-line `typedef struct {…} V3;` counts."""
    out, i = [], 0
    while True:
        i = text.find("typedef", i)
        if i < 0:
            break
        if i and text[i - 1] not in "\n;}":
            i += 7
            continue
        depth, j = 0, i
        while j < len(text):
            ch = text[j]
            if ch == "{":
                depth += 1
            elif ch == "}":
                depth -= 1
            elif ch == ";" and depth == 0:
                j += 1
                break
            j += 1
        decl = text[i:j].strip()
        if decl and decl not in out:
            out.append(decl)
        i = j
    return out


def func_defs(text):
    """(return_type, name, args, was_static) for every top-level definition."""
    out = []
    pat = re.compile(r"^((?:static\s+)?(?:inline\s+)?[A-Za-z_][A-Za-z0-9_ \t\*]*?)[\s\*]+"
                     r"([A-Za-z_][A-Za-z0-9_]*)\s*\(([^;{]*)\)\s*\{", flags=re.MULTILINE)
    for m in pat.finditer(text):
        qual, name, args = m.group(1).strip(), m.group(2), re.sub(r"\s+", " ", m.group(3)).strip()
        if name in ("if", "for", "while", "switch", "return", "sizeof", "do", "else"):
            continue
        ret = qual.replace("static", "").replace("inline", "").strip() or "void"
        if "*" in m.group(0)[:m.start(2) - m.start(0)].split(name)[0][len(qual):]:
            ret += " *"
        args = re.sub(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*(?=,|$)", "", args).strip()
        args = re.sub(r",\s*$", "", args).strip() or "void"
        out.append((ret, name, args, "static" in qual))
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
        missing = [i for i in range(HEAD[1] + 1, total + 1) if i not in seen]
        print(f"covered={len(seen)} total={total} uncovered={len(missing)}")
        if missing:
            print("first uncovered:", missing[:12])
        return

    os.makedirs(OUT, exist_ok=True)
    for name, (ranges, kind) in MODULES.items():
        body = grab(lines, ranges)
        guard = "WU_" + name.upper() + "_H"
        head = [f"/* {name} — module of the wu3d engine (ranges {ranges} of the former single TU). */",
                f"#ifndef {guard}", f"#define {guard}", ""]
        head += [f"#include {s}" for s in STD] + [f'#include "{d}.h"' for d in DEPS[name]]
        head += [""] + PROLOGUE.get(name, []) + [""]

        if kind == "header":
            text = re.sub(r"^static (?!inline)", "static inline ", body, flags=re.MULTILINE)
            # A stateful header would give every TU its own counters: declare, don't define.
            text = re.sub(r"^static inline (int g_pass = 0, g_fail = 0;)", r"extern \1", text,
                          flags=re.MULTILINE)
            text = text.replace("extern int g_pass = 0, g_fail = 0;", "extern int g_pass, g_fail;")
            with open(f"{OUT}/{name}.h", "w", encoding="utf-8") as fh:
                fh.write("\n".join(head + [text.strip(), "", f"#endif /* {guard} */", ""]))
            print(f"{name:11s} header-only  lines={len(body.splitlines()):3d}")
            continue

        spans = decl_spans(body)
        decls = [body[a:b].strip() for a, b in spans]
        protos = [f"{ret} {fn}({args});" for ret, fn, args, _ in func_defs(body)]
        with open(f"{OUT}/{name}.h", "w", encoding="utf-8") as fh:
            fh.write("\n".join(head + decls + [""] + protos + OVERLAYS.get(name, [])
                               + ["", f"#endif /* {guard} */", ""]))

        # the TU keeps everything the header did not take
        keep, cursor = [], 0
        for a, b in spans:
            keep.append(body[cursor:a])
            cursor = b
        keep.append(body[cursor:])
        body = "".join(keep)
        tu_body = re.sub(r"^static (?!inline)", "", body, flags=re.MULTILINE)
        tu_body = re.sub(r"^(?:static\s+)?inline\s+", "", tu_body, flags=re.MULTILINE)
        tu = [f"/* {name} implementation. */", "#define _POSIX_C_SOURCE 200809L",
              f'#include "{name}.h"']
        extra = list(dict.fromkeys(BASE_EXTRA + TU_EXTRA.get(name, [])))
        tu += [f"#include {i}" for i in extra] + [""] + TU_PREFIX.get(name, []) + [""]
        tu += [ln for ln in tu_body.splitlines() if not ln.lstrip().startswith("#include")]
        with open(f"{OUT}/{name}.c", "w", encoding="utf-8") as fh:
            fh.write("\n".join(tu) + "\n")
        print(f"{name:11s} tu           types={len(decls):2d} protos={len(protos):3d} "
              f"lines={len(body.splitlines()):3d}")


if __name__ == "__main__":
    main()
