#!/usr/bin/env python3
"""Regenerate docs/REFERENCE_CORPUS.md from docs/REF_CALIBRATED.tsv.

The doc used to carry two tables with different numbers for the same films: a calibrated one (30 fps, threshold 12) and,
below it, an older hand-built one read at 2 fps. 2 fps cannot see a cut shorter than half a second, so every mean shot in
that second table is inflated by about 40% -- 1.25-1.39 s against the calibrated 0.80-1.59 s spread. Two tables in one
file is how a number gets quoted from the wrong one, so this rewrites the whole document from the TSV and the stale table
is gone. Regenerate with `python3 tools/corpus_doc.py`; do not hand-edit the numbers.

The one row with zero cuts (a 7.4 s engine clip) is excluded from every mean, as before.
"""
import os
import statistics as st

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TSV = os.path.join(ROOT, 'docs', 'REF_CALIBRATED.tsv')
OUT = os.path.join(ROOT, 'docs', 'REFERENCE_CORPUS.md')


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
    rows = []
    with open(TSV) as f:
        head = f.readline().rstrip('\n').split('\t')
        for line in f:
            p = line.rstrip('\n').split('\t')
            if len(p) < len(head):
                continue
            r = dict(zip(head, p))
            rows.append({'id': r['id'], 'dur': float(r['duration_s']), 'cuts': int(r['cuts']),
                         'mean': float(r['mean_s']), 'luma': float(r['luma']), 'sat': float(r['sat'])})

    ex = excluded()
    used = [r for r in rows if r['cuts'] > 0 and r['id'] not in ex]
    dropped = [r for r in rows if r['cuts'] == 0 or r['id'] in ex]
    means = [r['mean'] for r in used]
    durs = [r['dur'] for r in used]
    lumas = [r['luma'] for r in used]
    sats = [r['sat'] for r in used]
    total_cuts = sum(r['cuts'] for r in used)

    lines = []
    A = lines.append
    A('# The calibrated corpus — generated from `docs/REF_CALIBRATED.tsv`')
    A('')
    A('**Every number here comes from `tools/refsweep.sh` at 30 fps with threshold 12** — the setting that reproduces the')
    A('one hand count in the project: ten distinct setups in fifteen seconds of jizelle_patriot\'s short, a 1.5 s mean shot,')
    A('measured 1.56 s. Regenerate with `sh tools/refsweep.sh` then `python3 tools/corpus_doc.py`. Do not hand-edit.')
    A('')
    A('The merge window is `max(2, fps*0.35)` frames and it is **compared as a float**. It was integer-truncated in the C')
    A('tool (`(int)(30*0.35)` = 10) while the python reference compares `< 10.5`, so a pair of candidates exactly ten frames')
    A('apart counted as two cuts in one implementation and one in the other. That single boundary moved a 53 s film between')
    A('33 cuts / 1.56 s and 32 cuts / 1.61 s, and earlier sweeps passed `10` explicitly, which pinned the truncated value.')
    A('')
    A('**n = %d films · mean shot %.3f s** (median %.3f, range %.2f–%.2f) · **%d cuts** · duration mean %.1f s'
      % (len(used), st.mean(means), st.median(means), min(means), max(means), total_cuts, st.mean(durs)))
    A('(median %.1f, range %.1f–%.1f) · luma %.1f (%.1f–%.1f) · saturation %.3f (%.3f–%.3f).'
      % (st.median(durs), min(durs), max(durs), st.mean(lumas), min(lumas), max(lumas),
         st.mean(sats), min(sats), max(sats)))
    A('')
    if dropped:
        A('Excluded from every mean: ' + ', '.join('%s (%g s, %d cuts)' % (d['id'], d['dur'], d['cuts']) for d in dropped) + '.')
        A('')
    A('| film | duration s | cuts | mean shot s | luma | sat |')
    A('|---|---|---|---|---|---|')
    for r in sorted(rows, key=lambda r: r['mean']):
        A('| %s | %.1f | %d | %.2f | %.1f | %.3f |' % (r['id'], r['dur'], r['cuts'], r['mean'], r['luma'], r['sat']))
    A('')
    A('## Why there is only one table here')
    A('')
    A('This file used to carry a second, older table read at **2 fps**. At 2 fps a cut shorter than half a second is')
    A('invisible, so every shot length in it came back as a multiple of 0.5 s and the mean shot inflated by roughly 40%')
    A('(1.25–1.39 s where the calibrated table spans 0.80–1.59 s with a median near 1.15). Keeping both meant the same')
    A('film had two different numbers depending on which table a reader scrolled to, and the wrong one looked equally')
    A('authoritative. The 2 fps measurements are gone; `tools/study_ref.py` now defaults to 30 fps for the same reason.')
    A('')
    with open(OUT, 'w') as f:
        f.write('\n'.join(lines))
    print('wrote %s: %d films, mean shot %.3f s, %d cuts' % (os.path.relpath(OUT, ROOT), len(used), st.mean(means), total_cuts))


if __name__ == '__main__':
    main()
