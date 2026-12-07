"""Blocky — a cube-only 3D short renderer, the Roblox-story format.

Different engine, different rules from the cel work: no outline, no paper, no ink. Everything is
an axis-aligned-ish box with flat per-face shading on a three-tone ramp, saturated plastic
colours, and giant text as the punchline. Painter's algorithm over ~200 faces is enough because
boxes do not interpenetrate in this format.

World is right-handed, +Z toward the camera, y up. Characters are a jointed box rig.
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))

import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont

# --- palette: plastic, saturated, never more than a few at once
SKIN = (247, 206, 155)
SHIRT = (58, 140, 255)
PANTS = (36, 44, 74)
HAIR = (40, 32, 34)
WALL = (126, 200, 138)
FLOOR = (86, 92, 120)
PROP = (255, 86, 92)
WHITE = (245, 246, 250)
INK = (22, 20, 26)
GOLD = (255, 209, 61)

LIGHT = np.array([0.42, 0.86, 0.30], np.float32)
LIGHT /= np.linalg.norm(LIGHT)
RAMP = (1.0, 0.78, 0.56)          # lit / side / shadow: three tones, nothing continuous


def shade(col, k):
    return tuple(int(max(0, min(255, c * k))) for c in col)


# ---------------------------------------------------------------- geometry

def box(cx, cy, cz, sx, sy, sz, col, rot=(0, 0, 0), tint_faces=True, shader=None):
    """Six faces, two triangles each, with the rotation applied about the box centre."""
    hx, hy, hz = sx / 2, sy / 2, sz / 2
    p = np.array([[-hx, -hy, -hz], [hx, -hy, -hz], [hx, hy, -hz], [-hx, hy, -hz],
                  [-hx, -hy, hz], [hx, -hy, hz], [hx, hy, hz], [-hx, hy, hz]], np.float32)
    rx, ry, rz = rot
    Rx = np.array([[1, 0, 0], [0, math.cos(rx), -math.sin(rx)], [0, math.sin(rx), math.cos(rx)]])
    Ry = np.array([[math.cos(ry), 0, math.sin(ry)], [0, 1, 0], [-math.sin(ry), 0, math.cos(ry)]])
    Rz = np.array([[math.cos(rz), -math.sin(rz), 0], [math.sin(rz), math.cos(rz), 0], [0, 0, 1]])
    p = p @ (Rz @ Ry @ Rx).T + np.array([cx, cy, cz], np.float32)
    faces = [(0, 1, 2, 3), (5, 4, 7, 6), (4, 0, 3, 7), (1, 5, 6, 2), (3, 2, 6, 7), (4, 5, 1, 0)]
    out = []
    for f in faces:
        quad = p[list(f)]
        n = np.cross(quad[1] - quad[0], quad[3] - quad[0])
        ln = np.linalg.norm(n)
        if ln < 1e-9:
            continue
        n /= ln
        if shader is not None:
            out.append((quad, shader(n, col), float(quad[:, 2].mean())))
            continue
        d = float(n @ LIGHT)
        k = RAMP[0] if d > 0.55 else RAMP[1] if d > 0.05 else RAMP[2]
        out.append((quad, shade(col, k) if tint_faces else col, float(quad[:, 2].mean())))
    return out


# ---------------------------------------------------------------- camera

class Cam:
    def __init__(self, eye, target, fov=52.0, w=1080, h=1920):
        self.eye = np.array(eye, np.float32)
        f = np.array(target, np.float32) - self.eye
        f /= np.linalg.norm(f)
        up = np.array([0, 1, 0], np.float32)
        # right = f x up, NOT up x f. With up x f the world +x axis renders on the LEFT of the frame:
        # every scene comes out mirrored, which nobody notices on a symmetric set and everyone notices
        # on a written sign. Verified: a box at x=-1 must land right of centre, x=+1 left of it.
        r = np.cross(f, up)
        r /= np.linalg.norm(r)
        u = np.cross(r, f)          # r x f, not f x r: the other order gives -y and the whole world
        self.M = np.stack([r, u, f])   # renders upside down while every brick still looks like a brick
        self.f = (h / 2) / math.tan(math.radians(fov) / 2)
        self.w, self.h = w, h
        self.cx, self.cy = w / 2, h / 2

    def project(self, P):
        q = (P - self.eye) @ self.M.T
        z = np.clip(q[:, 2], 0.05, None)
        return np.stack([self.cx + q[:, 0] * self.f / z, self.cy - q[:, 1] * self.f / z], 1), z


# ---------------------------------------------------------------- rig

def _dir(ang):
    """Unit vector down a bone at `ang`, matching a rotation of +ang about Z.

    Rz(a) applied to (0,-1) is (sin a, -cos a), so the box rotation and the offset agree only
    when both use +ang about Z. That disagreement is what made every arm a detached wedge.
    """
    return np.array([math.sin(ang), -math.cos(ang), 0.0], np.float32)


def limb2(pivot, upper, fore, ang_u, ang_f, width, depth, col, col2=None):
    """Two bones from a real shoulder: upper arm, elbow, forearm. Returns (faces, hand).

    One bone cannot hold anything: with the whole arm swinging in one plane a prop either sits
    inside the torso or floats beside it. The elbow is what makes a hand a place.
    """
    piv = np.array(pivot, np.float32)
    d1 = _dir(ang_u)
    c1 = piv + d1 * (upper / 2)
    faces = box(float(c1[0]), float(c1[1]), float(c1[2]), width, upper, depth, col,
                rot=(0, 0, ang_u))
    elbow = piv + d1 * upper
    a2 = ang_u + ang_f
    d2 = _dir(a2)
    c2 = elbow + d2 * (fore / 2)
    faces += box(float(c2[0]), float(c2[1]), float(c2[2]), width * 0.88, fore, depth * 0.9,
                 col2 or col, rot=(0, 0, a2))
    return faces, elbow + d2 * fore


def limb(pivot, length, width, depth, ang, col, axis="x"):
    """One bone, kept for the rigs that do not need a hand. Rotation and offset now agree."""
    piv = np.array(pivot, np.float32)
    d = _dir(ang)
    c = piv + d * (length / 2)
    return box(float(c[0]), float(c[1]), float(c[2]), width, length, depth, col,
               rot=(0, 0, ang)), piv + d * length


def character(base, look, scale=1.0, skin=SKIN, shirt=SHIRT, pants=PANTS, hair=HAIR):
    """base=(x,z) with the feet on the floor. Hip -> torso -> head, shoulders -> arms."""
    x, z = base
    s = scale
    lean = look.get("lean", 0.0)
    hip_y = 0.92 * s
    out = []
    for side in (-1, 1):
        swing = look.get("leg_l" if side < 0 else "leg_r", 0.0)
        b, _ = limb((x + side * 0.22 * s, hip_y, z), hip_y, 0.32 * s, 0.32 * s, -swing, pants)
        out += b
    ty = hip_y + 0.58 * s
    out += box(x, ty, z, 0.84 * s, 1.12 * s, 0.42 * s, shirt, rot=(lean, look.get("twist", 0), 0))
    shoulder_y = ty + 0.44 * s
    hands = {}
    for side in (-1, 1):
        key = "l" if side < 0 else "r"
        a = look.get("arm_" + key, 0.08)
        e = look.get("elbow_" + key, 0.0)
        b, hand = limb2((x + side * 0.43 * s, shoulder_y, z), 0.62 * s, 0.44 * s,
                        side * a, side * e, 0.23 * s, 0.27 * s, shirt)
        out += b
        out += box(hand[0], hand[1], hand[2], 0.27 * s, 0.24 * s, 0.30 * s, skin)
        hands[key] = (float(hand[0]), float(hand[1]), float(hand[2]))
    neck = look.get("neck", 0.0)
    if neck > 0.01:
        out += box(x, ty + 0.62 * s + neck * 0.5, z, 0.34 * s, neck + 0.30 * s, 0.34 * s, skin)
    hy = ty + 0.92 * s + neck
    hp = look.get("head_pitch", 0.0)
    out += box(x, hy, z, 0.78 * s, 0.78 * s, 0.76 * s, skin, rot=(hp, look.get("head_yaw", 0), 0))
    # translate the WHOLE body last, then report the offset head height, so callers that draw a
    # face and hair from hy land on the head instead of on the neck
    y0 = look.get("y0", 0.0)
    if y0:
        out = [(_q + np.array([0, y0, 0], np.float32), _c, _z) for (_q, _c, _z) in out]
        hands = {k: (v[0], v[1] + y0, v[2]) for k, v in hands.items()}
    look["_hands"] = hands
    look.setdefault("skin", skin)
    return out, hy + y0, hp


def face(x, hy, z, s=1.0, look=None):
    """Eyes, brows, a nose that is actually a nose, and a mouth that can be open.

    Two squares and a bar is not a face, it is a label — the eyes and the mouth have to differ
    between a kid and a 60-year-old, or every character is the same character in a new shirt.
    """
    look = look or {}
    out = []
    ex = look.get("eye_dx", 0.17)
    ew = look.get("eye_w", 0.12)
    eh = look.get("eye_h", 0.15)
    for side in (-1, 1):
        out += box(x + side * ex * s, hy + 0.05 * s, z + 0.385 * s, ew * s, eh * s, 0.03 * s, INK)
        if look.get("brow", 0.0):
            tilt = look.get("brow_tilt", 0.0)
            out += box(x + side * ex * s, hy + (0.05 + eh * 0.5 + 0.055) * s,
                       z + 0.385 * s, ew * 1.5 * s, 0.035 * s, 0.03 * s, INK,
                       rot=(0, 0, side * tilt))
    if look.get("nose", True):
        out += box(x, hy - 0.075 * s, z + 0.40 * s, 0.09 * s, 0.10 * s, 0.06 * s, shade_hair(look))
    mopen = look.get("mouth_open", 0.0)
    mw = look.get("mouth_w", 0.26) * s
    mh = (0.07 + 0.18 * mopen) * s
    out += box(x, hy - (0.20 + 0.09 * mopen) * s, z + 0.385 * s, mw, mh, 0.03 * s, INK)
    return out


def shade_hair(look, k=0.82):
    """A nose is the skin in its own shadow, not a separate object."""
    sk = look.get("skin", SKIN)
    return shade(sk, k)


def hair_cap(x, hy, z, s=1.0, col=HAIR):
    return box(x, hy + 0.40 * s, z - 0.01 * s, 0.82 * s, 0.19 * s, 0.78 * s, col)


# ---------------------------------------------------------------- text

_FONTS = {}


def _font(size):
    if size in _FONTS:
        return _FONTS[size]
    for p in (str(TOOLCHAIN / "fonts/Anton-Regular.ttf"),
              "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"):
        if os.path.exists(p):
            _FONTS[size] = ImageFont.truetype(p, size)
            break
    else:
        _FONTS[size] = ImageFont.load_default()
    return _FONTS[size]


def punch(d, text, cx, cy, size, fill=WHITE, outline=INK, ow=10):
    """Text as the genre uses it: huge, dead centre, thick outline, no subtlety."""
    f = _font(size)
    w = d.textlength(text, font=f)
    x, y = cx - w / 2, cy - size * 0.6
    for dx in range(-ow, ow + 1, max(2, ow // 3)):
        for dy in range(-ow, ow + 1, max(2, ow // 3)):
            if dx * dx + dy * dy <= ow * ow:
                d.text((x + dx, y + dy), text, font=f, fill=outline)
    d.text((x, y), text, font=f, fill=fill)


# ---------------------------------------------------------------- frame

def frame(faces, w=1080, h=1920, bg=FLOOR, sky=WALL, horizon=0.46):
    """Flat background, two bands, then every face back to front."""
    im = Image.new("RGB", (w, h), sky)
    d = ImageDraw.Draw(im)
    d.rectangle([0, int(h * horizon), w, h], fill=bg)
    faces = sorted(faces, key=lambda f: -f[2])
    for quad, col, _z in faces:
        d.polygon([tuple(p) for p in quad[:, :2]], fill=col)
    return im
