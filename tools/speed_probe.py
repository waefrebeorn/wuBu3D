"""speed_probe — measure before optimising, on paper, with numbers.

Three questions, in order:

    1. how many fragments does a real frame actually touch?  (overdraw)
    2. where does the time go — raster or shade?
    3. does the machine have cores to spend?  (this box has 4 cpus on a shared quota)

Only the answers decide what to optimise. Guessing "it must be the shader" is how a week goes into a
loop that was never the bottleneck.
"""

import ctypes
import os
import time

import numpy as np

import cast_blocky as CB
import render_shaded as RS

_P = ctypes.c_void_p


def scene(n=14):
    f = []
    f += [(q, c, o) for q, c, o in CB.box(0, -0.05, -6.0, 9.0, 0.1, 26.0, (86, 84, 92))]
    for i in range(n):
        for j in range(n // 2):
            x = -3.2 + 0.48 * i
            z = -1.0 - 1.35 * j
            h = 0.35 + 0.28 * ((i * 7 + j * 3) % 5)
            f += [(q, c, o) for q, c, o in CB.box(x, h * 0.5, z, 0.17, h, 0.17,
                                                  (150 - 4 * i, 128 - 3 * j, 96))]
    return f


def main():
    w, h = 480, 720
    f = scene()
    cam = RS.B.Cam((0.2, 1.35, 3.0), (0.0, 0.9, -7.0), fov=52, w=w, h=h)
    kw = dict(bg=(20, 20, 26), lights=[(1.4, 3.6, 1.0, 9.0), (-1.0, 2.0, -3.0, 4.0)],
              ambient=0.32, gain=0.55, rim=0.15)

    t0 = time.perf_counter()
    im = RS.shaded_batch(f, cam, w, h, **kw)
    t_frame = time.perf_counter() - t0

    zb = np.array(RS._LAST_ZB, np.float32)
    visible = int(np.isfinite(zb).sum())
    tris = len(f) * 2
    print("scene: %d faces (%d tris), %dx%d" % (len(f), tris, w, h))
    print("frame: %.1f ms total, %.2f us per triangle" % (t_frame * 1000, t_frame * 1e6 / tris))
    print("visible pixels: %d of %d (%.1f%% coverage)" % (visible, w * h, 100.0 * visible / (w * h)))

    # overdraw: fragments written by the shader path vs pixels that survived depth test
    lib = RS._lib
    lib.wubu_shade_batch.restype = ctypes.c_int
    rgb = np.zeros((h, w, 3), np.uint8)
    zb2 = np.full((h, w), np.inf, np.float32)
    Q = np.array([x[0] for x in f], np.float32)
    cols = np.array([x[1] for x in f], np.float32)
    S, Z = cam.project(Q.reshape(-1, 3))
    S = S.reshape(-1, 4, 2)
    Z = Z.reshape(-1, 4)
    V = np.zeros((len(Q) * 2, 3, 11), np.float32)
    for t in range(len(Q)):
        for k, (a, b, c) in enumerate(((0, 1, 2), (0, 2, 3))):
            i = t * 2 + k
            for m, src in enumerate((a, b, c)):
                V[i, m, 0] = S[t, src, 0]
                V[i, m, 1] = S[t, src, 1]
                V[i, m, 2] = Z[t, src]
                V[i, m, 3:6] = Q[t, src]
    lights = np.array(kw["lights"], np.float32)
    eye = np.array(cam.eye, np.float32)
    frags = lib.wubu_shade_batch(rgb.ctypes.data_as(_P), zb2.ctypes.data_as(_P), w, h,
                                 V.ctypes.data_as(_P), len(V),
                                 np.repeat(cols, 3, axis=0).astype(np.float32).ctypes.data_as(_P),
                                 lights.ctypes.data_as(_P), len(lights), 0.32, 0.55, 0.15,
                                 eye.ctypes.data_as(_P))
    print("fragments shaded: %d, pixels visible: %d -> overdraw %.2fx"
          % (frags, visible, frags / max(1, visible)))

    # how much of the frame is work vs numpy round-trip
    t0 = time.perf_counter()
    for _ in range(5):
        RS.shaded_batch(f, cam, w, h, **kw)
    per = (time.perf_counter() - t0) / 5
    print("steady state: %.1f ms/frame -> %.1f fps for this scene" % (per * 1000, 1.0 / per))

    try:
        load = os.getloadavg()[0]
    except OSError:
        load = 0.0
    print("cpus: %d, load1 %.2f, affinity %s" % (os.cpu_count(), load,
                                                 len(os.sched_getaffinity(0))))


if __name__ == "__main__":
    main()
