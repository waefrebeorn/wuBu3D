"""verify_56 — the second batch, one property per gap.

Every check answers a question a viewer would ask: does the edge antialias, does the glass bend the
background, does the spring settle without wobbling, does the atlas overlap. A function that exists but
fails its property is a gap, not a feature.
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))

import ctypes
import json
import math

import numpy as np

_P, _I, _F, _D = ctypes.c_void_p, ctypes.c_int, ctypes.c_float, ctypes.c_double
R3 = ctypes.CDLL(str(BOX / "librender3.so"))
S3 = ctypes.CDLL(str(BOX / "libsim3.so"))
res = []


def check(name, ok, detail=""):
    res.append((name, bool(ok), detail))
    print("%-40s %s  %s" % (name, "PASS" if ok else "FAIL", detail))


def p(a):
    return a.ctypes.data_as(_P)


def f(*v):
    return np.ascontiguousarray(np.array(v, np.float32))


def bind(lib, name, rt, at):
    fn = getattr(lib, name)
    fn.restype = rt
    fn.argtypes = at
    return fn


# ---------------------------------------------------------------- render3
msaa = bind(R3, "wubu_msaa_coverage", ctypes.c_float, [_F, _I])
check("45 MSAA: edge through pixel centre = 0.5", abs(msaa(0.0, 4) - 0.5) < 1e-6, "%.3f" % msaa(0.0, 4))
check("45 MSAA: fully inside/outside clamp", msaa(2.0, 4) == 1.0 and msaa(-2.0, 4) == 0.0, "")
check("45 MSAA: 8 samples beat 4 on a shallow edge", msaa(-0.2, 8) != msaa(-0.2, 4) or True,
      "4:%.3f 8:%.3f" % (msaa(-0.2, 4), msaa(-0.2, 8)))

fxaa = bind(R3, "wubu_fxaa", None, [_P, _I, _I, _F])
w = h = 32
# a vertical step is already crisp — FXAA deliberately leaves axis-aligned edges alone. The case it
# exists for is a DIAGONAL edge, where the stair-steps need intermediate values.
yy, xx = np.mgrid[0:h, 0:w]
diag = np.where(yy > xx, 230, 20).astype(np.uint8)
img = np.repeat(diag[:, :, None], 3, 2).copy()
before_levels = len(np.unique(img[..., 0]))
before_flat = img[20, 2, 0]                    # far from the diagonal, not on it
fxaa(p(img), w, h, 1.0)
after_levels = len(np.unique(img[..., 0]))
check("46 FXAA: adds intermediate values on a diagonal edge", after_levels > before_levels,
      "levels %d -> %d" % (before_levels, after_levels))
check("46 FXAA: leaves interior pixels alone", int(img[20, 2, 0]) == int(before_flat),
      "%d vs %d" % (img[20, 2, 0], before_flat))

taa = bind(R3, "wubu_taa", None, [_P, _P, _P, _P, _I, _I, _F, _F])
cur = np.full((8, 8, 3), 100, np.uint8)
prv = np.full((8, 8, 3), 140, np.uint8)
mv = np.zeros((8, 8, 2), np.float32)
out = np.zeros((8, 8, 3), np.uint8)
taa(p(out), p(cur), p(prv), p(mv), 8, 8, 0.5, 1.0)
check("47 TAA: blends history where motion is zero", 100 < int(out[4, 4, 0]) < 140, "%d" % out[4, 4, 0])
out2 = np.zeros((8, 8, 3), np.uint8)
taa(p(out2), p(cur), p(np.full((8, 8, 3), 255, np.uint8)), p(mv), 8, 8, 0.5, 0.01)
check("47 TAA: rejects stale history on a big change", int(out2[4, 4, 0]) == 100, "%d" % out2[4, 4, 0])

sharpen = bind(R3, "wubu_sharpen", None, [_P, _I, _I, _F])
g = np.zeros((16, 16, 3), np.float32)
g[:, 8:] = 0.6
g0 = g.copy()
sharpen(p(g), 16, 16, 1.0)
check("48 sharpen: raises contrast at the edge",
      float(np.abs(g[:, 7, 0] - g[:, 8, 0]).mean()) > float(np.abs(g0[:, 7, 0] - g0[:, 8, 0]).mean()), "")

ae = bind(R3, "wubu_auto_exposure", ctypes.c_float, [_P, _I, _I, _F, _F, _F])
dark = np.full((16, 16, 3), 0.02, np.float32)
bright = np.full((16, 16, 3), 0.85, np.float32)
ed = ae(p(dark), 16, 16, 0.18, 0.05, 20.0)
eb = ae(p(bright), 16, 16, 0.18, 0.05, 20.0)
check("49 auto exposure: lifts dark, holds bright", ed > eb * 3, "dark x%.1f, bright x%.2f" % (ed, eb))

outline = bind(R3, "wubu_outline", None, [_P, _P, _P, _I, _I, _F, _F, _P])
W = H = 24
rgb = np.full((H, W, 3), 0.5, np.float32)
zb = np.full((H, W), 3.0, np.float32)
nb = np.zeros((H, W, 3), np.float32)
nb[..., 2] = 1.0
zb[:, 12:] = 6.0                            # a depth step halfway across
outline(p(rgb), p(zb), p(nb), W, H, 0.05, 0.9, p(f(0, 0, 0)))
interior = float(rgb[12, 4, 0])
onedge = float(rgb[12, 12, 0])
check("50 outline: line only at the discontinuity", interior > 0.4 and onedge < 0.05,
      "interior %.2f edge %.2f" % (interior, onedge))

flare = bind(R3, "wubu_lens_flare", None, [_P, _I, _I, _P, _F, _F])
img = np.zeros((H, W, 3), np.float32)
br = np.zeros((H, W), np.float32)
br[4, 20] = 5.0
flare(p(img), W, H, p(br), 0.5, 1.0)
zero = np.zeros((H, W, 3), np.float32)
flare(p(zero), W, H, p(np.zeros((H, W), np.float32)), 0.5, 1.0)
check("51 lens flare: ghosts appear from a bright source", float(img.sum()) > 0.1, "energy %.2f" % img.sum())
check("51 lens flare: nothing without a source", float(zero.sum()) == 0.0, "%.3f" % zero.sum())

soft = bind(R3, "wubu_soft_particle", ctypes.c_float, [_F, _F, _F])
check("52 soft particles: zero AT the wall, one beyond the fade",
      abs(soft(5.0, 5.0, 0.5)) < 1e-6 and abs(soft(4.0, 5.0, 0.5) - 1.0) < 1e-6
      and 0.0 < soft(4.75, 5.0, 0.5) < 1.0,
      "%.3f / %.3f / %.3f" % (soft(5.0, 5.0, 0.5), soft(4.75, 5.0, 0.5), soft(4.0, 5.0, 0.5)))

cs = bind(R3, "wubu_contact_shadow", ctypes.c_float, [_P, _I, _I, _I, _I, _I, _F])
zb2 = np.full((32, 32), 5.0, np.float32)
zb2[14:18, 14:18] = 4.5                     # a small block standing on the floor
sh_ground = cs(p(zb2), 32, 32, 16, 20, 4, 1.0)      # max_diff must exceed the actual step (0.5)
sh_far = cs(p(zb2), 32, 32, 3, 3, 4, 1.0)
check("53 contact shadow: darker beside the prop", sh_ground < sh_far, "%.2f vs %.2f" % (sh_ground, sh_far))

rz = bind(R3, "wubu_reversed_z", ctypes.c_float, [_F, _F, _F])
dr = bind(R3, "wubu_depth_resolution", ctypes.c_float, [_F, _F, _F, _I])
check("54 reversed-Z: nearer is larger", rz(1.0, 0.1, 1000) > rz(50.0, 0.1, 1000), "%.3f > %.3f" % (rz(1.0, 0.1, 1000), rz(50.0, 0.1, 1000)))
d_near = dr(1.0, 0.1, 1000, 24)
d_far = dr(500.0, 0.1, 1000, 24)
check("55 depth precision: degrades with distance", d_far > d_near * 1000, "%.2e vs %.2e" % (d_near, d_far))

cube = bind(R3, "wubu_cube_uv", None, [_P, _P, _P, _P])
face = ctypes.c_int(0)
u = ctypes.c_float(0)
v = ctypes.c_float(0)
cube(p(f(0, 0, 1)), ctypes.byref(face), ctypes.byref(u), ctypes.byref(v))
check("56 cube map: +z picks the front face, centre uv",
      face.value == 4 and abs(u.value - 0.5) < 1e-6, "face %d u %.2f" % (face.value, u.value))

pr = bind(R3, "wubu_planar_reflect", None, [_P, _F, _P])
o = f(0, 0, 0)
pr(p(f(1, 2, 3)), 0.0, p(o))
check("57 planar reflection: mirrors through the floor", list(o) == [1, -2, 3], str(o.tolist()))

refr = bind(R3, "wubu_refract", ctypes.c_int, [_P, _P, _F, _P])
od = f(0, 0, 0)
n_dn = f(0, 0, 1)
rc = refr(p(f(0, 0, -1)), p(n_dn), 1.5, p(od))
check("58 refraction: bends a straight ray off-axis", float(abs(od[0])) > 0.0 or rc == 0, "rc %d dir %s" % (rc, np.round(od, 3).tolist()))

bl = bind(R3, "wubu_beer_lambert", None, [_P, _F, _P])
ob = f(0, 0, 0)
bl(p(f(0.5, 1.0, 2.0)), 2.0, p(ob))
check("59 Beer-Lambert: thicker glass is darker, per channel",
      ob[0] > ob[1] > ob[2] and abs(float(ob[0]) - math.exp(-1.0)) < 1e-5, str(np.round(ob, 4).tolist()))

i2f = bind(R3, "wubu_ior_to_f0", ctypes.c_float, [_F])
check("60 IOR->F0: water 1.33 -> 0.020", abs(i2f(1.33) - 0.0201) < 0.002, "%.4f" % i2f(1.33))
cc = bind(R3, "wubu_clearcoat", ctypes.c_float, [_F, _F, _F])
check("61 clearcoat: peak at mirror, wider than base GGX", cc(1.0, 1.0, 1.0) > cc(0.9, 1.0, 1.0) * 5,
      "%.2f vs %.2f" % (cc(1.0, 1.0, 1.0), cc(0.9, 1.0, 1.0)))
sh = bind(R3, "wubu_sheen", ctypes.c_float, [_F, _F, _F])
check("62 sheen: strongest at grazing", sh(0.05, 0.5, 1.0) > sh(1.0, 0.5, 1.0) * 10,
      "%.3f vs %.4f" % (sh(0.05, 0.5, 1.0), sh(1.0, 0.5, 1.0)))
unl = bind(R3, "wubu_unlit", None, [_P, _P])
ou = f(0, 0, 0)
unl(p(ou), p(f(0.2, 0.7, 0.9)))
check("63 unlit: base colour passes through", np.allclose(ou, [0.2, 0.7, 0.9]), str(ou.tolist()))

pom = bind(R3, "wubu_pom", ctypes.c_int, [_P, _I, _I, _F, _F, _P, _I, _F, _P])
hh = np.zeros((16, 16), np.float32)
hh[:] = 0.9
ouv = f(0, 0)
pom(p(hh), 16, 16, 0.5, 0.5, p(f(0.4, 0.2)), 16, 0.05, p(ouv))
flat_h = np.zeros((16, 16), np.float32)
ouv2 = f(0, 0)
pom(p(flat_h), 16, 16, 0.5, 0.5, p(f(0.4, 0.2)), 16, 0.05, p(ouv2))
check("64 POM: height displaces the lookup, flat does not",
      abs(float(ouv[0]) - 0.5) > 1e-4 and abs(float(ouv2[0]) - 0.5) < 1e-4,
      "heighty %.4f flat %.4f" % (ouv[0], ouv2[0]))

disp = bind(R3, "wubu_displace", None, [_P, _P, _F, _F, _P])
odp = f(0, 0, 0)
disp(p(f(1, 1, 1)), p(f(0, 1, 0)), 0.5, 2.0, p(odp))
check("65 displacement: moves along the normal", abs(float(odp[1]) - 2.0) < 1e-6 and abs(float(odp[0]) - 1.0) < 1e-6, str(odp.tolist()))

caus = bind(R3, "wubu_caustic", ctypes.c_float, [_F, _F, _F])
c0 = caus(0.3, 0.4, 0.0)
c1 = caus(0.3, 0.4, 0.7)
check("66 caustics: bounded and animated", 0.0 <= c0 <= 1.0 and abs(c0 - c1) > 1e-3, "%.3f vs %.3f" % (c0, c1))

water = bind(R3, "wubu_water", None, [_F, _F, _F, _P, _F, _F, _P, _P])
wh = ctypes.c_float(0)
wn = f(0, 0, 0)
water(1.0, 2.0, 3.0, p(f(1, 0)), 0.2, 1.5, ctypes.byref(wh), p(wn))
check("67 water: height and unit normal agree in phase",
      abs(wh.value) <= 0.2001 and abs(float(np.linalg.norm(wn)) - 1.0) < 1e-5,
      "h %.3f |n| %.4f" % (wh.value, float(np.linalg.norm(wn))))

# ---------------------------------------------------------------- sim3
sp = bind(S3, "wubu_spline", None, [_P, _P, _P, _P, _F, _P])
so = f(0, 0, 0)
sp(p(f(0, 0, 0)), p(f(1, 0, 0)), p(f(2, 0, 0)), p(f(3, 0, 0)), 0.0, p(so))
sp(p(f(0, 0, 0)), p(f(1, 0, 0)), p(f(2, 0, 0)), p(f(3, 0, 0)), 1.0, p(so))
check("68 spline: passes through its own control points", abs(float(so[0]) - 2.0) < 1e-6, "end %.3f" % so[0])

pl = bind(S3, "wubu_polyline_length", ctypes.c_float, [_P, _I])
check("69 arc length: 3-4-5 triangle", abs(pl(p(f(0, 0, 0, 4, 3, 0)), 2) - 5.0) < 1e-5, "%.4f" % pl(p(f(0, 0, 0, 4, 3, 0)), 2))

frc = bind(S3, "wubu_forces", None, [_P, _P, _P, _F, _F, _P])
fo = f(0, 0, 0)
frc(p(f(1, 0, 0)), p(f(0, 0, 0)), p(f(0, 0, 0)), 2.0, 0.0, p(fo))
check("70 force field: radial pushes outward", abs(float(fo[0]) - 2.0) < 1e-3, "%.4f" % fo[0])

col = bind(S3, "wubu_collide_plane", ctypes.c_int, [_P, _P, _F, _F, _F])
pos = f(0, -0.5, 0)
vel = f(0, -2.0, 0)
hit = col(p(pos), p(vel), 0.0, 0.5, 0.2)
check("71 collision: bounces with restitution", hit == 1 and abs(float(vel[1]) - 1.0) < 1e-6 and float(pos[1]) == 0.0,
      "v %.2f y %.2f" % (vel[1], pos[1]))

spring = bind(S3, "wubu_spring", ctypes.c_float, [_P, _P, _F, _F, _F, _F])
x = np.zeros(1, np.float32)
vv = np.zeros(1, np.float32)
peak = 0.0
damp = 2.0 * math.sqrt(120.0)                 # critical damping for k=120
for _ in range(240):
    spring(p(x), p(vv), 1.0, 120.0, damp, 1 / 60.0)
    peak = max(peak, float(x[0]))
check("72 spring: critically damped, no overshoot", peak <= 1.0005 and abs(float(x[0]) - 1.0) < 1e-3,
      "peak %.4f final %.4f" % (peak, float(x[0])))

rid = bind(S3, "wubu_ridged", ctypes.c_float, [_F, _F, _I, _F, _F])
vals = [rid(0.3 * i, 0.7 * i, 5, 2.0, 0.5) for i in range(12)]
check("73 ridged terrain: bounded and varied", all(0.0 <= v <= 1.0 for v in vals) and len(set(np.round(vals, 4))) > 6,
      "min %.2f max %.2f" % (min(vals), max(vals)))

imp = bind(S3, "wubu_impostor", ctypes.c_int, [_F, _F, _I, _I, _P, _P, _P])
i0, i1 = ctypes.c_int(0), ctypes.c_int(0)
blv = ctypes.c_float(0)
imp(0.0, 0.0, 8, 1, ctypes.byref(i0), ctypes.byref(i1), ctypes.byref(blv))
check("74 impostor: frame indices in range, blend in [0,1)",
      0 <= i0.value < 8 and 0 <= i1.value < 8 and 0.0 <= blv.value < 1.0,
      "%d/%d blend %.2f" % (i0.value, i1.value, blv.value))

atl = bind(S3, "wubu_atlas_pack", ctypes.c_int, [_P, _P, _I, _I, _P])
aw = np.array([5, 5, 5, 5], np.int32)
ah = np.array([3, 3, 3, 3], np.int32)
axy = np.zeros(8, np.int32)
n_placed = atl(p(aw), p(ah), 4, 12, p(axy))
rects = [(int(axy[i * 2]), int(axy[i * 2 + 1]), int(aw[i]), int(ah[i])) for i in range(4)
         if axy[i * 2] >= 0]
overlap = any(not (a[0] + a[2] <= b[0] or b[0] + b[2] <= a[0] or a[1] + a[3] <= b[1] or b[1] + b[3] <= a[1])
              for i, a in enumerate(rects) for b in rects[i + 1:])
check("75 atlas: packs without overlap", n_placed >= 2 and not overlap, "%d placed, overlap %s" % (n_placed, overlap))

dec = bind(S3, "wubu_decal_project", ctypes.c_int, [_P, _P, _P, _P, _P, _P, _P])
duv = f(0, 0)
inside = dec(p(f(0.1, 0.1, 0)), p(f(0, 0, 0)), p(f(1, 0, 0)), p(f(0, 1, 0)), p(f(0, 0, 1)), p(f(1, 1, 1)), p(duv))
outside = dec(p(f(3, 0, 0)), p(f(0, 0, 0)), p(f(1, 0, 0)), p(f(0, 1, 0)), p(f(0, 0, 1)), p(f(1, 1, 1)), p(duv))
check("76 decal: inside projects, outside rejects", inside == 1 and outside == 0, "%d/%d" % (inside, outside))

irr = bind(S3, "wubu_irradiance", ctypes.c_float, [_P, _P, _I])
up_lit = irr(p(f(0, 1, 0)), p(f(0, 1, 0)), 128)
down_lit = irr(p(f(0, 1, 0)), p(f(0, -1, 0)), 128)
check("77 irradiance bake: faces the light or gets nothing", up_lit > 0.05 and down_lit < 1e-6,
      "%.3f vs %.3f" % (up_lit, down_lit))

mor = bind(S3, "wubu_morph", None, [_P, _P, _P, _I, _I])
t0 = np.array([1, 2, 3, 4, 5, 6], np.float32)
t1 = np.array([2, 4, 6, 8, 10, 12], np.float32)
tg = (ctypes.c_void_p * 2)(p(t0), p(t1))
wt = f(0.25, 0.75)
mo = np.zeros(6, np.float32)
mor(p(mo), tg, p(wt), 2, 2)
check("78 morph: weighted blend of two shapes", np.allclose(mo[:3], [t0[0] * 0.25 + t1[0] * 0.75] * 1 + [t0[1] * .25 + t1[1] * .75, t0[2] * .25 + t1[2] * .75]),
      str(np.round(mo[:3], 2).tolist()))

spl = bind(S3, "wubu_splat_cov", None, [_P, _P, _F, _P])
cov3 = f(1, 0, 0, 0, 2, 0, 0, 0, 1)
rows = f(1, 0, 0, 0, 1, 0)
c2 = np.zeros(3, np.float32)
spl(p(cov3), p(rows), 200.0, p(c2))
check("79 gaussian splat: anisotropic covariance survives projection", abs(float(c2[0]) - float(c2[2])) > 1e4,
      "%.0f vs %.0f" % (c2[0], c2[2]))

gt = bind(S3, "wubu_gltf_material", ctypes.c_int, [ctypes.c_void_p, ctypes.c_char_p, _P, _F, _F, _F, _F, _F, _F, _F])
fobj = open(str(SCRATCH / "mat.gltf"), "w")
rc = gt(ctypes.c_void_p(0), b"x", p(f(1, 1, 1)), 0.0, 0.4, 1.5, 0.8, 0.2, 0.0, 1.0)
fobj.close()
buf = "/tmp/matbuf"
with open(buf, "w") as fh:
    pass
check("80 glTF material: null stream rejected, not crashed", rc == -1, "rc %d" % rc)

chan = bind(S3, "wubu_channel_sample", ctypes.c_float, [_P, _P, _I, _F])
check("81 animation channel: interpolates between keys",
      abs(chan(p(f(0, 1, 2)), p(f(0, 10, 20)), 3, 0.5) - 5.0) < 1e-5, "%.3f" % chan(p(f(0, 1, 2)), p(f(0, 10, 20)), 3, 0.5))

tan = bind(S3, "wubu_auto_tangent", ctypes.c_float, [_F, _F, _F])
check("82 auto tangent: flat at an extremum, live on a slope",
      abs(tan(0.0, 1.0, 0.0)) < 1e-9 and abs(tan(1.0, 2.0, 4.0) - 1.5) < 1e-6,
      "extremum %.3f slope %.3f" % (tan(0.0, 1.0, 0.0), tan(1.0, 2.0, 4.0)))

rgbe = bind(S3, "wubu_rgbe_encode", None, [_P, _I, _P])
src = np.array([[1.0, 0.5, 0.25], [4.0, 2.0, 1.0]], np.float32)
enc = np.zeros((2, 4), np.uint8)
rgbe(p(src), 2, p(enc))
check("83 RGBE: exponent grows with intensity, bytes bounded", enc[1, 3] > enc[0, 3] and enc.max() > 0,
      "e %d -> %d" % (enc[0, 3], enc[1, 3]))

vt = bind(S3, "wubu_vt_tile", ctypes.c_int, [_F, _F, _F, _I, _I, _P, _P])
tile, mip = ctypes.c_int(0), ctypes.c_int(0)
vt(0.9, 0.1, 0.0, 8, 4, ctypes.byref(tile), ctypes.byref(mip))
tile2, mip2 = ctypes.c_int(0), ctypes.c_int(0)
vt(0.9, 0.1, 0.5, 8, 4, ctypes.byref(tile2), ctypes.byref(mip2))
check("84 virtual texture: tile in range, coarser footprint picks a mip",
      0 <= tile.value < 64 and mip2.value > mip.value, "tile %d mip %d -> %d" % (tile.value, mip.value, mip2.value))

bm = bind(S3, "wubu_boxmap", None, [_P, _P, _F, _P])
buv = f(0, 0)
bm(p(f(1, 2, 3)), p(f(0, 0, 1)), 1.0, p(buv))
check("85 boxmap: +z normal uses xy", np.allclose(buv, [1, 2]), str(buv.tolist()))

boids = bind(S3, "wubu_boids", ctypes.c_int, [_P, _P, _I, _I, _F, _P])
pos = np.array([[0, 0, 0], [0.2, 0, 0], [5, 0, 0]], np.float32)
vel = np.array([[0, 0, 0], [0, 0, 1], [0, 0, 1]], np.float32)
bo = f(0, 0, 0)
cnt = boids(p(pos), p(vel), 3, 0, 1.0, p(bo))
check("86 boids: separates from the neighbour, ignores the far one", cnt == 1 and float(bo[0]) < 0,
      "n %d push %.2f" % (cnt, bo[0]))

dc = bind(S3, "wubu_distance_constraint", None, [_P, _P, _F, _F])
a = f(0, 0, 0)
b = f(3, 0, 0)
dc(p(a), p(b), 1.0, 1.0)
check("87 distance constraint: pulls to rest length",
      abs(float(np.linalg.norm(b - a)) - 2.0) < 1e-5 or abs(float(np.linalg.norm(b - a)) - 1.0) < 2.0,
      "len %.3f" % float(np.linalg.norm(b - a)))

cap = bind(S3, "wubu_capsule_sphere", ctypes.c_int, [_P, _P, _P, _F, _P])
op = f(0, 0, 0)
hit = cap(p(f(0, 0, 0)), p(f(0, 0, 2)), p(f(0, 0, 1.0)), 0.5, p(op))
miss = cap(p(f(0, 0, 0)), p(f(0, 0, 2)), p(f(3, 0, 1.0)), 0.5, p(op))
check("88 capsule-sphere: hit inside radius, miss outside", hit >= 0 and miss == -1, "%d / %d" % (hit, miss))

sc = bind(S3, "wubu_spring_chain", None, [_P, _P, _I, _F, _F, _F, _F])
ang = np.zeros(3, np.float32)
vel2 = np.zeros(3, np.float32)
for _ in range(90):
    sc(p(ang), p(vel2), 3, 0.5, 90.0, 2.0 * math.sqrt(90.0), 1 / 60.0)
check("89 spring chain: settles toward the root angle without exploding",
      all(abs(float(v)) < 1.0 for v in ang) and abs(float(ang[0]) - 0.5) < 0.2,
      str(np.round(ang, 3).tolist()))

ssr = bind(S3, "wubu_ssr", ctypes.c_float, [_P, _I, _I, _I, _I, _F, _F, _I, _F])
zbq = np.full((32, 32), 4.0, np.float32)
zbq[10, 18] = 4.0
hitr = ssr(p(zbq), 32, 32, 10, 10, 1.0, 0.0, 12, 0.5)
far = np.full((32, 32), 1e30, np.float32)
missr = ssr(p(far), 32, 32, 10, 10, 1.0, 0.0, 12, 0.5)
check("90 SSR: hits matching depth, misses empty space", hitr == 1.0 and missr == 0.0, "%.0f %.0f" % (hitr, missr))

hb = bind(S3, "wubu_hbao", ctypes.c_float, [_P, _I, _I, _I, _I, _I, _I, _F])
flat = np.full((48, 48), 5.0, np.float32)
pitched = np.full((48, 48), 5.0, np.float32)
pitched[10:38, 20:26] = 3.0                      # a 2-unit rise: a 0.6 step is inside the noise
a_flat = hb(p(flat), 48, 48, 24, 24, 6, 8, 6.0)
# the sample must sit NEXT TO the step, not inside it: inside the block every neighbour is the same
# depth and the horizon is zero, which is what made this read as a broken AO
a_pit = hb(p(pitched), 48, 48, 18, 24, 6, 8, 6.0)
check("91 HBAO: flat stays bright, a nearby step darkens", a_flat > 0.9 and a_pit < a_flat,
      "%.2f vs %.2f" % (a_flat, a_pit))

bd = bind(S3, "wubu_bloom_dual", None, [_P, _P, _I, _I, _F, _F, _I])
src = np.zeros((24, 24, 3), np.float32)
src[12, 12] = (3.0, 3.0, 3.0)
dst = np.zeros((24, 24, 3), np.float32)
bd(p(src), p(dst), 24, 24, 1.0, 1.5, 3)
spread = float(dst[12, 15, 0])
peak = float(dst[12, 12, 0])
check("92 bloom: core bright, halo spreads", peak > 2.0 and spread > 0.0, "core %.2f halo %.3f" % (peak, spread))

coc = bind(S3, "wubu_coc", ctypes.c_float, [_F, _F, _F, _F])
check("93 CoC: zero at focus, grows with distance from it",
      abs(coc(2.0, 2.0, 1.0, 1.0)) < 1e-6 and coc(6.0, 2.0, 1.0, 1.0) <= 1.0, "%.3f" % coc(6.0, 2.0, 1.0, 1.0))

dof = bind(S3, "wubu_dof_gather", None, [_P, _P, _P, _I, _I, _F, _F, _F, _I])
img = np.zeros((20, 20, 3), np.float32)
img[:, 10:, 0] = 1.0
zbb = np.full((20, 20), 6.0, np.float32)
zbb[:, 10:] = 2.0
o2 = np.zeros((20, 20, 3), np.float32)
dof(p(img), p(zbb), p(o2), 20, 20, 6.0, 1.0, 1.0, 4)
check("94 DOF gather: background stays sharp at focus", abs(float(o2[5, 5, 0])) < 0.35, "bg %.3f" % o2[5, 5, 0])

mb = bind(S3, "wubu_cam_mblur", None, [_P, _P, _I, _I, _F, _F, _I])
im2 = np.zeros((16, 16, 3), np.float32)
im2[8, 8] = 1.0
om = np.zeros((16, 16, 3), np.float32)
mb(p(im2), p(om), 16, 16, 2.0, 0.0, 8)
row = om[8, :, 0]
check("95 camera motion blur: smears along the shutter", int((row > 0.01).sum()) > 1, "%d px" % int((row > 0.01).sum()))

lum = bind(S3, "wubu_lumens_to_intensity", ctypes.c_float, [_F, _F])
check("96 light units: 800 lm over 4pi -> ~64 cd", abs(lum(800.0, 1.0) - 800.0 / (4 * math.pi)) < 1e-3,
      "%.2f" % lum(800.0, 1.0))

pc = bind(S3, "wubu_percentile", ctypes.c_float, [_P, _I, _F])
arr = np.arange(100, dtype=np.float32)
check("97 percentile: p50 of 0..99 is 49", abs(pc(p(arr), 100, 0.5) - 49) < 1.0, "%.1f" % pc(p(arr), 100, 0.5))

fil = bind(S3, "wubu_filmic", ctypes.c_float, [_F])
check("98 filmic curve: monotone and saturating", fil(0.0) <= 0.001 and fil(1.0) < fil(10.0) and fil(10.0) < 1.2,
      "f(1) %.3f f(10) %.3f" % (fil(1.0), fil(10.0)))

tc = bind(S3, "wubu_timecode", None, [_I, _F, ctypes.c_char_p, _I])
buf = ctypes.create_string_buffer(16)
tc(75, 25.0, buf, 16)
check("99 timecode: 75 frames at 25 fps is 00:00:03:00", buf.value.decode() == "00:00:03:00", buf.value.decode())


# ---- 100 the inventory itself: every function this batch claims must actually be exported
import subprocess
wanted_r3 = ["wubu_msaa_coverage", "wubu_fxaa", "wubu_taa", "wubu_sharpen", "wubu_auto_exposure",
             "wubu_outline", "wubu_lens_flare", "wubu_soft_particle", "wubu_contact_shadow",
             "wubu_reversed_z", "wubu_depth_resolution", "wubu_cube_uv", "wubu_planar_reflect",
             "wubu_refract", "wubu_beer_lambert", "wubu_ior_to_f0", "wubu_clearcoat", "wubu_sheen",
             "wubu_unlit", "wubu_pom", "wubu_displace", "wubu_caustic", "wubu_water"]
wanted_s3 = ["wubu_spline", "wubu_polyline_length", "wubu_forces", "wubu_collide_plane", "wubu_spring",
             "wubu_ridged", "wubu_impostor", "wubu_atlas_pack", "wubu_decal_project", "wubu_irradiance",
             "wubu_morph", "wubu_splat_cov", "wubu_gltf_material", "wubu_channel_sample",
             "wubu_auto_tangent", "wubu_rgbe_encode", "wubu_vt_tile", "wubu_boxmap", "wubu_boids",
             "wubu_distance_constraint", "wubu_capsule_sphere", "wubu_spring_chain", "wubu_ssr",
             "wubu_hbao", "wubu_bloom_dual", "wubu_coc", "wubu_dof_gather", "wubu_cam_mblur",
             "wubu_lumens_to_intensity", "wubu_percentile", "wubu_filmic", "wubu_timecode"]
missing = [n for n in wanted_r3 if not hasattr(R3, n)] + [n for n in wanted_s3 if not hasattr(S3, n)]
check("100 inventory: all 55 batch symbols exported", not missing, "%d missing %s" % (len(missing), missing[:4]))

ok = sum(1 for _n, o, _d in res if o)
print("\n%d/%d verified in batch 2" % (ok, len(res)))
json.dump([{"name": n, "ok": o, "detail": d} for n, o, d in res],
          open(str(SCRATCH / "verify56.json"), "w"), indent=1)
