#!/usr/bin/env python3
"""sb — the story engine. SLERM of BeatBandit's load-bearing idea, rebuilt in my own stack.

The one decision everything rests on: a PROJECT is an object, not a conversation. Beats, characters, scenes, pages,
versions and proposals live in one JSON file, so any later step reads the whole story instead of being re-told it.

Then the part BeatBandit does not do: a beat is not a description, it is a BUDGET. Seventeen measured reference films
average a 1.409 s shot, so total duration / 1.409 allocates a shot count per beat, and the EDL that falls out is
arithmetic, not a re-roll. Same EDL, same frames.

Usage:
  python3 sb/engine.py new  --title T --premise P --seconds 47 [--out proj.json]
  python3 sb/engine.py show proj.json
  python3 sb/engine.py edl  proj.json [--out edl.json]
"""
import json, math, sys, argparse, hashlib

# The eight key beats, in the order professionals work in (BeatBandit's own beat names, rebuilt as data).
# `w` is the share of runtime the beat gets on screen; they sum to 1.0.
BEATS = [
    ("Opening Image",  "I",   0.10, "the world and the wound, before anything moves"),
    ("Catalyst",       "I",   0.10, "the thing that makes the old world untenable"),
    ("Break Into Two", "II-A",0.13, "a choice with a price, taken knowingly"),
    ("B Story",        "II-A",0.11, "the relationship that carries the theme"),
    ("Midpoint",       "MID", 0.14, "the false win or the real cost; the floor moves"),
    ("Bad Guys Close In","II-B",0.14,"pressure from the direction the hero refused to look"),
    ("All Is Lost",    "III", 0.16, "the thing they cannot fix, on screen, in one image"),
    ("Final Image",    "III", 0.12, "the opening image, changed"),
]

MEAN_SHOT = 1.154   # calibrated: 16 films, 30 fps, threshold 12 (docs/REF_CALIBRATED.tsv)   # HAND-COUNTED, 2026-11-30: 30 frames at 2 fps over the first 15 s of jizelle_patriot's short show
                   # 10 distinct camera setups = 1.5 s per shot. That count is the anchor every detector gets checked
                   # against. Two earlier values were wrong for opposite reasons: 1.409 came from a 2 fps sampler and
                   # was right by luck (the shots are longer than the sampler's 0.5 s resolution); 1.04 came from a
                   # threshold so low it counted motion as edits. Detectors only agree with the eye at ~1.5 s.
# Length bands from the same 17 films. The shortest real film in the corpus is 58.7 s and the median is 100.9 s, so a
# 46-second short is not "a short film" in this lane — it is outside it. The engine refuses to pretend otherwise.
BANDS = {"short": (58.7, 95.0), "standard": (94.9, 145.0), "long": (144.9, 480.0)}
CAMERAS = ["face", "wide", "over_shoulder"]   # the engine never holds one angle for a whole beat


def allocate(seconds):
    """Beats -> shots, by the measured cut rate. Returns [(beat, act, shots, dur, why)]."""
    out = []
    for name, act, w, why in BEATS:
        dur = seconds * w
        shots = max(1, int(round(dur / MEAN_SHOT)))
        out.append([name, act, shots, round(dur, 3), why])
    # repair rounding drift so the shot durations sum to the requested runtime exactly
    total = sum(b[2] for b in out)
    target = max(1, int(round(seconds / MEAN_SHOT)))
    i = 0
    while total < target:
        out[i % len(out)][2] += 1; total += 1; i += 1
    while total > target:
        k = max(range(len(out)), key=lambda j: out[j][2])
        if out[k][2] <= 1: break
        out[k][2] -= 1; total -= 1
    for b in out:
        b[3] = round(b[3], 3)
    return out


def project(title, premise, seconds, chars=()):
    pid = hashlib.sha1((title + premise + ("%.1f" % seconds)).encode()).hexdigest()[:10]
    return {
        "id": pid, "title": title, "premise": premise, "seconds": seconds,
        "version": 1,
        # the three questions a writers' room asks; answers are the writer's, kept as fields so later stages can read them
        "interrogation": {
            "why_them": "", "what_they_want": "", "who_obstructs": "",
        },
        "beats": [{"n": i + 1, "name": n, "act": a, "weight": w, "purpose": y, "shots": s, "dur": d}
                  for i, (n, a, s, d, y, w) in enumerate(
                      [(b[0], b[1], b[2], b[3], b[4], BEATS[i][2]) for i, b in enumerate(allocate(seconds))])],
        "characters": list(chars),
        # a scene list where each scene CAUSES the next: `because` is mandatory, not decorative
        "scenes": [],
        "pages": [],
        "proposals": [],   # AI suggestions arrive here as before/after, never written straight into the story
        "edl": [],
    }


def make_edl(p):
    """Beats -> shots -> EDL. Each shot carries its beat, duration, camera and the caption slot it owns."""
    edl, i = [], 0
    for b in p["beats"]:
        n = max(1, b["shots"])
        per = b["dur"] / n
        for k in range(n):
            i += 1
            edl.append({
                "shot": i, "beat": b["name"], "act": b["act"], "beat_n": b["n"],
                "dur": round(per, 3),
                "cam": CAMERAS[k % len(CAMERAS)],
                "caps": "",
            })
    p["edl"] = edl
    return edl


def check(p):
    e = p["edl"] or make_edl(p)
    durs = [s["dur"] for s in e]
    mean = sum(durs) / len(durs)
    total = sum(durs)
    problems = []
    if abs(mean - MEAN_SHOT) > 0.112:
        problems.append("mean shot %.3f outside 1.409 +- 0.112" % mean)
    # ONE measured band, because the corpus does not support three. Shortest film 58.7 s, longest 480.0 s, median
    # 100.9 s. Anything outside it is out of the lane regardless of what it calls itself.
    if total < 53.08:
        problems.append("total %.1fs is SHORTER than the shortest film in the corpus (53.08 s): add %.1fs of story, "
                        "not more shots -- the cut rate is already right" % (total, 53.08 - total))
    elif total > 480.0:
        problems.append("total %.1fs is LONGER than the longest film in the corpus (480.0 s)" % total)
    cams = {s["cam"] for s in e}
    if len(cams) < 2:
        problems.append("one camera for the whole film: %s" % cams)
    return {"shots": len(e), "total": round(total, 2), "mean": round(mean, 3),
            "max": round(max(durs), 3), "min": round(min(durs), 3),
            "cameras": sorted(cams), "ok": not problems, "problems": problems}


def main():
    ap = argparse.ArgumentParser(prog="sb")
    sub = ap.add_subparsers(dest="cmd", required=True)
    a = sub.add_parser("new"); a.add_argument("--title", required=True); a.add_argument("--premise", required=True)
    a.add_argument("--seconds", type=float, default=94.0); a.add_argument("--out", default="project.json")
    a.add_argument("--format", default="standard", choices=sorted(BANDS))
    b = sub.add_parser("show"); b.add_argument("path")
    c = sub.add_parser("edl"); c.add_argument("path"); c.add_argument("--out", default="edl.json")
    args = ap.parse_args()

    if args.cmd == "new":
        p = project(args.title, args.premise, args.seconds)
        p["format"] = args.format
        make_edl(p)
        json.dump(p, open(args.out, "w"), indent=1)
        st = check(p)
        print("%s  %s  %.0fs  %d shots  mean %.3f s" % (p["id"], p["title"], p["seconds"], st["shots"], st["mean"]))
        print("ok" if st["ok"] else "PROBLEMS: " + "; ".join(st["problems"]))
    elif args.cmd == "show":
        p = json.load(open(args.path))
        for bb in p["beats"]:
            print("%-2d %-18s %-4s %3d shots %6.2fs  %s" % (bb["n"], bb["name"], bb["act"], bb["shots"], bb["dur"], bb["purpose"]))
        print(check(p))
    elif args.cmd == "edl":
        p = json.load(open(args.path))
        make_edl(p)
        json.dump(p["edl"], open(args.out, "w"), indent=1)
        print(json.dumps(check(p)))


if __name__ == "__main__":
    main()
