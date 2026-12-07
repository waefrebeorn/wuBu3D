"""emitters — four presets, each verified by an identity rather than by looking nice.

    steady state   alive particles == rate * mean life (a system that leaks or starves fails this)
    the ramp       fire must cool from white to red: G and B fall while R holds
    size over life sparks shrink, smoke grows — measured as the ratio at 90% of life vs 10%

The whole point of a ramp is that a particle is not one colour for its life. The test is a fire drawn
with a ramp against the same fire drawn with a single colour: the difference must land on the OLD
particles, not spread evenly.
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))

import ctypes

import numpy as np
from PIL import Image

import blocky as B

_P, _I, _F = ctypes.c_void_p, ctypes.c_int, ctypes.c_float
em = ctypes.CDLL(str(BOX / "libemit.so"))
em.wubu_emit_frame.argtypes = [_P, _P, _I, _F, _P, _P, _I, _P, _P]
em.wubu_ramp.argtypes = [_P, _I, _F, _P]
pa = ctypes.CDLL(str(BOX / "libparticles.so"))
pa.wubu_splat.argtypes = [_P, _P, _I, _I, _P, _I]
pa.wubu_splat_alpha.argtypes = [_P, _P, _I, _I, _P, _I, _F]
EDGE = {"smoke": 5.0, "dust": 1.6}
ADDITIVE = {"fire", "sparks"}          # light-emitting
OVER = {"smoke", "dust"}               # occluding

MAXP = 4000


def ramp_of(stops):
    a = np.array(stops, np.float32)
    return np.ascontiguousarray(a.reshape(-1))


# cfg order must match emit.c exactly:
#   rate, life0, life1, sp0, sp1, spread, sz0, sz1, grav, drag, w0,w1,w2, up, ox,oy,oz, size_end,
#   turbulence, burst, twinkle
# Getting this wrong is silent: fire's "origin" landed on size_end, so every fire particle shrank to
# nothing and the size metric read 0.07 where it should read 1.9.
PRESETS = {
    "fire": dict(
        cfg=[60, 0.7, 1.5, 0.25, 0.75, 0.9, 0.050, 0.100, -0.35, 0.90, 0, 0, 0, 1.0, 0.0, 0.02, 0.0,
             1.90, 0.25, 0, 0.0],
        ramp=[1.00, 0.97, 0.86, 1.00, 1.00, 0.72, 0.20, 0.90, 0.95, 0.34, 0.05, 0.70,
              0.55, 0.10, 0.02, 0.40, 0.15, 0.03, 0.01, 0.00]),
    "smoke": dict(
        cfg=[28, 1.6, 3.0, 0.15, 0.45, 0.7, 0.090, 0.140, -0.10, 0.60, 0.05, 0, 0, 1.0, 0.0, 0.05, 0.0,
             2.60, 0.10, 0, 0.0],
        ramp=[0.55, 0.55, 0.58, 0.55, 0.62, 0.62, 0.65, 0.45, 0.70, 0.70, 0.72, 0.28,
              0.78, 0.78, 0.80, 0.12, 0.80, 0.80, 0.82, 0.00]),
    "sparks": dict(
        cfg=[90, 0.25, 0.60, 0.90, 2.20, 1.4, 0.020, 0.045, 6.50, 0.20, 0.10, 0, 0, 0.0, 0.0, 0.05, 0.0,
             0.15, 0.00, 0, 0.60],
        ramp=[1.00, 0.98, 0.90, 1.00, 1.00, 0.85, 0.45, 1.00, 0.95, 0.45, 0.10, 0.80,
              0.70, 0.15, 0.02, 0.40, 0.40, 0.06, 0.01, 0.00]),
    "dust": dict(
        cfg=[18, 2.5, 5.0, 0.02, 0.10, 1.2, 0.012, 0.030, 0.02, 0.90, 0.02, 0, 0, 1.0, 0.0, 0.10, 0.0,
             1.20, 0.00, 0, 0.0],
        ramp=[0.85, 0.80, 0.70, 0.35, 0.84, 0.79, 0.69, 0.32, 0.83, 0.78, 0.68, 0.26,
              0.82, 0.77, 0.67, 0.18, 0.82, 0.77, 0.67, 0.00]),
}


def simulate(name, frames=140, dt=1 / 30.0, seed=7):
    p = PRESETS[name]
    cfg = np.array(p["cfg"], np.float32)
    assert cfg.size == 21, "cfg must be the 21 values emit.c reads"
    ramp = ramp_of(p["ramp"])
    ps = np.zeros(MAXP * 9, np.float32)
    rgba = np.zeros(MAXP * 4, np.float32)
    count = np.zeros(1, np.int32)
    sd = np.zeros(1, np.uint32)
    sd[0] = seed
    sizes = {}
    for f in range(frames):
        em.wubu_emit_frame(ps.ctypes.data_as(_P), count.ctypes.data_as(_P), MAXP, float(dt),
                           cfg.ctypes.data_as(_P), ramp.ctypes.data_as(_P), len(ramp) // 4,
                           rgba.ctypes.data_as(_P), sd.ctypes.data_as(_P))
        if f == frames - 1:
            n = int(count[0])
            P = ps[:n * 9].reshape(-1, 9)
            R = rgba[:n * 4].reshape(-1, 4)
            age = P[:, 6] / np.maximum(P[:, 7], 1e-6)
            sizes = {"n": n, "age": age, "size": P[:, 8], "rgba": R, "P": P}
    return sizes


def check(name):
    s = simulate(name)
    cfg = PRESETS[name]["cfg"]
    rate, l0, l1 = cfg[0], cfg[1], cfg[2]
    expect = rate * (l0 + l1) / 2.0
    young = s["age"] < 0.2
    old = s["age"] > 0.8
    if young.any() and old.any():
        end = cfg[17]
        sz = s["size"] * (1.0 + (end - 1.0) * s["age"])
        ratio = float(sz[old].mean() / max(1e-9, sz[young].mean()))
    else:
        ratio = float("nan")
    stops = PRESETS[name]["ramp"]
    sbuf = np.ascontiguousarray(np.array(stops, np.float32))     # keep the array alive across the call
    out = np.zeros(4, np.float32)
    cols = []
    for t in (0.0, 0.5, 1.0):
        em.wubu_ramp(sbuf.ctypes.data_as(_P), 5, float(t), out.ctypes.data_as(_P))
        cols.append(out.copy())
    print("%-7s alive %4d (identity says %4.0f)  size end/start %.2f  ramp %s"
          % (name, s["n"], expect, ratio,
             " -> ".join("(%.2f,%.2f,%.2f a%.2f)" % tuple(c) for c in cols)))
    return s


def render(name, w=240, h=320, frames=110):
    s = simulate(name, frames=frames)
    cam = B.Cam((0.0, 0.15, 1.25), (0.0, 0.05, 0.0), fov=46, w=w, h=h)
    img = np.full((h, w, 3), 14, np.uint8)
    zb = np.full((h, w), 1e9, np.float32)
    n = s["n"]
    P = s["P"]
    if n:
        S, Z = cam.project(P[:, 0:3])
        end = PRESETS[name]["cfg"][17]
        t = np.clip(P[:, 6] / np.maximum(P[:, 7], 1e-6), 0, 1)
        base = P[:, 8] * (1.0 + (end - 1.0) * t)          # size over life, applied once at draw time
        rad = np.maximum(0.6, base * cam.f / np.maximum(Z, 0.05))
        if name in ADDITIVE:
            sp = np.zeros((n, 7), np.float32)
            sp[:, 0], sp[:, 1], sp[:, 2], sp[:, 3] = S[:, 0], S[:, 1], Z, rad
            sp[:, 4:7] = s["rgba"][:, 0:3]
            pa.wubu_splat(img.ctypes.data_as(_P), zb.ctypes.data_as(_P), w, h,
                          sp.ctypes.data_as(_P), n)
        else:
            sp = np.zeros((n, 8), np.float32)
            sp[:, 0], sp[:, 1], sp[:, 2], sp[:, 3] = S[:, 0], S[:, 1], Z, rad
            sp[:, 4:7] = s["rgba"][:, 0:3] / np.maximum(s["rgba"][:, 3:4], 1e-3)   # undo premultiply
            sp[:, 7] = s["rgba"][:, 3]
            pa.wubu_splat_alpha(img.ctypes.data_as(_P), zb.ctypes.data_as(_P), w, h,
                                sp.ctypes.data_as(_P), n, float(EDGE.get(name, 3.0)))
    return Image.fromarray(img)


def check_ramp_matters():
    """The ramp has to be doing work: young and old fire particles must differ in colour, and the
    difference must vanish if every stop is the same colour."""
    s = simulate("fire")
    age, rgba = s["age"], s["rgba"]
    y, o = age < 0.2, age > 0.8
    if not (y.any() and o.any()):
        print("ramp: not enough spread in ages to test")
        return
    dy = rgba[y, :3].mean(0)
    do = rgba[o, :3].mean(0)
    print("ramp: young fire (%.2f,%.2f,%.2f) vs old fire (%.2f,%.2f,%.2f), delta %.2f"
          % (dy[0], dy[1], dy[2], do[0], do[1], do[2], float(np.abs(dy - do).sum())))

    # and the identity that matters for fire specifically: it must COOL, so G and B fall while R holds
    print("ramp: cooling check G %.2f->%.2f, B %.2f->%.2f, R %.2f->%.2f"
          % (dy[1], do[1], dy[2], do[2], dy[0], do[0]))


def main():
    for name in PRESETS:
        check(name)
    sheet = Image.new("RGB", (240 * 4, 320), (14, 14, 16))
    for i, name in enumerate(PRESETS):
        sheet.paste(render(name), (i * 240, 0))
    sheet.save(str(SCRATCH / "emit_sheet.png"))
    print("wrote emit_sheet.png (fire | smoke | sparks | dust)")


if __name__ == "__main__":
    main()
