#!/usr/bin/env python3
"""Transcribe a ref film with faster-whisper small.en (word timestamps).

usage: af_transcribe.py <wav16k> <out.json> <out.txt>
Writes {"segments":[{start,end,text,words:[{w,s,e,p}]}], "words":[...]} and a
readable txt.
"""
import json
import sys

from faster_whisper import WhisperModel

wav, outj, outt = sys.argv[1], sys.argv[2], sys.argv[3]
model = WhisperModel("small.en", device="cpu", compute_type="int8")
segs, words = [], []
for s in model.transcribe(wav, beam_size=5, word_timestamps=True,
                          vad_filter=False, condition_on_previous_text=False)[0]:
    ws = [{"w": w.word, "s": round(w.start, 3), "e": round(w.end, 3),
           "p": round(w.probability, 3)} for w in (s.words or [])]
    segs.append({"start": round(s.start, 3), "end": round(s.end, 3),
                 "text": s.text.strip(), "words": ws})
    words.extend(ws)
json.dump({"wav": wav, "model": "small.en", "segments": segs, "words": words},
          open(outj, "w"), indent=1)
with open(outt, "w") as f:
    for s in segs:
        f.write(f"[{s['start']:7.2f} -> {s['end']:7.2f}] {s['text']}\n")
print(f"{len(segs)} segments, {len(words)} words -> {outj}")
