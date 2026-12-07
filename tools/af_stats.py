#!/usr/bin/env python3
"""Print every statistic quoted in docs/research/AUDIO_FINGERPRINTS.md.

usage: python3 tools/af_stats.py [dir]   (dir defaults to refs/audio)
Reads <name>.mir.json, <name>.voice.json, <name>.words.json written by
c11_mir / c11_voice / tools/af_transcribe.py. Prints tables only; no guessing.
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))
import json
import math
import re
import statistics as st
import sys

DIR = (sys.argv[1] if len(sys.argv) > 1 else str(BOX / "refs/audio")).rstrip("/")
FILMS = ["loft", "numbers", "tung"]
NOTE = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
NUM = re.compile(r"^\$?(one|two|three|four|five|six|seven|eight|nine|ten|eleven|twelve|"
                 r"thirteen|fourteen|fifteen|sixteen|seventeen|eighteen|nineteen|twenty|"
                 r"thirty|forty|fifty|sixty|hundred|thousand|first|second|third|fourth|"
                 r"fifth|\d+)[s]?[.,!?]?$", re.I)


def db(x):
    return 20.0 * math.log10(x) if x > 0 else float("-inf")


def load(name, kind):
    with open(f"{DIR}/{name}.{kind}.json") as f:
        return json.load(f)


def sentences(name):
    """Split on . ! ? using word timestamps; keep start/end of each sentence."""
    ws = load(name, "words")["words"]
    out, cur = [], []
    for w in ws:
        cur.append(w)
        t = w["w"].strip()
        if re.search(r"[.!?]$", t) and t not in ("Mr.", "Mrs.", "Dr.", "Ms."):
            out.append({"s": round(cur[0]["s"], 2), "e": round(cur[-1]["e"], 2),
                        "text": "".join(x["w"] for x in cur).strip()})
            cur = []
    if cur:
        out.append({"s": round(cur[0]["s"], 2), "e": round(cur[-1]["e"], 2),
                    "text": "".join(x["w"] for x in cur).strip()})
    return out


def blocks(name, thr=0.02, gap_s=0.25, min_s=0.15):
    """Audible blocks from c11_mir per-frame rms: frames >= thr, merged across
    gaps <= gap_s, kept if >= min_s long."""
    m = load(name, "mir")
    rms, hop = m["rms"], m["hop_s"]
    out = []
    for i, v in enumerate(rms):
        if v < thr:
            continue
        if out and i * hop - (out[-1][1] + 1) * hop <= gap_s:
            out[-1][1] = i
        else:
            out.append([i, i])
    return [(round(a * hop, 2), round((b + 1) * hop, 2)) for a, b in out
            if (b - a + 1) * hop >= min_s]


def main():
    summary = []
    for name in FILMS:
        m, v = load(name, "mir"), load(name, "voice")
        fr = v["frames"]
        rms = m["rms"]
        n = len(rms)
        snd = [x for x in rms if x > 1e-6]
        snd_idx = [i for i, x in enumerate(rms) if x > 1e-6]
        cent = sorted(m["spectral_centroid_hz"][i] for i in snd_idx)
        roll = sorted(m["spectral_rolloff_hz"][i] for i in snd_idx)
        voiced = [f for f in fr if f["voiced"]]
        vf0 = [f for f in voiced if f["f0_yin"] > 0]
        f0 = sorted(f["f0_yin"] for f in vf0)
        hnr = sorted(f["hnr_db"] for f in voiced)
        chroma_mean = [st.mean(m["chroma"][k][i] for i in snd_idx) for k in range(12)]
        tot = sum(chroma_mean)
        from collections import Counter
        cnt = Counter(NOTE[max(range(12), key=lambda k: m["chroma"][k][i])] for i in snd_idx)
        sc = [st.mean(row[i] for i in snd_idx) for row in m["spectral_contrast_db"]]
        w = m["loudness_bands"].index("whole")
        loud = [x for x in m["per_beat_loudness_db"][w] if x > -100]
        ws = load(name, "words")["words"]
        segs = load(name, "words")["segments"]
        merged = []
        for a, b in sorted((s["start"], s["end"]) for s in segs):
            if merged and a <= merged[-1][1]:
                merged[-1][1] = max(merged[-1][1], b)
            else:
                merged.append([a, b])
        span = sum(b - a for a, b in merged)
        sents = sentences(name)
        lens = [len(re.findall(r"[A-Za-z0-9$']+", s["text"])) for s in sents]

        print(f"===== {name} =====")
        print(f"duration_s {m['duration_s']}  frames {n}  hop_s {m['hop_s']}  sounding_frames "
              f"{len(snd_idx)} ({100*len(snd_idx)/n:.1f}%)")
        print(f"centroid_hz median {st.median(cent):.1f}  p10 {cent[len(cent)//10]:.1f}  "
              f"p90 {cent[9*len(cent)//10]:.1f}   (median over ALL frames {st.median(m['spectral_centroid_hz']):.1f})")
        print(f"rolloff_hz  median {st.median(roll):.1f}  p10 {roll[len(roll)//10]:.1f}  "
              f"p90 {roll[9*len(roll)//10]:.1f}")
        print("chroma mean % over sounding frames " + " ".join(f"{NOTE[k]}:{100*c/tot:.1f}" for k, c in enumerate(chroma_mean)))
        print(f"chroma argmax per frame most common {cnt.most_common(3)} of {len(snd_idx)}")
        print("spectral_contrast_db per band " + " ".join(f"{x:.2f}" for x in sc) + f"  mean {st.mean(sc):.2f}")
        print(f"tempo_bpm {m['tempo_bpm']}  n_beats {m['n_beats']}  tempo_ac {m['tempo_ac']}")
        print(f"loudness whole-band mean {st.mean(loud):.2f} dB  median {st.median(loud):.2f} dB  "
              f"frames {len(loud)}/{len(m['per_beat_loudness_db'][w])}")
        print(f"rms speech median {st.median(snd):.4f} ({db(st.median(snd)):.1f} dBFS)  "
              f"p05 {sorted(rms)[n//20]:.4f}  p95 {sorted(rms)[19*n//20]:.4f}  "
              f"p05-below-median {db(sorted(rms)[n//20]/st.median(snd)):.1f} dB")
        print(f"voice: frames {len(fr)}  voiced {len(voiced)} ({100*len(voiced)/len(fr):.1f}%)  "
              f"f0(f0_yin, voiced) median {st.median(f0):.1f} p10 {f0[len(f0)//10]:.1f} "
              f"p90 {f0[9*len(f0)//10]:.1f} Hz  hnr median {st.median(hnr):.1f} dB  "
              f"hnr p10 {hnr[len(hnr)//10]:.1f} p90 {hnr[9*len(hnr)//10]:.1f}")
        gate = dict(voicing=sum(1 for f in fr if f["voicing"] >= 0.7),
                    cpp=sum(1 for f in fr if f["cpp_db"] >= 0.5),
                    hnr=sum(1 for f in fr if f["hnr_db"] >= 8.0))
        print(f"gate pass counts of {len(fr)}: voicing>=0.7 {gate['voicing']} "
              f"({100*gate['voicing']/len(fr):.1f}%)  cpp>=0.5 {gate['cpp']} "
              f"({100*gate['cpp']/len(fr):.1f}%)  hnr>=8 {gate['hnr']} ({100*gate['hnr']/len(fr):.1f}%)")
        print(f"f0_hz nonzero on {sum(1 for f in fr if f['f0_hz']>0)} frames; pyin_voiced on "
              f"{sum(1 for f in fr if f['pyin_voiced'])} frames")
        hist = Counter(int(x // 25 * 25) for x in f0)
        print("f0 histogram (25 Hz bins) " + " ".join(f"{k}:{v}" for k, v in sorted(hist.items())))
        print(f"words {len(ws)}  whisper segs {len(segs)}  merged speech span {span:.2f}s  "
              f"wps {len(ws)/span:.2f}  sum word durations "
              f"{sum(x['e']-x['s'] for x in ws):.2f}s  wps(worddur) {len(ws)/sum(x['e']-x['s'] for x in ws):.2f}")
        print(f"sentences {len(sents)}  median words/sentence {st.median(lens)}  mean {st.mean(lens):.1f}")
        print(f"derived: wpm {len(ws)/span*60:.1f} (word-duration basis {len(ws)/sum(x['e']-x['s'] for x in ws)*60:.1f})  "
              f"f0 span {12*math.log2(f0[9*len(f0)//10]/f0[len(f0)//10]):.1f} semitones  "
              f"f0 p90/median {f0[9*len(f0)//10]/st.median(f0):.2f}x = {12*math.log2(f0[9*len(f0)//10]/st.median(f0)):+.1f} st  "
              f"argmax share {100*cnt.most_common(1)[0][1]/len(snd_idx):.1f}%  "
              f"whisper-span duty {100*sum(b-a for a,b in merged)/m['duration_s']:.1f}%")
        print(f"rms sounding {100*len(snd_idx)/n:.1f}% of frames  median speech rms {st.median(snd):.4f} ({db(st.median(snd)):.1f} dBFS)")
        gaps = [round(sents[i+1]['s'] - sents[i]['e'], 2) for i in range(len(sents)-1)]
        gaps = [g for g in gaps if g > 0]
        if gaps:
            print(f"inter-sentence gap median {st.median(gaps):.2f}s p10 {sorted(gaps)[len(gaps)//10]:.2f} "
                  f"p90 {sorted(gaps)[9*len(gaps)//10]:.2f}  n {len(gaps)}")
        print("first 12 sentences:")
        for s in sents[:12]:
            print(f"  {s['s']:6.2f}  {s['text']}")
        print()

        summary.append(dict(name=name, f0=st.median(f0), cent=st.median(cent), voiced=100*len(voiced)/len(fr),
                            tempo=m["tempo_bpm"], words=len(ws), hnr=st.median(hnr)))

    print("===== loft speech blocks (rms>=0.02, merge gaps<=0.25s, keep>=0.15s) =====")
    bl = blocks("loft")
    ws = load("loft", "words")["words"]
    print(f"{'#':>2} {'start':>6} {'end':>6} {'len':>5}  words")
    prev_end = None
    assigned = {i: [] for i in range(len(bl))}
    for x in ws:                                  # nearest block wins
        c = (x["s"] + x["e"]) / 2.0
        d = [(0.0 if a <= c <= b else min(abs(c - a), abs(c - b)), k)
             for k, (a, b) in enumerate(bl)]
        dist, k = min(d)
        if dist <= 0.6:
            assigned[k].append(x["w"].strip())
    for k, (a, b) in enumerate(bl):
        txt = " ".join(assigned[k])
        gap = "" if prev_end is None else f"  (gap {a-prev_end:.2f}s)"
        print(f"{k+1:2d} {a:6.2f} {b:6.2f} {b-a:5.2f}  {txt}{gap}")
        prev_end = b
    print(f"blocks {len(bl)}  speech total {sum(b-a for a,b in bl):.2f}s of {load('loft','mir')['duration_s']:.2f}s = {100*sum(b-a for a,b in bl)/load('loft','mir')['duration_s']:.1f}%")
    print()

    print("===== loft words-vs-audible (whisper word start vs first audible frame) =====")
    wsent = sentences("loft")
    for s in wsent:
        hit = [bb for bb in bl if bb[1] > s['s'] and bb[0] < s['e'] + 0.1]
        aud = f"{hit[0][0]:.2f}-{hit[0][1]:.2f}" if hit else "-"
        print(f"  words {s['s']:6.2f}-{s['e']:6.2f}  audible {aud:14s} {s['text']}")
    print()

    print("===== numbers: number labels spoken, time-ordered (x100 merged) =====")
    nw = load("numbers", "words")["words"]
    labels, i = [], 0
    while i < len(nw):
        t = nw[i]["w"].strip()
        if NUM.match(t):
            s = nw[i]["s"]
            txt = t
            if i + 1 < len(nw) and nw[i + 1]["w"].strip().rstrip(".,!?").lower() in ("hundred", "hundreds", "thousand"):
                txt = t + " " + nw[i + 1]["w"].strip()
                i += 1
            labels.append((s, txt))
        i += 1
    for k, (s, t) in enumerate(labels[:10], 1):
        print(f"  label {k:2d}  {s:7.2f}  {t}")
    print()

    print("===== punctuation coverage (first segment with no . ! ?) =====")
    for name in FILMS:
        segs = load(name, "words")["segments"]
        bare = [s for s in segs if not re.search(r"[.!?]", s["text"])]
        first = bare[0]["start"] if bare else None
        print(f"  {name:8s} segments {len(segs):3d}  without terminal punctuation {len(bare):3d}  "
              f"first at {first if first is not None else '-'}")

    print("===== loft c11_voice bounds (vbounds.json) =====")
    vb = load("loft", "vbounds")
    print(f"  n_segments {vb['n_segments']}  " +
          " ".join(f"{s['start']:.2f}-{s['end']:.2f}" for s in vb["segments"]))

    print("===== voiced frames whose f0_hz is zero (pyin unvoiced) =====")
    for name in FILMS:
        fr = load(name, "voice")["frames"]
        v = sum(1 for f in fr if f["voiced"])
        z = sum(1 for f in fr if f["voiced"] and f["f0_hz"] == 0)
        print(f"  {name:8s} voiced {v}  of which f0_hz==0 {z}")

    print("===== SUMMARY =====")
    print(f"{'film':8s} {'f0_med':>7} {'f0_p10':>7} {'f0_p90':>7} {'voiced%':>8} {'cent':>7} {'tempo':>7} {'words':>6} {'hnr':>5}")
    for s, name in zip(summary, FILMS):
        f0all = sorted(f["f0_yin"] for f in load(name, "voice")["frames"] if f["voiced"] and f["f0_yin"] > 0)
        print(f"{s['name']:8s} {s['f0']:7.1f} {f0all[len(f0all)//10]:7.1f} {f0all[9*len(f0all)//10]:7.1f} "
              f"{s['voiced']:8.1f} {s['cent']:7.1f} {s['tempo']:7.1f} {s['words']:6d} {s['hnr']:5.1f}")


if __name__ == "__main__":
    main()
