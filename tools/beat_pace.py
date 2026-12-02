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

HOLD = 3.0
PUSH = 0.78
MIN_RADIUS = 2.0   # metres from the look point; below this the second half swings instead of pushing


def split_holds(beats, hold=HOLD, push=PUSH):
    """Return a new beat list where any beat longer than `hold` seconds is cut in two."""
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
            # A PUSH INTO THE ACTOR IS NOT A CUT, IT IS THE INSIDE OF HIS HEAD. film2 measured it at a 2 s hold:
            # "cast covers 503361/518400 px -- the camera is inside the body" on the frame after the cut. A shot that
            # is already a close-up has no 22% of radius to give, so the second half swings round the subject at the
            # same distance instead.
            lx, ly, lz = look
            dx, dz = cam[0] - lx, cam[2] - lz
            d = (dx * dx + dz * dz) ** 0.5
            if d * push >= MIN_RADIUS:
                c["cam"] = (lx + dx * push, cam[1], lz + dz * push)
            else:
                a = 0.2443  # 14 degrees
                ca, sa = 0.9694, 0.2419
                c["cam"] = (lx + dx * ca - dz * sa, cam[1], lz + dx * sa + dz * ca)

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
