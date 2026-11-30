#!/usr/bin/env python3
"""Reference intake: turn an X video link into measurements, appended to docs/REF_INTAKE.json.

The references arrive one link at a time and each one used to cost a hand-run of curl, ffprobe and study_ref. This
does the lot in one pass and keeps every measurement on disk so the comparison table is always current.

usage: ref_intake.py <url> [<url> ...]
"""
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STORE = os.path.join(ROOT, 'docs', 'REF_INTAKE.json')
CACHE = '/tmp/refs'
PY = 'python3'
ENV = dict(os.environ, PYTHONPATH='/opt/data/shitpost-box/pylibs')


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
def measure(path, fps=30.0):
    out = subprocess.run([PY, os.path.join(ROOT, 'tools', 'study_ref.py'), path, str(fps)],
                         capture_output=True, text=True, env=ENV)
    if out.returncode != 0:
        return {'error': out.stderr[-300:]}
    return json.loads(out.stdout)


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
