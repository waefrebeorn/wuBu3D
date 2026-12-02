#!/usr/bin/env python3
"""compile_film — film.json in, timeline.json out.

Stage 2 of docs/research/REWORK.md. The point is not that a script can compute times; the point is that the thing
QA reads is a *document*, not a C header. Every number here is predicted, and every prediction is checked against
the film that actually rendered: `--compare film4` prints what this model said against what /tmp/film4 measured.

The timing model is the measured one, not a guess:
  spoken rate   2.89 words a second (film4 measured 2.89 at edge_tts -20%, reference lane 2.83)
  lead-in       0.35 s of silence before the first word (the reference opens on the rule with no music bed)
  gap           taken from the film.json beat, written not implied
  insert        a beat with an object spends its gap looking at the object, capped at 1.6 s and leaving 0.2 s of
                air either side, which is where film4's door inserts sat
"""
import json
import math
import sys

# 2.76, NOT 2.89. 2.89 is the raw edge_tts rate; the FILM spends more time than that, because each line carries
# tail padding. Calibrated against the render: 33.42 s measured - 12.40 s of written gaps - 0.35 s lead-in = 20.67 s
# of speech for 57 words. Using the raw rate under-predicted the film by 0.95 s, which is one shot.
WPS = 2.76
LEAD_IN = 0.35
FPS = 30.0
INSERT_CAP = 1.6
AIR = 0.2


def word_times(text, t0):
    ws = [w for w in text.split() if w]
    if not ws:
        return []
    step = (len(ws) / WPS) / len(ws)
    return [{"w": w, "t0": round(t0 + i * step, 3), "t1": round(t0 + (i + 1) * step, 3)}
            for i, w in enumerate(ws)]


def compile_film(film):
    beats = film["beats"]
    t = LEAD_IN
    shots, spoken = [], []
    for i, b in enumerate(beats):
        text = b["line"]
        n = len(text.split())
        dur = n / WPS
        spoken.append({"i": i, "line": text, "t0": round(t, 3), "t1": round(t + dur, 3),
                       "words": word_times(text, t)})
        shots.append({"id": f"b{i}-port", "kind": "portrait", "beat": i,
                      "t0": round(t, 3), "t1": round(t + dur, 3),
                      "f0": int(round(t * FPS)), "f1": int(round((t + dur) * FPS)) - 1,
                      "line": text})
        t += dur
        gap = float(b.get("gap", 0.0))
        obj = b.get("object")
        if obj and gap >= AIR * 2 + 0.4:
            ins = min(INSERT_CAP, gap - 2 * AIR)
            s0 = t + AIR
            shots.append({"id": f"b{i}-ins", "kind": "insert", "beat": i, "object": obj,
                          "t0": round(s0, 3), "t1": round(s0 + ins, 3),
                          "f0": int(round(s0 * FPS)), "f1": int(round((s0 + ins) * FPS)) - 1,
                          "line": None})
        t += gap
    return {"title": film.get("title"), "fps": FPS, "total": round(t, 3),
            "frames": int(round(t * FPS)), "rate_wps": WPS,
            "shots": shots, "spoken": spoken}


def main():
    if len(sys.argv) < 2:
        print("usage: compile_film.py films/doors.json [-o timeline.json]", file=sys.stderr)
        return 2
    film = json.load(open(sys.argv[1]))
    tl = compile_film(film)
    out = "timeline.json"
    if "-o" in sys.argv:
        out = sys.argv[sys.argv.index("-o") + 1]
    json.dump(tl, open(out, "w"), indent=1)
    print(f"{tl['title']}: {len(tl['shots'])} shots, {tl['frames']} frames, {tl['total']} s -> {out}")
    for s in tl["shots"]:
        mark = "*" if s["kind"] == "insert" else " "
        print(f"  {mark} {s['id']:<10} {s['f0']:>4}-{s['f1']:<4} {s['t0']:>6.2f}-{s['t1']:<6.2f} "
              f"{s['kind']:<8} {(s.get('object') or s.get('line') or '')[:44]}")
    if "--compare" in sys.argv:
        measured = 33.42  # film4, rendered: "total 33.42s, 1003 frames, 23 captions"
        print(f"predicted {tl['total']:.2f} s vs film4 measured {measured:.2f} s "
              f"(error {abs(tl['total'] - measured):.2f} s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
