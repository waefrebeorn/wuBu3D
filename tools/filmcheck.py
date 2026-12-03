#!/usr/bin/env python3
"""filmcheck — the grammar gate for a film's script, before anything renders.

A film is data now, not a Python script (docs/research/REWORK.md, stage 1). The rules below are the ones this
project measured off the reference shorts (docs/research/AUDIO_RULES.md, AUDIO_FINGERPRINTS.md, SCRIPT_SWIPE.md),
so a script that fails here is a script that is outside the lane, and no amount of rendering will fix that.

Exit code 0 = the script is in the grammar. 1 = it is not, and every failure is named with the line it is on.

WHAT THIS CANNOT CHECK, and must not pretend to: whether a line is funny, whether the rule is a good rule,
whether the payoff lands, or whether a shot exists that can photograph what a line says. Those are the jobs of
the reader and of the QA stage; a checker that claims them would just add confidence to a bad script.
"""
import json
import re
import sys

FUNCTION_WORDS = {
    "the", "a", "an", "and", "or", "but", "of", "to", "in", "on", "at", "for", "with", "as", "by",
    "is", "are", "was", "were", "be", "been", "my", "his", "her", "their", "its", "that", "this",
    "it", "he", "she", "they", "i", "you", "we", "me", "him", "them", "if", "so", "than", "then",
}


def words(line):
    return [w for w in re.split(r"\s+", line.strip()) if w]


def check(film):
    """Two registers are measured, and they do not share thresholds.

    DENSE is @_robloxstories / @0xFrosteeze: 4.39 and 4.33 words a second, 106 and 85 segments, gaps of 0.3-0.7 s,
    a bed that never stops, a cut every 1.3-1.4 s. SPARSE is the loft register film4 was written to: 55 words, real
    silence between lines, one thought per beat. Judging either one by the other's numbers is how film4 ended up
    dense-genre presentation on sparse-genre pacing.
    """
    fails = []
    reg = film.get("register", "sparse")
    beats = film.get("beats") or []
    lines = [b.get("line", "") for b in beats]
    gaps = [float(b.get("gap", 0.0)) for b in beats]

    if reg == "dense":
        target = float(film.get("target_seconds", 40))
        rate = total_all = sum(len(w.split()) for w in lines)
        rate = total_all / target if target else 0
        if not (3.9 <= rate <= 4.8):
            fails.append(f"{rate:.2f} words/s over {target:.0f}s: the dense register measures 4.33-4.39")
        if len(lines) < 15:
            fails.append(f"{len(lines)} lines: a dense film wants 15 or more")
        if total_all < 120:
            fails.append(f"{total_all} words: a dense film of this length wants 120 or more")
        for i, g in enumerate(gaps):
            if g > 0.9:
                fails.append(f"gap after line {i + 1}: {g:.2f}s -- dense films never stop for longer than 0.9s")
        if lines and lines[-1].strip().endswith("?"):
            fails.append("the last line is a question; the lane states the consequence instead")
        return fails, total_all

    # 1. the shape of the thing: nine to eleven spoken lines (the reference talker has nine).
    if not (9 <= len(lines) <= 11):
        fails.append(f"line count {len(lines)}: the lane runs 9-11 spoken lines")

    # 2. each line is 4-7 words. The reference's median is 5 and its longest is 8.
    for i, ln in enumerate(lines):
        n = len(words(ln))
        # THE FINAL LINE IS ALLOWED TO RUN LONG. The reference's last line is twelve words ("dollars. So I have a
        # view. It is just very close.") because the turn is several sentences delivered unbroken; holding it to the
        # same 4-8 as a setup line would reject the reference's own ending.
        hi = 14 if i == len(lines) - 1 else 8
        if n < 4 or n > hi:
            fails.append(f"line {i + 1}: {n} words (want 4-{hi}): {ln!r}")
        # ...and it may end on a preposition, because "I let him in." is a consequence, not a fragment. Every other
        # line must not, which is the defect the caption gate found 22 of.
        if i != len(lines) - 1 and n and words(ln)[-1].lower().strip(".,!?") in FUNCTION_WORDS:
            fails.append(f"line {i + 1}: ends on a function word: {ln!r}")

    # 3. total length: the reference is 55 words for 32 s. 45-80 is the band.
    total = sum(len(words(l)) for l in lines)
    if not (45 <= total <= 80):
        fails.append(f"total {total} words (want 45-80)")

    # 4. the silence. Seven or eight written gaps, each 1.4-2.2 s, and the LONGEST one immediately before the
    #    last two lines -- that is where the reference puts it, and it is what the reveal sits behind.
    real = [(i, g) for i, g in enumerate(gaps) if g > 0]
    if not (6 <= len(real) <= 9):
        fails.append(f"{len(real)} written gaps (want 6-9)")
    for i, g in real:
        if not (1.4 <= g <= 2.2):
            fails.append(f"gap after line {i + 1}: {g:.2f}s (want 1.4-2.2)")
    if real:
        longest = max(real, key=lambda ig: ig[1])
        if longest[0] < len(lines) - 3:
            fails.append(
                f"longest gap sits after line {longest[0] + 1} ({longest[1]:.2f}s); "
                f"it belongs before one of the last two lines")

    # 5. the payoff is a stated consequence, not a question to the audience. The swipe file counted 23 stated
    #    consequences against 1 real question in 37 collected videos.
    if lines and lines[-1].strip().endswith("?"):
        fails.append("the last line is a question; the lane states the consequence instead")

    # 6. the last two lines carry no gap between them: the turn runs on unbroken.
    if len(gaps) >= 2 and (gaps[-2] > 0 or gaps[-1] > 0):
        fails.append("the last two lines must run on unbroken (gap 0 after each)")

    # 7. an opening line has to be a rule, and a rule names its cost. Cheap proxy, named as a proxy: the first
    #    line must contain a cost word or a conditional marker.
    if lines:
        low = lines[0].lower()
        cost = re.search(r"\b(cost|costs|takes|took|lose|loses|pay|pays|rust|rusts|disappear|disappears|"
                         r"freeze|freezes|die|dies|forget|forgets|year|years|dollar|dollars|robux)\b", low)
        # "In this town, X" is the lane's most common opening and carries no conditional word at all -- five of the
        # 37 collected lines open that way. It counts as the frame the rule lives in.
        cond = re.search(r"\b(every|each|when|if|never|only|nobody|no one)\b", low) or re.search(r"in this town", low)
        if not (cost and cond):
            fails.append("opening line does not read as a rule with a cost "
                         "(needs a conditional and a price word): " + repr(lines[0]))
    return fails, total


def main():
    if len(sys.argv) < 2:
        print("usage: filmcheck.py film.json", file=sys.stderr)
        return 2
    film = json.load(open(sys.argv[1]))
    fails, total = check(film)
    name = film.get("title", sys.argv[1])
    print(f"{name}: {len(film.get('beats', []))} lines, {total} words, "
          f"{sum(1 for b in film['beats'] if float(b.get('gap', 0)) > 0)} written gaps")
    if fails:
        for f in fails:
            print("  FAIL", f)
        print("filmcheck: FAIL (%d)" % len(fails))
        return 1
    print("filmcheck: PASS (the script is inside the measured grammar)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
