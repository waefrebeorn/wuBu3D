"""verify_model — every primitive is checked against its own defining equation.

A sphere is not "a sphere because it looks round": every vertex is at radius r. A torus is not "a
torus because it has a hole": every vertex satisfies ((sqrt(x^2+z^2)-R)^2 + y^2) = r^2. Those are the
assertions that catch a tube that tapers or a capsule whose cap is a flat disc.
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))

import ctypes
import math

import numpy as np

_P, _I, _F = ctypes.c_void_p, ctypes.c_int, ctypes.c_float
M = ctypes.CDLL(str(BOX / "libmodel3.so"))
for fn, at in (("wubu_mk_sphere", [_P, _I, _I, _F]),
               ("wubu_mk_capsule", [_P, _I, _I, _F, _F]),
               ("wubu_mk_cone", [_P, _I, _I, _F, _F, _F]),
               ("wubu_mk_torus", [_P, _I, _I, _F, _F]),
               ("wubu_mk_lathe", [_P, _P, _I, _I]),
               ("wubu_weld", [_P, _I, _F]),
               ("wubu_normals", [_P, _P, _I, _P])):
    getattr(M, fn).restype = ctypes.c_int
    getattr(M, fn).argtypes = at

res = []


def check(name, ok, detail=""):
    res.append((name, bool(ok)))
    print("%-44s %s  %s" % (name, "PASS" if ok else "FAIL", detail))


def p(a):
    return a.ctypes.data_as(_P)


def verts_of(buf, nq):
    return buf[:nq * 12].reshape(-1, 3)


def t_sphere():
    seg, rings, r = 16, 12, 0.75
    buf = np.zeros(seg * rings * 12, np.float32)
    n = M.wubu_mk_sphere(p(buf), seg, rings, r)
    v = verts_of(buf, n)
    rad = np.linalg.norm(v, axis=1)
    check("sphere: quad count = seg*rings", n == seg * rings, "%d" % n)
    check("sphere: every vertex on radius r", abs(float(rad.min()) - r) < 1e-4 and abs(float(rad.max()) - r) < 1e-4,
          "r %.4f..%.4f (want %.2f)" % (rad.min(), rad.max(), r))


def t_capsule():
    seg, rings, r, hh = 12, 6, 0.4, 0.9
    maxq = seg + 2 * seg * rings
    buf = np.zeros(maxq * 12, np.float32)
    n = M.wubu_mk_capsule(p(buf), seg, rings, r, hh)
    v = verts_of(buf, n)
    top = float(v[:, 1].max())
    bot = float(v[:, 1].min())
    lateral = np.hypot(v[:, 0], v[:, 2])
    check("capsule: total height = 2*(hh+r)", abs(top - (hh + r)) < 1e-4 and abs(bot + hh + r) < 1e-4,
          "%.3f .. %.3f (want %.2f)" % (bot, top, hh + r))
    check("capsule: body radius exact", abs(float(lateral.max()) - r) < 1e-4, "%.4f" % lateral.max())
    # the cap must be round: points near the top are closer to the axis than the body
    near_top = v[v[:, 1] > hh + 0.5 * r]
    check("capsule: cap is a hemisphere, not a disc",
          float(np.hypot(near_top[:, 0], near_top[:, 2]).max()) < r - 1e-4,
          "cap radius %.3f < body %.2f" % (float(np.hypot(near_top[:, 0], near_top[:, 2]).max()), r))


def t_cone():
    seg, stacks, rb, rt, hh = 14, 4, 0.6, 0.2, 1.0
    buf = np.zeros(seg * stacks * 12, np.float32)
    n = M.wubu_mk_cone(p(buf), seg, stacks, rb, rt, hh)
    v = verts_of(buf, n)
    rad = np.hypot(v[:, 0], v[:, 2])
    bottom = v[v[:, 1] < -hh + 1e-3]
    topm = v[v[:, 1] > hh - 1e-3]
    check("cone: bottom radius rb", abs(float(np.hypot(bottom[:, 0], bottom[:, 2]).max()) - rb) < 1e-3,
          "%.3f" % float(np.hypot(bottom[:, 0], bottom[:, 2]).max()))
    check("cone: top radius rt", abs(float(np.hypot(topm[:, 0], topm[:, 2]).max()) - rt) < 1e-3,
          "%.3f" % float(np.hypot(topm[:, 0], topm[:, 2]).max()))
    check("cone: tapers monotonically", bool(np.all(np.diff(rad.reshape(stacks, seg * 4).mean(1)) < 0.01)), "")


def t_torus():
    seg, ts, R, r = 16, 10, 0.9, 0.25
    buf = np.zeros(seg * ts * 12, np.float32)
    n = M.wubu_mk_torus(p(buf), seg, ts, R, r)
    v = verts_of(buf, n)
    rho = np.hypot(v[:, 0], v[:, 2])
    err = np.abs((rho - R) ** 2 + v[:, 1] ** 2 - r * r)
    check("torus: tube radius r everywhere", float(err.max()) < 1e-3, "max dev %.2e" % float(err.max()))
    check("torus: hole is real", float(rho.min()) > R - r - 1e-3, "min rho %.3f" % float(rho.min()))


def t_lathe():
    prof = np.array([0.0, 0.0, 0.35, 0.1, 0.25, 0.9, 0.4, 1.2], np.float32)   # a vase
    seg = 14
    buf = np.zeros((len(prof) // 2 - 1) * seg * 12, np.float32)
    n = M.wubu_mk_lathe(p(buf), p(prof), len(prof) // 2, seg)
    v = verts_of(buf, n)
    ys = sorted(set(np.round(v[:, 1], 3)))
    check("lathe: reproduces the profile heights", len(ys) == 4, "%d distinct heights %s" % (len(ys), ys))
    check("lathe: max radius comes from the profile",
          abs(float(np.hypot(v[:, 0], v[:, 2]).max()) - 0.4) < 1e-4,
          "%.3f" % float(np.hypot(v[:, 0], v[:, 2]).max()))


def t_ops():
    buf = np.zeros(4 * 12, np.float32)
    pts = [(0, 0, 0), (1e-6, 0, 0), (2, 0, 0), (2 + 1e-6, 0, 0)]
    for i, q in enumerate(pts):
        buf[i * 3:i * 3 + 3] = q
    merged = M.wubu_weld(p(buf), 4, 1e-4)
    v = buf[:12].reshape(-1, 3)
    check("weld: merges coincident vertices", merged == 2, "%d merged" % merged)
    check("weld: merged vertices share a position", np.allclose(v[0], v[1]) and np.allclose(v[2], v[3]), "")

    tri = np.array([[0, 0, 0], [1, 0, 0], [0, 1, 0]], np.float32)
    faces = np.array([0, 1, 2], np.int32)
    nrm = np.zeros(3, np.float32)
    M.wubu_normals(p(tri), p(faces), 1, p(nrm))
    check("normals: +z for a CCW triangle in xy", np.allclose(nrm, [0, 0, 1], atol=1e-6), str(np.round(nrm, 3).tolist()))


def main():
    for fn in (t_sphere, t_capsule, t_cone, t_torus, t_lathe, t_ops):
        try:
            fn()
        except Exception as e:
            check(fn.__name__, False, "raised %s" % e)
    ok = sum(1 for _n, o in res if o)
    print("\n%d/%d modelling checks passed" % (ok, len(res)))


if __name__ == "__main__":
    main()
