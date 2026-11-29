import numpy as np, subprocess, json, sys
path = sys.argv[1]
w, h = 90, 160
p = subprocess.run(f"ffmpeg -v error -i {path} -vf scale={w}:{h},format=gray -f rawvideo -", shell=True, capture_output=True)
a = np.frombuffer(p.stdout, dtype=np.uint8).reshape(-1, h, w).astype(np.float32)
d = np.abs(np.diff(a, axis=0)).mean(axis=(1, 2))
thr = max(8.0, float(np.percentile(d, 99)))
cuts = [0] + [i + 1 for i in range(1, len(d) - 1) if d[i] > thr and d[i] >= d[i - 1] and d[i] >= d[i + 1]]
keep = []
for c in cuts:
    if not keep or c - keep[-1] >= 10:
        keep.append(c)
print("frames", a.shape[0], "thr", round(thr, 2), "cuts", len(keep))
lens = [(keep[i + 1] - keep[i]) / 30 for i in range(len(keep) - 1)]
print("mean", round(float(np.mean(lens)), 2), "median", round(float(np.median(lens)), 2),
      "min", round(min(lens), 2), "max", round(max(lens), 2))
print("cuts(s):", [round(c / 30, 2) for c in keep])
json.dump(keep, open(path.rsplit(".", 1)[0] + "_cuts.json", "w"))
