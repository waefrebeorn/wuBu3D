#!/usr/bin/env python3
"""Reference intake: turn an X video link into measurements, appended to docs/REF_INTAKE.json.

The references arrive one link at a time and each one used to cost a hand-run of curl, ffprobe and study_ref. This
does the lot in one pass and keeps every measurement on disk so the comparison table is always current.

usage: ref_intake.py <url> [<url> ...]
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STORE = os.path.join(ROOT, 'docs', 'REF_INTAKE.json')
CACHE = '/tmp/refs'
PY = 'python3'
CC = os.environ.get('CC', 'cc')
REFSTAT = os.path.join(ROOT, 'build', 'wu_refstat')
MEASURE_CACHE = os.path.join(ROOT, 'docs', 'MEASURE_CACHE.json')
ENV = dict(os.environ, PYTHONPATH=str(TOOLCHAIN / "pylibs"))


def meta(url):
    m = re.search(r'(?:x|twitter)\.com/([^/]+)/status/(\d+)', url)
    if not m:
        raise SystemExit('not an x status url: ' + url)
    who, sid = m.group(1), m.group(2)
    raw = subprocess.run(['curl', '-s', 'https://api.fxtwitter.com/%s/status/%s' % (who, sid)],
                         capture_output=True, text=True).stdout
    t = json.loads(raw).get('tweet', {})
    vids = (t.get('media') or {}).get('videos', [])
    return {'handle': who, 'id': sid, 'text': (t.get('text') or '').strip(),
            'created': t.get('created_at'), 'likes': t.get('likes'), 'views': t.get('views'),
            'url': 'https://x.com/%s/status/%s' % (who, sid),
            'duration': vids[0].get('duration') if vids else None,
            'raster': '%sx%s' % (vids[0].get('width'), vids[0].get('height')) if vids else None,
            'mp4': vids[0].get('url') if vids else None}


def fetch(m):
    os.makedirs(CACHE, exist_ok=True)
    path = os.path.join(CACHE, m['id'] + '.mp4')
    if not os.path.exists(path) or os.path.getsize(path) < 100000:
        subprocess.run(['curl', '-s', '-o', path, m['mp4']], check=True)
    m['file'] = path
    m['bytes'] = os.path.getsize(path)
    return path


# 30 fps, not the 2.0 the study_ref helper defaults to: at 2 fps a cut shorter than 0.5 s is invisible and every shot
# length comes back as a multiple of 0.5 s, which is what made the corpus mean shot look like 1.44 s when the lane
# actually cuts at ~1.04 s. The frame rate is a measurement parameter, so it gets stated rather than inherited.
def _cache_load():
    try:
        with open(MEASURE_CACHE) as f:
            return json.load(f)
    except Exception:
        return {}


def _cache_save(c):
    try:
        with open(MEASURE_CACHE, 'w') as f:
            json.dump(c, f, separators=(',', ':'))
    except Exception:
        pass


def measure(path, fps=30.0):
    """Measure one clip, cached.

    A measurement is a function of the file's bytes, the frame rate and the threshold. Re-decoding a 130 s clip to
    recompute numbers that cannot have changed cost 95 s of the one core this box has and produced the same JSON every
    time, so the result is keyed on size+mtime+fps and reused. Delete docs/MEASURE_CACHE.json to force a re-measure."""
    try:
        st = os.stat(path)
        key = '%s|%d|%d|%g' % (os.path.abspath(path), st.st_size, int(st.st_mtime), fps)
    except OSError:
        key = None
    if key:
        c = _cache_load()
        if key in c:
            return c[key]

    """Measure through the C tool, streamed.

    This used to shell out to tools/study_ref.py, which decodes the whole clip into one numpy array: a 130 s reference at
    30 fps x 180 x 320 x 3 is 674 MB before any copies, so long videos were killed by the OOM reaper -- exit non-zero,
    stderr empty, and the record was written with `"measured": {"error": ""}`. Nineteen references were stored that way
    and every one of them looked like a film that simply had no cuts.

    wu_refstat reads the same pixels as a stream, so memory is one frame. It returns the same fields study_ref did, at the
    same 30 fps and threshold 12, which is the setting calibrated against the hand count (docs/CARTOON_CRAFT.md).
    """
    if not os.path.exists(REFSTAT):
        os.makedirs(os.path.dirname(REFSTAT), exist_ok=True)
        subprocess.run([CC, '-O2', '-std=c11', '-o', REFSTAT, os.path.join(ROOT, 'tools', 'wu_refstat.c'), '-lm'],
                       capture_output=True, text=True)
    if not os.path.exists(REFSTAT):
        return {'error': 'wu_refstat did not build'}
    ff = subprocess.Popen(['ffmpeg', '-v', 'error', '-i', path, '-vf', 'fps=%g,scale=180:320' % fps,
                           '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], stdout=subprocess.PIPE)
    out = subprocess.run([REFSTAT, '180', '320', '%g' % fps, '10', '12'], stdin=ff.stdout,
                         capture_output=True, text=True)
    ff.stdout.close()
    ff.wait()
    if out.returncode != 0:
        return {'error': (out.stderr or '')[-300:] or 'wu_refstat exited %d' % out.returncode}
    d = {}
    for line in out.stdout.splitlines():
        t = line.split()
        if not t:
            continue
        if t[0] == 'frames':
            d['frames'] = int(t[1]); d['fps'] = float(t[3]); d['duration'] = float(t[5])
        elif t[0] == 'cuts':
            d['cuts'] = int(t[1]); d['mean_s'] = float(t[3]); d['median_s'] = float(t[5])
            d['min_s'] = float(t[7]); d['max_s'] = float(t[9])
        elif t[0] == 'motion':
            d['new_frame_pct'] = float(t[1].rstrip('%'))
        elif t[0] == 'luma':
            d['luma'] = float(t[1]); d['saturation'] = float(t[3])
    if 'cuts' not in d:
        return {'error': 'unparsed output: ' + out.stdout[-200:]}
    if key:
        c = _cache_load()
        c[key] = d
        _cache_save(c)
    return d


def main():
    store = []
    if os.path.exists(STORE):
        store = json.load(open(STORE))
    have = {r['id'] for r in store}
    for url in sys.argv[1:]:
        m = meta(url)
        if m['id'] in have:
            print('already measured:', m['id'])
            continue
        if not m['mp4']:
            print('no video in', url)
            continue
        p = fetch(m)
        m['measured'] = measure(p)
        store.append(m)
        print('%-10s %-40s %5s s  cuts %-4s mean %-5s luma %-6s sat %s' % (
            m['handle'][:10], m['text'][:40], m['duration'],
            m['measured'].get('cuts'), m['measured'].get('mean_s'),
            m['measured'].get('luma'), m['measured'].get('saturation')))
    os.makedirs(os.path.dirname(STORE), exist_ok=True)
    json.dump(store, open(STORE, 'w'), indent=1)
    print('stored %d references in %s' % (len(store), STORE))


if __name__ == '__main__':
    main()
