"""visbench — the visibility-buffer path against the forward path, same scene, same camera.

The claim to beat: 1188 triangles at 480x720, 22.8 ms/frame, overdraw 3.44x.
The claim to defend: identical image, fewer shaded pixels, less time.
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))

import ctypes
import time

import numpy as np

import render_shaded as RS
import speed_probe as SP

_P, _I, _F = ctypes.c_void_p, ctypes.c_int, ctypes.c_float
V = ctypes.CDLL(str(BOX / "libvisbuf.so"))
V.wubu_vis_raster.argtypes = [_P, _P, _P, _P, _I, _I, _P, _I]
V.wubu_vis_gather.argtypes = [_P, _I, _I, _P, _I]
V.wubu_vis_shade.argtypes = [_P, _P, _I, _I, _P, _I, _P, _P, _P, _P, _P, _I, _F, _F, _F, _P,
                             _F, _F, _P, _I, _P, _F, _F, _F, _F, _P]


def p(a):
    return a.ctypes.data_as(_P)


def _clip_near(verts_view, zn=0.05):
    """Sutherland-Hodgman against the near plane in VIEW space.

    A ground plane 26 units long has vertices behind the camera. Projecting them anyway (with z
    clamped to the near plane) leaves the screen-space triangle wrapped across the whole frame, so
    the rasteriser covers pixels that are not part of the surface: 184,769 covered against 84,182
    visible. The clamp was never the problem; not clipping was.
    """
    out = []
    n = len(verts_view)
    for i in range(n):
        a = verts_view[i]
        b = verts_view[(i + 1) % n]
        ina, inb = a[2] > zn, b[2] > zn
        if ina:
            out.append(a)
        if ina != inb:
            t = (zn - a[2]) / (b[2] - a[2])
            out.append(a + (b - a) * t)
    return out


def build(faces, cam, w, h):
    Q = np.array([x[0] for x in faces], np.float32)
    cols = np.array([x[1] for x in faces], np.float32)
    # view-space first, clip, then project
    view = (Q.reshape(-1, 3) - cam.eye) @ cam.M.T
    view = view.reshape(-1, 4, 3)
    tri_list = []
    tri_cols = []
    for t in range(len(Q)):
        for idx in ((0, 1, 2), (0, 2, 3)):
            poly = _clip_near([view[t, i] for i in idx])
            if len(poly) < 3:
                continue
            for k in range(1, len(poly) - 1):
                tri_list.append([poly[0], poly[k], poly[k + 1]])
                tri_cols.append(cols[t])
    tri_list = np.array(tri_list, np.float32)
    tri_cols = np.array(tri_cols, np.float32)
    flatview = tri_list.reshape(-1, 3)
    q = flatview
    z = np.clip(q[:, 2], 0.05, None)
    S = np.stack([cam.cx + q[:, 0] * cam.f / z, cam.cy - q[:, 1] * cam.f / z], 1)
    S = S.reshape(-1, 3, 2)
    Z = z.reshape(-1, 3)
    ntri = len(tri_list)
    Vv = np.zeros((ntri, 3, 11), np.float32)
    for t in range(ntri):
        nrm = np.cross(tri_list[t, 1] - tri_list[t, 0], tri_list[t, 2] - tri_list[t, 0])
        nl = np.linalg.norm(nrm)
        if nl > 1e-9:
            nrm = nrm / nl
            if float(nrm @ (cam.eye - tri_list[t].mean(0))) < 0:
                nrm = -nrm
        for m in range(3):
            Vv[t, m, 0] = S[t, m, 0]
            Vv[t, m, 1] = S[t, m, 1]
            Vv[t, m, 2] = Z[t, m]
            # world position from the view-space vertex
            Vv[t, m, 3:6] = tri_list[t, m] @ cam.M + cam.eye
            Vv[t, m, 6:9] = nrm
    return np.ascontiguousarray(Vv), np.repeat(tri_cols, 1, axis=0).astype(np.float32), ntri


def main():
    w, h = 480, 720
    faces = SP.scene()
    cam = RS.B.Cam((0.2, 1.35, 3.0), (0.0, 0.9, -7.0), fov=52, w=w, h=h)
    kw = dict(bg=(20, 20, 26), lights=[(1.4, 3.6, 1.0, 9.0), (-1.0, 2.0, -3.0, 4.0)],
              ambient=0.32, gain=0.55, rim=0.15)
    verts, cols, ntri = build(faces, cam, w, h)

    # forward path
    t0 = time.perf_counter()
    for _ in range(5):
        ref = RS.shaded_batch(faces, cam, w, h, **kw)
    t_fwd = (time.perf_counter() - t0) / 5

    # visibility path
    zb = np.full((h, w), np.inf, np.float32)
    tri = np.full((h, w), -1, np.int32)
    bary = np.zeros((h, w, 3), np.float32)
    cnt = np.zeros(1, np.uint32)
    pxlist = np.zeros(w * h, np.int32)
    lights = np.array(kw["lights"], np.float32)
    eye = np.ascontiguousarray(cam.eye, np.float32)
    rgb = np.zeros((h, w, 3), np.uint8)
    rgb[:, :] = kw["bg"]
    fogc = np.ascontiguousarray(np.array([0.6, 0.6, 0.6], np.float32))

    def once():
        zb.fill(np.inf)
        tri.fill(-1)
        V.wubu_vis_raster(p(zb), p(tri), p(bary), p(cnt), w, h, p(verts), ntri)
        n = V.wubu_vis_gather(p(tri), w, h, p(pxlist), w * h)
        V.wubu_vis_shade(p(rgb), p(zb), w, h, p(pxlist), n, p(verts), p(tri), p(bary), p(cols),
                         p(lights), len(lights), 0.32, 0.55, 0.15, p(eye), 0.0, 32.0,
                         None, 0, None, 1.0, 0.0, 0.0, 0.0, p(fogc))
        return n

    n = once()
    t0 = time.perf_counter()
    for _ in range(5):
        n = once()
    t_vis = (time.perf_counter() - t0) / 5

    A = np.asarray(ref.convert("RGB"), np.int16)
    B = np.asarray(rgb, np.int16)
    d = np.abs(A - B)
    print("forward: %.2f ms/frame" % (t_fwd * 1000))
    print("visibility: %.2f ms/frame   (%.2fx)" % (t_vis * 1000, t_fwd / t_vis))
    print("visible pixels listed: %d" % n)
    print("parity: mean %.2f levels, max %.0f, %d px over 8"
          % (float(d.mean()), float(d.max()), int((d.max(2) > 8).sum())))
    return ref, rgb


if __name__ == "__main__":
    ref, got = main()
    from PIL import Image
    sheet = Image.new("RGB", (ref.size[0] * 2, ref.size[1]))
    sheet.paste(ref.convert("RGB"), (0, 0))
    sheet.paste(Image.fromarray(got), (ref.size[0], 0))
    sheet.resize((sheet.size[0] // 2, sheet.size[1] // 2)).save(str(SCRATCH / "vis_sheet.png"))
    print("wrote vis_sheet.png (forward | visibility)")
