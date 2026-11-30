#!/usr/bin/env python3
"""Carry the mean shot from docs/REF_CALIBRATED.tsv into the code that quotes it.

The corpus mean has now been wrong three times for three different reasons (2 fps sampling, a threshold tuned for those
2 fps, and an integer-truncated merge window), and every time the number had to be hunted down by hand in `sb/engine.py`
and in prose that repeated it. A measurement that lives in two places drifts; this makes the code read the TSV instead.

Writes the value into `MEAN_SHOT = <value>` in sb/engine.py, with the provenance in the comment above it. Run after
`sh tools/refsweep.sh`:

    python3 tools/corpus_propagate.py [--dry]
"""
import os
import re
import statistics as st
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TSV = os.path.join(ROOT, 'docs', 'REF_CALIBRATED.tsv')
ENGINE = os.path.join(ROOT, 'sb', 'engine.py')


def corpus_mean():
    means, n = [], 0
    with open(TSV) as f:
        head = f.readline().split('\t')
        for line in f:
            p = line.rstrip('\n').split('\t')
            if len(p) < len(head):
                continue
            r = dict(zip(head, p))
            if int(r['cuts']) <= 0:          # a clip with no cuts is not a shot, and is excluded from every mean
                continue
            if r['id'] in excluded():        # tool demos and devlogs: different form, see docs/REF_EXCLUDED.tsv
                continue
            means.append(float(r['mean_s']))
            n += 1
    return st.mean(means), st.median(means), n


def excluded():
    """Films measured but not part of the form, with the reason on record in docs/REF_EXCLUDED.tsv.

    Two clips in this set are not street shorts: an AutoPose rig demo (3 cuts in 29.8 s) and a development log (28 cuts in
    101.5 s). Averaging them in moved the corpus mean from 1.185 s to 1.636 s -- a 38% shift caused by two clips that are
    not the thing being measured. Exclusion is a claim, so it lives in a file with a reason per row, not in a constant."""
    out = set()
    path = os.path.join(ROOT, 'docs', 'REF_EXCLUDED.tsv')
    try:
        with open(path) as f:
            next(f, None)
            for line in f:
                p = line.split('\t')
                if p and p[0].strip():
                    out.add(p[0].strip())
    except OSError:
        pass
    return out


def main():
    dry = '--dry' in sys.argv
    mean, med, n = corpus_mean()
    src = open(ENGINE).read()
    m = re.search(r'MEAN_SHOT\s*=\s*([0-9.]+)', src)
    old = m.group(1) if m else 'none'
    new = '%.3f' % mean
    if old == new:
        print('MEAN_SHOT already %s (n=%d, median %.3f) -- nothing to do' % (new, n, med))
        return
    block = ('MEAN_SHOT = %s   # n=%d films, median %.3f s, from docs/REF_CALIBRATED.tsv (30 fps, threshold 12,\n'
             '                  # merge window fps*0.35 compared as a float). Regenerate with tools/refsweep.sh and\n'
             '                  # carry it in with tools/corpus_propagate.py -- do not retype this number.'
             % (new, n, med))
    if m:
        # replace the assignment and any comment lines that directly follow it
        lines = src.split('\n')
        start = next(i for i, l in enumerate(lines) if re.match(r'\s*MEAN_SHOT\s*=', l))
        end = start + 1
        while end < len(lines) and lines[end].lstrip().startswith('#'):
            end += 1
        lines[start:end] = block.split('\n')
        src = '\n'.join(lines)
    else:
        src = src.rstrip('\n') + '\n\n' + block + '\n'
    print('MEAN_SHOT %s -> %s (n=%d, median %.3f)' % (old, new, n, med))
    if dry:
        print('(dry run, not written)')
        return
    open(ENGINE, 'w').write(src)


if __name__ == '__main__':
    main()
