#!/usr/bin/env python3
"""Re-measure every stored reference whose `measured` block is missing or empty.

Nineteen references were written with `"measured": {"error": ""}` — the old path decoded the whole clip into one numpy
array, the OOM reaper killed it, and the non-zero exit carried an empty stderr, which the intake recorded as a film with
no cuts. This walks the store, finds those, measures them through tools/wu_refstat (streamed, one frame of memory) and
writes the numbers back in place.

Run:  python3 tools/refix_measure.py [--dry]
"""
import importlib.util
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STORE = os.path.join(ROOT, 'docs', 'REF_INTAKE.json')
CACHE = '/tmp/refs'

spec = importlib.util.spec_from_file_location('ri', os.path.join(ROOT, 'tools', 'ref_intake.py'))
ri = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ri)


def broken(m):
    if not m:
        return True
    if m.get('error'):
        return True
    return 'cuts' not in m


def main():
    dry = '--dry' in sys.argv
    with open(STORE) as f:
        store = json.load(f)
    rows = store if isinstance(store, list) else store.get('refs', [])
    todo = [r for r in rows if broken(r.get('measured'))]
    print('%d of %d need measuring' % (len(todo), len(rows)))
    fixed = skipped = 0
    for r in todo:
        rid = r.get('id')
        path = r.get('file') or os.path.join(CACHE, str(rid) + '.mp4')
        if not (path and os.path.exists(path)):
            print('  %s: no file on disk, skipped' % rid)
            skipped += 1
            continue
        m = ri.measure(path)
        if 'cuts' in m:
            r['measured'] = m
            fixed += 1
            print('  %s: %s s, %d cuts, mean %s, luma %s, sat %s'
                  % (rid, m.get('duration'), m['cuts'], m.get('mean_s'), m.get('luma'), m.get('saturation')))
        else:
            r['measured'] = m
            print('  %s: still failing: %s' % (rid, m.get('error', '')[:120]))
        if not dry:
            with open(STORE, 'w') as f:
                json.dump(store, f, indent=1)
    print('fixed %d, skipped %d%s' % (fixed, skipped, ' (dry run)' if dry else ''))


if __name__ == '__main__':
    main()
