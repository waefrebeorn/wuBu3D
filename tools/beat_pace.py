"""Cut a beat that runs too long into two shots -- one rule, shared by every film builder.

A beat is one line of the voice. The shot table is one row per beat. That is fine until a line runs long: a 4.2 s line
becomes a 4.2 s freeze, and every reference short in this genre cuts at about 1.5 s. film2 measured it first (mean
2.597 s, longest 4.740 s) and fixed it in its own builder; why, toon and film10 were never fixed and pace_all printed
3.427, 3.141 and 3.895 mean with holds up to 5.98 s.

So the rule lives here, once: a beat whose SHOT (end - start, not the voice span -- the gap to the next line belongs to
this shot) runs past `hold` is cut at its midpoint into two shots on the same line, same place, same axis, the second
half at `push` of the distance to its look point. The words split at the same midpoint so the two halves do not
re-caption the same text.
"""

HOLD = 2.0   # the shipped rate: the references cut at 0.99-1.40 s mean with a 2.3-2.7 s ceiling
PUSH = 0.78
MIN_RADIUS = 2.0   # metres from the look point; below this the second half swings instead of pushing


def split_holds(beats, hold=HOLD, push=PUSH, rounds=3):
    """Return a new beat list where any beat longer than `hold` seconds is cut in two.

    ROUNDS, NOT ONE PASS. A nine-second beat split once is two four-and-a-half second beats, and the first version
    stopped there: film10 came back at a 2.37 s mean with four shots still over three seconds while the tool claimed
    it had applied a 2.0 s hold. Splitting repeats until nothing is long or the rounds run out.
    """
    for _ in range(rounds):
        if all((b["end"] - b["start"]) <= hold for b in beats):
            break
        beats = _split_once(beats, hold, push)
    return beats


def _split_once(beats, hold=HOLD, push=PUSH):
    out = []
    for b in beats:
        span = b["end"] - b["start"]
        if span <= hold:
            out.append(b)
            continue

        mid = b["start"] + span * 0.5
        ws = (b.get("text") or "").split()
        half = max(1, len(ws) // 2) if len(ws) > 1 else len(ws)

        a = dict(b)
        a["end"] = mid
        if "t1" in a:
            a["t1"] = min(a["t1"], mid)
        if ws:
            a["text"] = " ".join(ws[:half])

        c = dict(b)
        c["start"] = mid
        if "t0" in c:
            c["t0"] = max(c["t0"], mid)
        if ws:
            c["text"] = " ".join(ws[half:])
        if "wi" in c:
            c["wi"] = b["wi"] + half
        if "wn" in c:
            c["wn"] = max(0, b["wn"] - half)

        cam, look = b.get("cam"), b.get("look")
        if cam and look:
            # A CUT CHANGES SIZE, IT DOES NOT SLIDE ROUND THE SUBJECT. The first version pushed 22 percent along the
            # same axis, and when the radius was too short for that it swung 14 degrees -- on screen both are two
            # shots of one person at one size with the camera nudged, which is the note that came back ("panning
            # across the same character twice, jarring"). A pair now changes size by at least a third of the larger
            # class, which needs the reciprocal-distance relation: class is proportional to 1/distance.
            lx, ly, lz = look
            dx, dz = cam[0] - lx, cam[2] - lz
            d = (dx * dx + dz * dz) ** 0.5 or 1.0
            w0 = b.get("frac", 0.0) or 0.0
            if w0 > 0:
                if w0 <= 0.45:
                    wt = 0.72
                elif w0 >= 0.80:
                    wt = 0.45
                elif w0 > 0.55:
                    wt = 0.34
                else:
                    wt = 0.88
                nd = max(MIN_RADIUS, d * (w0 / wt))
            else:
                nd = d * 0.62 if d * 0.62 >= MIN_RADIUS else d * 1.60
            k = nd / d
            c["cam"] = (lx + dx * k, cam[1], lz + dz * k)
            if w0 > 0 and "name" in c:
                c["name"] = c["name"] + "#2"
                c["frac"] = wt

        out.append(a)
        out.append(c)
    return out


def report(beats, label="beats"):
    """Print the numbers the pace gate uses, so a builder can say what it produced."""
    n = len(beats)
    tot = beats[-1]["end"]
    longest = max(b["end"] - b["start"] for b in beats)
    over = sum(1 for b in beats if (b["end"] - b["start"]) > HOLD)
    print("%s: %d shots, %.2fs, mean %.3fs, longest %.3fs, %d over %.1fs"
          % (label, n, tot, tot / n, longest, over, HOLD))
