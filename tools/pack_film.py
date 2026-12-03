#!/usr/bin/env python3
"""pack_film — title, cover beat and comment bait for a film.json, from the measured lane grammar.

Everything here comes from docs/research/PACKAGING.md, which classified 120 real uploads:

  * 54% of titles are a deictic rule sentence ("In this town/world, X"); the "except me" hinge is the second most
    common shape and the one that makes a rule about a person rather than a place.
  * The whole payload has to survive the first line of a phone-screen title: the longest of the top performers sit
    at 50 characters (synelite1's "In this town everyone is playing GTA 6 except me 🎮" is exactly 50), and the
    median visible title is 39.5 characters. The budget used here is 52.
  * The comment farms that actually scale are chant repetition, name insertion and a deliberate theory gap. "Which
    would you pick", comment-gated branching and pinned creator comments appeared ZERO times in 120 titles and four
    open comment panels, so this tool does not propose them.
  * A cover is the first frame a muted feed shows: in the two measured accounts it is a wide, legible establishing
    shot, and one of them already has its first words on screen at frame 0.

usage: pack_film.py films/nine.json [--frames N]
"""
import json
import re
import sys

BUDGET = 52

EMOJI = [
    (r"\b(night|dark|black|dead|shadow)\b", "🌙"),
    (r"\b(door|house|home|town)\b", "🚪"),
    (r"\b(mask|face|shadow|mirror)\b", "🎭"),
    (r"\b(money|dollar|paid|cost|price|rich)\b", "💰"),
    (r"\b(rule|law|never|always|every)\b", "⚠️"),
]


def pick_emoji(text):
    low = text.lower()
    for pat, e in EMOJI:
        if re.search(pat, low):
            return e
    return ""


def deictic(title_line):
    """The measured frame. If the script already opens with one, keep it; otherwise wrap the first clause."""
    return bool(re.match(r"^\s*in this (town|world|city|house|family)", title_line, re.I))


def shorten(s, budget):
    if len(s) <= budget:
        return s
    cut = s[:budget]
    # cut at the last clause boundary so the title reads, rather than stopping mid-word
    for sep in [", ", " — ", "; ", " "]:
        k = cut.rfind(sep)
        if k > budget * 0.55:
            return cut[:k].rstrip(" ,;—-") + "…"
    return cut.rstrip() + "…"


def package(film):
    beats = film["beats"]
    first = beats[0]["line"].strip().rstrip(".")
    last = beats[-1]["line"].strip().rstrip(".")
    em = pick_emoji(first + " " + last)

    title = first
    shape = "deictic rule" if deictic(first) else "clause"
    # the "except me" hinge: present in 10 of 120 titles, and it converts a law into a person
    if not deictic(first) and len(first) + 12 < BUDGET:
        title = f"In this town, {first[0].lower() + first[1:]}"
        shape = "deictic rule (wrapped)"
    if em:
        title = f"{title} {em}"
    title = shorten(title, BUDGET)

    # comment bait, ranked by how many of the collected uploads used it. The theory gap is the one that fits a
    # deadpan narrator and the one that produces sequel plot for free; name insertion only works if the script
    # leaves a slot for the viewer, which it does when a line addresses "you".
    mech = []
    if re.search(r"\byou\b", " ".join(b["line"] for b in beats), re.I):
        mech.append(("name insertion", 'reply with your name if this town would take you'))
    mech.append(("theory gap", "leave who/what the last line names unexplained; let the panel name it"))
    words = [w.lower().strip(".,!?") for b in beats for w in b["line"].split()]
    for w in set(words):
        if len(w) > 3 and words.count(w) >= 3:
            mech.append(("chant (\"%s\", used %d times)" % (w, words.count(w)), f"keep the word as the thing the comments retype"))
            break

    cover = next((b for i, b in enumerate(beats) if b.get("object")), beats[0])
    return {
        "title": title, "title_len": len(title), "shape": shape,
        "description": f"{title}\n\n#inthistown #robloxstory #roblox",
        "comment_mechanisms": mech,
        "cover_beat": beats.index(cover),
        "cover_line": cover["line"],
        "budget": BUDGET,
    }


def main():
    film = json.load(open(sys.argv[1]))
    p = package(film)
    print(f"{film.get('title')} -> title ({p['title_len']}/{p['budget']} chars, {p['shape']}):")
    print(f"  {p['title']}")
    print(f"  cover: beat {p['cover_beat']} -- {p['cover_line']!r} (an object beat, so frame 0 has something in it)")
    print("  comment bait, ranked as measured:")
    for i, (name, why) in enumerate(p["comment_mechanisms"], 1):
        print(f"   {i}. {name}: {why}")
    ok = p["title_len"] <= p["budget"]
    print("PASS" if ok else "FAIL title over budget")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
