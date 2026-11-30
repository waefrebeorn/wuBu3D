#!/usr/bin/env python3
"""Audit the world model: does the street stay the same street across a cut?

The engine has no world state. Every frame is a pure function of one row of the shot table, so "coherence" is entirely a
question of whether those rows agree with each other: the same car in two shots, the same stand, the same lamp, the same
side of the road. Nothing enforces that, so this measures it.

It parses the shot table using the struct definition in the same header (field names and order read from the C, not
hard-coded here), then reports every field that changes between consecutive shots and whether that change is a jump the
script asked for (a cut to another set) or a teleport inside one set (nothing asked for it, the world just moved).

usage: world_audit.py [tools/toon_script.h]
"""
import re
import sys

WORLD_FIELDS = ['set', 'night', 'car_x', 'stand_on', 'lamp', 'train_x10', 'train_two', 'light_strength', 'light_dist']


def struct_fields(src):
    """Field names in declaration order, expanding arrays and comma lists into one entry each.

    The first version understood one declarator per line and silently dropped every comma list -- `float ax, az, bx, bz`
    became nothing, so the columns shifted and `night` reported as 0.050f. A parser that quietly loses fields is worse
    than no parser: it produced a table that looked authoritative and was off by four columns."""
    body = src.split('typedef struct {', 1)[1].split('} ToonShot;', 1)[0]
    out = []
    for raw in body.split('\n'):
        line = raw.split('/*')[0].split('//')[0].strip()
        m = re.match(r'(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*\s+(.+);', line)
        if not m:
            continue
        for decl in m.group(1).split(','):
            d = decl.strip()
            mm = re.match(r'\**\s*([A-Za-z_][A-Za-z0-9_]*)\s*(\[[^\]]*\])?', d)
            if not mm:
                continue
            name, arr = mm.group(1), mm.group(2)
            if arr:
                try:
                    n = int(arr.strip('[]'))
                except ValueError:
                    n = 3
                out.extend('%s%d' % (name, i) for i in range(n))
            else:
                out.append(name)
    return out


def rows_of(src, fields):
    body = src.split('} ToonShot;', 1)[1]
    body = body.split('TOON_SHOT[', 1)[1].split('};', 1)[0]
    rows = []
    for line in body.split('\n'):
        line = line.strip().rstrip(',')
        if not line.startswith('{'):
            continue
        flat = re.sub(r'\{[^{}]*\}', lambda m: ','.join(m.group(0).strip('{}').split(',')), line)
        flat = re.sub(r'\{[^{}]*\}', lambda m: ','.join(m.group(0).strip('{}').split(',')), flat)
        vals = [v.strip() for v in flat.strip().strip('{}').split(',')]
        vals = [v for v in vals if v != '']
        if len(vals) < len(fields):
            vals += ['?'] * (len(fields) - len(vals))
        rows.append(dict(zip(fields, vals)))
    return rows


def num(v):
    if v is None or v in ('NULL', '?', ''):
        return None
    m = re.match(r'-?\d+(?:\.\d+)?', v)
    return float(m.group(0)) if m else None


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else 'tools/toon_script.h'
    src = open(path).read()
    fields = struct_fields(src)
    rows = rows_of(src, fields)
    print('%d shots, %d fields parsed from %s' % (len(rows), len(fields), path))
    print()
    print('  #  set  night  car_x  stand  lamp  train  light')
    for i, r in enumerate(rows):
        print('%3d  %3s  %5s  %6s  %5s  %4s  %5s  %5s' % (
            i, r.get('set'), r.get('night'), r.get('car_x'), r.get('stand_on'), r.get('lamp'),
            r.get('train_x10'), r.get('light_strength')))
    print()
    bad = 0
    for i in range(1, len(rows)):
        a, b = rows[i - 1], rows[i]
        moved = [f for f in WORLD_FIELDS if num(a.get(f)) != num(b.get(f))]
        if not moved:
            continue
        same_set = a.get('set') == b.get('set')
        kind = 'WORLD MOVE' if same_set else 'cut (set change)'
        print('shot %2d -> %2d  %-18s %s' % (i - 1, i, kind, ', '.join(
            '%s %s->%s' % (f, a.get(f), b.get(f)) for f in moved)))
        if same_set:
            bad += 1
    print()
    print('%d world moves inside a set (a prop that moved without a cut)' % bad)


if __name__ == '__main__':
    main()
