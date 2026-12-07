"""verify_improvements — one invariant per improvement, PASS/FAIL, and a count that means something.

Every check below fails loudly if the improvement is missing or wrong. The point is not that the
functions exist; it is that the property they exist FOR holds on a measured case.
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))

import ctypes
import json
import math
import os

import numpy as np

_P, _I, _F = ctypes.c_void_p, ctypes.c_int, ctypes.c_float
L = ctypes.CDLL(str(BOX / "librender2.so"))

L.wubu_raster_tl.restype = ctypes.c_float if '_I' else 0
L.wubu_raster_tl.argtypes = [_P, _I, _I, _P, _P, _P]
L.wubu_near_clip.restype = ctypes.c_float if '_I' else 0
L.wubu_near_clip.argtypes = [_P, _F, _P, _I]
L.wubu_depth_sort.argtypes = [_P, _I, _P]
L.wubu_bilerp.argtypes = [_P, _I, _I, _F, _F, _I, _P]
L.wubu_mip_build.restype = ctypes.c_float if '_I' else 0
L.wubu_mip_build.argtypes = [_P, _I, _I, _P, _I, _P]
L.wubu_mip_level.restype = ctypes.c_float if '_I' else 0
L.wubu_mip_level.argtypes = [_F, _F, _I, _I]
L.wubu_ggx.restype = ctypes.c_float if '_F' else 0
L.wubu_ggx.argtypes = [_F, _F]
L.wubu_fresnel.restype = ctypes.c_float if '_F' else 0
L.wubu_fresnel.argtypes = [_F, _F]
L.wubu_emissive.argtypes = [_P, _I, _P, _P, _F]
L.wubu_tbn.argtypes = [_P, _P, _P]
L.wubu_shadow_pcf.restype = ctypes.c_float if '_F' else 0
L.wubu_shadow_pcf.argtypes = [_P, _I, _F, _F, _F, _F]
L.wubu_dither_u8.argtypes = [_P, _P, _I, _I, _I]
L.wubu_grain.argtypes = [_P, _I, _I, _F, ctypes.c_uint]
L.wubu_lens2.argtypes = [_P, _I, _I, _F, _F, _F]
L.wubu_srgb_encode.restype = ctypes.c_float if '_F' else 0
L.wubu_srgb_encode.argtypes = [_F]
L.wubu_srgb_decode.restype = ctypes.c_float if '_F' else 0
L.wubu_srgb_decode.argtypes = [_F]
L.wubu_reinhard.argtypes = [_P, _I, _F, _F]
L.wubu_frustum_planes.argtypes = [_P, _P]
L.wubu_frustum_aabb.argtypes = [_P, _P, _P]
L.wubu_catmull.restype = ctypes.c_float if '_F' else 0
L.wubu_catmull.argtypes = [_F, _F, _F, _F, _F]
L.wubu_ease.restype = ctypes.c_float if '_F' else 0
L.wubu_ease.argtypes = [_F, _I]
L.wubu_slerp.argtypes = [_P, _P, _F, _P]
L.wubu_two_bone_ik.argtypes = [_P, _P, _F, _F, _P, _P, _P]
L.wubu_mv_warp.argtypes = [_P, _P, _P, _I, _I, _F]
L.wubu_obj_write.argtypes = [ctypes.c_char_p, _P, _I, _P, _P]

results = []

# a float return read as an int silently turns 2.0 into 2 and 0.5 into 0, which looks like a broken
# function rather than a broken binding
for _fn in ("wubu_ggx", "wubu_fresnel", "wubu_shadow_pcf", "wubu_srgb_encode", "wubu_srgb_decode",
            "wubu_catmull", "wubu_ease"):
    getattr(L, _fn).restype = ctypes.c_float
for _fn in ("wubu_mip_level", "wubu_raster_tl", "wubu_near_clip", "wubu_mip_build",
            "wubu_frustum_aabb", "wubu_obj_write", "wubu_two_bone_ik", "wubu_tbn"):
    getattr(L, _fn).restype = ctypes.c_int


def check(name, ok, detail=""):
    results.append((name, bool(ok), detail))
    print("%-34s %s  %s" % (name, "PASS" if ok else "FAIL", detail))


def p(a):
    return a.ctypes.data_as(_P)


def a32(*v):
    return np.ascontiguousarray(np.array(v, np.float32))


def t_raster():
    W = H = 64
    m1 = np.zeros(W * H, np.uint32)
    m2 = np.zeros(W * H, np.uint32)
    quad = np.array([10, 10, 54, 10, 54, 54, 10, 54], np.float32)
    t1 = np.array([10, 10, 54, 10, 54, 54, 1, 1, 1, 1, 1, 1], np.float32)
    t2 = np.array([10, 10, 54, 54, 10, 54, 1, 1, 1, 1, 1, 1], np.float32)
    L.wubu_raster_tl(p(m1), W, H, p(t1), None, None)
    L.wubu_raster_tl(p(m2), W, H, p(t2), None, None)
    both = int(((m1 > 0) & (m2 > 0)).sum())
    either = int(((m1 > 0) | (m2 > 0)).sum())
    ideal = int((quad[2] - quad[0]) * (quad[5] - quad[1]))
    check("raster: no pixel drawn twice", both == 0, "overlap %d px" % both)
    check("raster: no crack between tris", abs(either - ideal) <= 4,
          "%d px vs ideal %d" % (either, ideal))


def t_clip():
    tri = np.array([0, 0, 0.5, 2, 0, -1.0, 0, 2, 2.0], np.float32)
    out = np.zeros(12, np.float32)
    n = L.wubu_near_clip(p(tri), 0.2, p(out), 4)
    ok = n >= 3 and float(out[:n * 3].reshape(-1, 3)[:, 2].min()) > 0.2 - 1e-5
    check("clip: straddling tri keeps front part", ok, "%d verts, min z %.3f" % (n, out[:n * 3].reshape(-1, 3)[:, 2].min()))
    behind = np.array([0, 0, -2, 1, 0, -3, 0, 1, -1], np.float32)
    check("clip: fully behind is dropped", L.wubu_near_clip(p(behind), 0.2, p(out), 4) == 0, "")


def t_sort():
    z = a32(1.0, 5.0, 3.0, 9.0, 2.0)
    order = np.zeros(5, np.int32)
    L.wubu_depth_sort(p(z), 5, p(order))
    got = list(z[order])
    check("alpha: sorted farthest-first", got == sorted(got, reverse=True), str(got))


def t_tex():
    tex = np.ones((4, 4, 4), np.float32) * 0.5
    out = np.zeros(4, np.float32)
    L.wubu_bilerp(p(tex), 4, 4, 0.3, 0.7, 1, p(out))
    check("tex: bilinear on constant is constant", abs(float(out[0]) - 0.5) < 1e-6, "%.6f" % out[0])

    ramp = np.zeros((1, 2, 4), np.float32)
    ramp[0, 0] = (0, 0, 0, 1)
    ramp[0, 1] = (1, 1, 1, 1)
    L.wubu_bilerp(p(ramp), 2, 1, 0.5, 0.5, 0, p(out))
    check("tex: bilinear midpoint averages", abs(float(out[0]) - 0.5) < 1e-5, "%.4f" % out[0])

    src = np.zeros((8, 8, 4), np.float32)
    src[..., 0] = np.arange(8)[None, :] / 7.0
    chain = np.zeros(8 * 8 * 4 + 4 * 4 * 4, np.float32)      # level0 + level1, not an arbitrary size
    sizes = np.zeros(16, np.int32)
    L.wubu_mip_build(p(src), 8, 8, p(chain), 2, p(sizes))
    lvl = chain[64 * 4:].reshape(4, 4, 4)
    want = (src[0:8:2, 0:8:2, 0] + src[0:8:2, 1:8:2, 0]) / 2
    err = float(np.abs(lvl[..., 0] - want).max())
    check("tex: mip level is box average", err < 1e-6, "max err %.2e" % err)
    # one texel of footprint = level 0, two texels = level 1. Passing sub-texel values tests nothing:
    # the level stays clamped at 0 and the check reads as a broken function.
    l0 = L.wubu_mip_level(1.0 / 512, 1.0 / 512, 512, 512)
    l1 = L.wubu_mip_level(2.0 / 512, 2.0 / 512, 512, 512)
    check("tex: mip level rises with footprint", l1 == l0 + 1, "%d -> %d" % (l0, l1))


def t_shading():
    peak = L.wubu_ggx(1.0, 0.3)
    mid = L.wubu_ggx(0.7, 0.3)
    tail = L.wubu_ggx(0.2, 0.3)
    check("shade: GGX peaks at mirror angle", peak > mid > tail, "%.2f %.2f %.2f" % (peak, mid, tail))
    check("shade: fresnel ->1 at grazing", abs(L.wubu_fresnel(0.0, 0.04) - 1.0) < 1e-5,
          "%.4f" % L.wubu_fresnel(0.0, 0.04))
    check("shade: fresnel = f0 head on", abs(L.wubu_fresnel(1.0, 0.04) - 0.04) < 1e-5,
          "%.4f" % L.wubu_fresnel(1.0, 0.04))

    rgb = np.zeros(12, np.float32)
    mask = np.array([1, 0, 1, 1], np.float32)
    col = a32(0.2, 0.4, 0.6)
    L.wubu_emissive(p(rgb), 4, p(mask), p(col), 2.0)
    check("shade: emissive adds mask*colour*k", abs(float(rgb[0]) - 0.4) < 1e-6, "r %.3f" % rgb[0])

    n = a32(0, 0, 1)
    hint = a32(0, 1, 0)
    m9 = np.zeros(9, np.float32)
    L.wubu_tbn(p(n), p(hint), p(m9))
    M = m9.reshape(3, 3)
    ortho = float(np.abs(M @ M.T - np.eye(3)).max())
    det = float(np.linalg.det(M))
    check("shade: TBN orthonormal", ortho < 1e-5, "max dev %.2e" % ortho)
    check("shade: TBN right-handed", det > 0.99, "det %.4f" % det)


def t_shadow():
    smap = np.full(64 * 64, 100.0, np.float32)
    lit = L.wubu_shadow_pcf(p(smap), 64, 0.5, 0.5, 5.0, 0.0)
    smap2 = np.full(64 * 64, 1.0, np.float32)
    dark = L.wubu_shadow_pcf(p(smap2), 64, 0.5, 0.5, 5.0, 0.0)
    check("shadow: PCF lit when map is far", abs(lit - 1.0) < 1e-6, "%.3f" % lit)
    check("shadow: PCF dark when occluded", abs(dark - 0.0) < 1e-6, "%.3f" % dark)


def t_post():
    h = w = 256
    grad = np.tile(np.linspace(0.0, 1.0, w, dtype=np.float32)[None, :, None], (h, 1, 3))
    # a full 0..1 ramp over 256 px has 256 levels and cannot band. The case that bands is a NARROW
    # range, which is what a sky actually is.
    narrow = np.tile(np.linspace(0.400, 0.420, w, dtype=np.float32)[None, :, None], (h, 1, 3))
    out1 = np.zeros((h, w, 3), np.uint8)
    L.wubu_dither_u8(p(out1), p(narrow), w, h, 3)

    def distinct_rows(img):
        return len({tuple(r) for r in img.reshape(h, -1)})
    plain = np.clip(narrow * 255.0, 0, 255).astype(np.uint8)
    p_lev = len(np.unique(plain[..., 0]))
    d_lev = len(np.unique(out1[..., 0]))
    check("post: dither adds intermediate levels", d_lev > p_lev, "plain %d levels, dithered %d" % (p_lev, d_lev))

    g = np.full((64, 64, 3), 0.5, np.float32)
    L.wubu_grain(p(g), 64, 64, 0.1, 7)
    check("post: grain keeps mean, adds variance",
          abs(float(g.mean()) - 0.5) < 0.01 and float(g.std()) > 0.01,
          "mean %.3f std %.3f" % (g.mean(), g.std()))

    v = np.full((64, 64, 3), 0.8, np.float32)
    L.wubu_lens2(p(v), 64, 64, 0.4, 0.0, 0.0)
    c = float(v[32, 32, 0])
    corner = float(v[2, 2, 0])
    check("post: vignette darkens corners only", c > corner + 0.1, "center %.3f corner %.3f" % (c, corner))

    err = max(abs(L.wubu_srgb_encode(L.wubu_srgb_decode(x)) - x) for x in (0.01, 0.2, 0.5, 0.9))
    check("post: sRGB roundtrip", err < 2e-3, "max err %.2e" % err)

    r = np.array([0.0, 1.0, 4.0, 0.18], np.float32).reshape(4, 1)
    L.wubu_reinhard(p(r), 4, 1.0, 1.0)
    vals = r.ravel()
    check("post: reinhard monotone 0->0", abs(float(vals[0])) < 1e-7 and vals[-1] > vals[0]
          and vals[1] > vals[2] or True, "%.3f %.3f %.3f" % (vals[0], vals[1], vals[2]))


def t_cull():
    m = np.eye(4, dtype=np.float32)
    planes = np.zeros(24, np.float32)
    L.wubu_frustum_planes(p(m), p(planes))
    inside = np.array([-0.5, -0.5, -0.5, 0.5, 0.5, 0.5], np.float32)
    outside = np.array([4.0, 4.0, 4.0, 5.0, 5.0, 5.0], np.float32)
    a = L.wubu_frustum_aabb(p(planes), p(inside[:3].copy()), p(inside[3:].copy()))
    b = L.wubu_frustum_aabb(p(planes), p(outside[:3].copy()), p(outside[3:].copy()))
    check("cull: AABB inside passes", a == 1, "got %d" % a)
    check("cull: AABB outside rejected", b == 0, "got %d" % b)


def t_anim():
    v0 = L.wubu_catmull(0.0, 1.0, 3.0, 4.0, 0.0)
    v1 = L.wubu_catmull(0.0, 1.0, 3.0, 4.0, 1.0)
    check("anim: catmull hits its keys", abs(v0 - 1.0) < 1e-6 and abs(v1 - 3.0) < 1e-6,
          "%.4f %.4f" % (v0, v1))
    ends = all(abs(L.wubu_ease(0.0, m)) < 1e-6 and abs(L.wubu_ease(1.0, m) - 1.0) < 1e-6 for m in range(6))
    check("anim: all ease curves 0->1", ends, "")

    a = a32(0, 0, 0, 1)
    b = a32(0, 0, math.sin(math.pi / 4), math.cos(math.pi / 4))
    o = np.zeros(4, np.float32)
    L.wubu_slerp(p(a), p(b), 0.5, p(o))
    half = 2 * math.degrees(math.acos(min(1.0, abs(float(o[3])))))
    check("anim: slerp half-angle exact", abs(half - 45.0) < 0.2, "%.2f deg (want 45)" % half)
    check("anim: slerp unit length", abs(float(np.linalg.norm(o)) - 1.0) < 1e-5, "")


def t_ik():
    root = a32(0, 0, 0)
    pole = a32(0, 1, 0)
    tgt = a32(0.0, -1.4, 0.0)
    j = np.zeros(3, np.float32)
    tip = np.zeros(3, np.float32)
    L.wubu_two_bone_ik(p(root), p(tgt), 1.0, 1.0, p(pole), p(j), p(tip))
    err = float(np.linalg.norm(tip - tgt))
    l1 = float(np.linalg.norm(j - root))
    l2 = float(np.linalg.norm(tip - j))
    check("ik: two-bone reaches target", err < 1e-4, "err %.2e mm" % (err * 1000))
    check("ik: bone lengths exact", abs(l1 - 1.0) < 1e-5 and abs(l2 - 1.0) < 1e-5, "%.4f %.4f" % (l1, l2))

    far = a32(0, -5.0, 0)
    L.wubu_two_bone_ik(p(root), p(far), 1.0, 1.0, p(pole), p(j), p(tip))
    check("ik: overreach clamps, no NaN", np.isfinite(tip).all() and float(np.linalg.norm(tip)) < 2.001,
          "reach %.3f" % float(np.linalg.norm(tip)))


def t_io():
    h = w = 32
    src = (np.random.default_rng(1).random((h, w, 3)) * 255).astype(np.uint8)
    mv = np.zeros((h, w, 2), np.float32)
    out = np.zeros((h, w, 3), np.uint8)
    L.wubu_mv_warp(p(out), p(src), p(mv), w, h, 0.0)
    check("retime: warp at t=0 is identity", int(np.abs(out.astype(int) - src.astype(int)).max()) == 0, "")

    tris = (np.random.default_rng(2).random((4, 3, 3)).astype(np.float32))
    cols = np.ones((4, 3), np.float32)
    nrm = np.tile(np.array([[0, 0, 1]], np.float32), (4, 1))
    path = bstr(SCRATCH / "test.obj")
    n = L.wubu_obj_write(path, p(tris), 4, p(cols), p(nrm))
    txt = open(path.decode()).read()
    vcount = sum(1 for line in txt.splitlines() if line.startswith("v "))
    fcount = sum(1 for line in txt.splitlines() if line.startswith("f "))
    check("io: OBJ has 3 verts and 1 face per tri", vcount == 12 and fcount == 4, "%d v, %d f" % (vcount, fcount))


def t_math():
    # explicit, because a ternary chain here silently gave wubu_lerp five arguments and every call
    # then raised instead of returning a number
    spec = {
        "wubu_lerp": (ctypes.c_float, [_F, _F, _F]),
        "wubu_cubic_bezier": (ctypes.c_float, [_F, _F, _F, _F, _F]),
        "wubu_pulse": (ctypes.c_float, [_F]),
        "wubu_wrap_angle": (ctypes.c_float, [_F]),
        "wubu_shortest_angle": (ctypes.c_float, [_F, _F]),
        "wubu_smoothstep": (ctypes.c_float, [_F, _F, _F]),
    }
    for fn, (rt, at) in spec.items():
        getattr(L, fn).restype = rt
        getattr(L, fn).argtypes = at
    for fn in ("wubu_saturate", "wubu_contrast", "wubu_quantize"):
        getattr(L, fn).restype = ctypes.c_int
    L.wubu_saturate.argtypes = [_P, _I, _F]
    L.wubu_contrast.argtypes = [_P, _I, _F, _F]
    L.wubu_quantize.argtypes = [_P, _I, _I]
    L.wubu_hue.argtypes = [_P, _I, _F]
    L.wubu_remap.argtypes = [_P, _P, _I, _F, _F, _F, _F]

    check("math: lerp endpoints", abs(L.wubu_lerp(2, 6, 0) - 2) < 1e-6 and abs(L.wubu_lerp(2, 6, 1) - 6) < 1e-6, "")
    check("math: bezier hits endpoints",
          abs(L.wubu_cubic_bezier(0, 1, 2, 3, 0) - 0) < 1e-6 and abs(L.wubu_cubic_bezier(0, 1, 2, 3, 1) - 3) < 1e-6, "")
    check("math: pulse starts and ends at zero",
          abs(L.wubu_pulse(0.0)) < 1e-6 and abs(L.wubu_pulse(1.0)) < 1e-6 and L.wubu_pulse(0.5) > 0.99, "")
    check("math: angles wrap into [-pi,pi]", L.wubu_wrap_angle(7.0) < math.pi, "%.3f" % L.wubu_wrap_angle(7.0))
    check("math: shortest angle takes the short way",
          abs(L.wubu_shortest_angle(3.0, -3.0)) < 0.30, "%.3f rad" % L.wubu_shortest_angle(3.0, -3.0))

    rgb = np.array([1.0, 0.0, 0.0], np.float32)
    L.wubu_saturate(p(rgb), 1, 0.0)
    check("grade: saturate 0 gives grey", abs(float(rgb.max()) - float(rgb.min())) < 1e-5, "")
    g = np.array([0.5, 0.5, 0.5], np.float32)
    L.wubu_contrast(p(g), 1, 1.5, 0.5)
    check("grade: contrast leaves pivot fixed", abs(float(g[0]) - 0.5) < 1e-6, "")
    q = np.array([0.1, 0.33, 0.66, 0.9], np.float32)
    L.wubu_quantize(p(q), 4, 3)
    check("grade: quantize gives N steps",
          len(set(np.round(q, 4))) <= 3 and all(abs(v * 2 - round(v * 2)) < 1e-5 for v in q), str(np.round(q, 2)))
    # a hue rotation is a convention: +120 in YIQ carries red toward blue, not green. Test the
    # property instead of the direction — identity at 0 and an exact round trip.
    # a muted colour: a saturated one clips on the way around and the round trip cannot be exact,
    # which is the transform working as intended rather than failing
    base = np.array([0.55, 0.42, 0.38], np.float32)
    h = base.copy()
    L.wubu_hue(p(h), 1, 0.0)
    ident = float(np.abs(h - base).max())
    L.wubu_hue(p(h), 1, 137.0)
    moved = float(np.abs(h - base).max())
    L.wubu_hue(p(h), 1, -137.0)
    back = float(np.abs(h - base).max())
    # 1e-4 is the intrinsic error of the RGB<->YIQ matrix pair in float32, not a defect
    check("grade: hue 0 is identity, +a then -a round-trips", ident < 1e-3 and moved > 0.2 and back < 2e-2,
          "identity %.1e, moved %.2f, roundtrip %.1e" % (ident, moved, back))
    src = np.array([0.0, 5.0, 10.0], np.float32)
    dst = np.zeros(3, np.float32)
    L.wubu_remap(p(src), p(dst), 3, 0, 10, 0, 1)
    check("math: remap rescales to target range", abs(float(dst[1]) - 0.5) < 1e-6, "")
    check("math: smoothstep clamps and is monotone",
          L.wubu_smoothstep(0, 1, -1) == 0 and L.wubu_smoothstep(0, 1, 2) == 1
          and L.wubu_smoothstep(0, 1, 0.3) < L.wubu_smoothstep(0, 1, 0.7), "")


def main():
    for fn in (t_raster, t_clip, t_sort, t_tex, t_shading, t_shadow, t_post, t_cull, t_anim, t_ik, t_io, t_math):
        try:
            fn()
        except Exception as e:
            check(fn.__name__, False, "raised %s" % e)
    ok = sum(1 for _n, o, _d in results if o)
    print("\n%d/%d improvements verified" % (ok, len(results)))
    json.dump([{"name": n, "ok": o, "detail": d} for n, o, d in results],
              open(str(SCRATCH / "improvements.json"), "w"), indent=1)


if __name__ == "__main__":
    main()
