#!/usr/bin/env python3
"""eyeball — embeddings eyeball for code-only agents.

CLIP ViT-B/32 image embeddings over frames so an agent with no vision can still
eyeball a film: shot boundaries (same/different shot), which frames belong
together, and a text label ranking when candidates are far apart.

Usage:
  eyeball.py frames dir/*.png [--step 1]
  eyeball.py video.mp4 [--step 24] [--max N]
  eyeball.py --shots dir/*.png        # only the shot map, no pairwise table

Prints a shot map: frame ranges grouped by shot with a same/different read.
"""
import argparse
import glob
import json
import math
import os
import re
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

MODEL = os.environ.get("EYEBALL_MODEL", "/opt/data/models/eyeball/vision_model.onnx")
TEXT_MODEL = os.environ.get("EYEBALL_TEXT_MODEL", "/opt/data/models/eyeball/text_model.onnx")
VOCAB = os.environ.get("EYEBALL_VOCAB", "/opt/data/models/eyeball/vocab.json")
MERGES = os.environ.get("EYEBALL_MERGES", "/opt/data/models/eyeball/merges.txt")
SIZE = 224
try:
    _RESAMPLE = Image.Resampling.BILINEAR
except AttributeError:
    _RESAMPLE = Image.BILINEAR

# ---- CLIP text side: byte-level BPE (vocab.json + merges.txt, tokenizer.json rules) ----
def _b2u():
    bs = list(range(ord("!"), ord("~") + 1)) + list(range(ord("¡"), ord("¬") + 1)) + list(range(ord("®"), ord("ÿ") + 1))
    cs = bs[:]
    n = 0
    for b in range(256):
        if b not in bs:
            bs.append(b)
            cs.append(256 + n)
            n += 1
    m = {b: chr(c) for b, c in zip(bs, cs)}
    m[32] = "Ġ"
    return m

_B2U = _b2u()
_U2B = {v: k for k, v in _B2U.items()}
_PAT = re.compile(r"<\|startoftext\|>|<\|endoftext\|>|'s|'t|'re|'ve|'m|'ll|'d|[A-Za-z]+|[0-9]|[^\sA-Za-z0-9]+")

class _T:
    def __init__(self):
        self.vocab = json.load(open(VOCAB))
        self.ranks = {}
        with open(MERGES, encoding="utf-8") as f:
            for line in f:
                parts = line.split()
                if len(parts) == 2:
                    self.ranks[tuple(parts)] = len(self.ranks)
        self.cache = {}

    def bpe(self, text_word):
        if text_word in self.cache:
            return self.cache[text_word]
        word = list(text_word)
        last = len(word) - 1
        word[last] = word[last] + "</w>" if not word[last].endswith("</w>") else word[last]
        pairs = set()
        for i in range(len(word) - 1):
            pairs.add((word[i], word[i + 1]))
        if not pairs:
            out = tuple(word)
            self.cache[text_word] = out
            return out
        while True:
            best = None
            for p in pairs:
                r = self.ranks.get(p)
                if r is not None and (best is None or r < best[0]):
                    best = (r, p)
            if best is None:
                break
            r, p = best
            new = []
            i = 0
            while i < len(word):
                if i < len(word) - 1 and (word[i], word[i + 1]) == p:
                    new.append(word[i] + word[i + 1])
                    i += 2
                else:
                    new.append(word[i])
                    i += 1
            word = new
            if len(word) == 1:
                break
            pairs = set()
            for i in range(len(word) - 1):
                pairs.add((word[i], word[i + 1]))
        out = tuple(word)
        self.cache[text_word] = out
        return out

    def encode(self, text):
        text = " ".join(text.split()).lower()
        words = text.split()
        toks = []
        for wi, w in enumerate(words):
            raw = "".join(_B2U[b] for b in w.encode("utf-8"))
            if wi > 0:
                toks.append("Ġ")
            seg = self.bpe(raw)
            toks.extend(seg)
        ids = []
        for t in toks:
            if t in self.vocab:
                ids.append(self.vocab[t])
            else:
                # fall back to single chars
                for ch in t:
                    if ch in self.vocab:
                        ids.append(self.vocab[ch])
        return ids

MEAN = np.array([0.48145466, 0.4578275, 0.40821073], dtype=np.float32)
STD = np.array([0.26862954, 0.26130258, 0.27577711], dtype=np.float32)


def preprocess(path):
    img = Image.open(path).convert("RGB")
    w, h = img.size
    scale = SIZE / min(w, h)
    nw, nh = int(round(w * scale)), int(round(h * scale))
    img = img.resize((nw, nh), _RESAMPLE)
    left = (nw - SIZE) // 2
    top = (nh - SIZE) // 2
    img = img.crop((left, top, left + SIZE, top + SIZE))
    arr = np.asarray(img, dtype=np.float32) / 255.0
    arr = (arr - MEAN) / STD
    arr = arr.transpose(2, 0, 1)[None]
    return arr


def embed(session, paths, batch=8):
    outs = []
    for i in range(0, len(paths), batch):
        chunk = paths[i:i + batch]
        px = np.concatenate([preprocess(p) for p in chunk], axis=0)
        emb = session.run(None, {"pixel_values": px})[0]
        outs.append(emb)
    e = np.concatenate(outs, axis=0)
    e = e / np.linalg.norm(e, axis=1, keepdims=True)
    return e


def cos(a, b):
    return float(np.dot(a, b))


def shot_map(embs, threshold=0.80):
    """Group consecutive frames: same shot while cos >= threshold."""
    shots = []
    cur = [0]
    for i in range(1, len(embs)):
        if cos(embs[i - 1], embs[i]) >= threshold:
            cur.append(i)
        else:
            shots.append(cur)
            cur = [i]
    shots.append(cur)
    return shots


def label(c):
    if c >= 0.92:
        return "same"
    if c >= threshold_default:
        return "edge"
    return "cut"


threshold_default = 0.80


def frames_from_video(path, step, maxn):
    d = tempfile.mkdtemp(prefix="eyeball_frames_")
    out = os.path.join(d, "%06d.png")
    sel = ""
    if step:
        sel = f"select='not(mod(n\\,{step}))'"
    cmd = ["ffmpeg", "-loglevel", "error", "-i", path, "-vf", sel or "null", "-fps_mode", "passthrough", out]
    subprocess.run(cmd, check=True)
    files = sorted(glob.glob(os.path.join(d, "*.png")))
    if maxn:
        files = files[:: max(1, len(files) // maxn)][:maxn]
    return files


def text_embeds(session, texts, maxlen=77):
    t = _T()
    outs = []
    for i in range(0, len(texts), 8):
        rows = []
        for txt in texts[i:i + 8]:
            ids = t.encode(txt)[:maxlen - 2]
            seq = [49406] + ids + [49407]
            seq = (seq + [0] * maxlen)[:maxlen]
            rows.append(seq)
        x = np.array(rows, dtype=np.int64)
        e = session.run(None, {"input_ids": x})[0]
        e = e / (np.linalg.norm(e, axis=1, keepdims=True) + 1e-9)
        outs.append(e)
    return np.concatenate(outs, axis=0)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("inputs", nargs="+")
    ap.add_argument("--step", type=int, default=0)
    ap.add_argument("--max", type=int, default=0)
    ap.add_argument("--shots", action="store_true")
    ap.add_argument("--text", nargs="*", default=None,
                    help="captions to rank against the first frame (far-apart candidates only)")
    args = ap.parse_args()

    files = []
    for inp in args.inputs:
        if os.path.isdir(inp):
            files += sorted(glob.glob(os.path.join(inp, "*.png")) + glob.glob(os.path.join(inp, "*.jpg")))
        elif inp.lower().endswith((".mp4", ".mov", ".webm", ".y4m")):
            files += frames_from_video(inp, args.step, args.max)
        else:
            files.append(inp)
    files = files[:args.max] if args.max else files
    if not files:
        print("no frames")
        return 1
    import onnxruntime as ort
    s = ort.InferenceSession(MODEL, providers=["CPUExecutionProvider"])
    embs = embed(s, files)
    shots = shot_map(embs)
    print(f"frames: {len(files)} shots: {len(shots)}")
    for k, sh in enumerate(shots):
        rng = files[sh[0]].split("/")[-1]
        rng2 = files[sh[-1]].split("/")[-1]
        print(f"shot {k+1}: {rng} .. {rng2}  n={len(sh)}")
    if not args.shots:
        print("consecutive reads:")
        prev = None
        for i in range(1, len(embs)):
            c = cos(embs[i - 1], embs[i])
            print(f"  {i-1:>4}->{i:<4} {label(c)}")
    if args.text is not None and files:
        import onnxruntime as ort2
        ts = ort2.InferenceSession(TEXT_MODEL, providers=["CPUExecutionProvider"])
        caps = [c for c in args.text if c]
        if caps:
            te = text_embeds(ts, caps)
            frame = embs[0]
            scored = sorted(range(len(caps)), key=lambda i2: -cos(frame, te[i2]))
            print("caption ranking against first frame:")
            for r, i2 in enumerate(scored):
                print(f"  {r+1}. {caps[i2]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())