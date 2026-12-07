"""stages — places for the cast to stand in.

The gap list put stage plates first: a thousand characters with no rooms to stand in is a casting
sheet, not a show. These are code-drawn sets, not backdrops: each is real geometry with depth, so
the camera can move, the cast can stand in front of the back wall and behind the counter, and the
light falls on the same surfaces as the characters.

Every set also exposes its pieces as bones (door, lamp, counter, window), which is what makes a set
riggable: the door can swing, the lamp can sway, and the piece is parented to the room so it cannot
drift out of it.
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))

import math
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, str(BOX.parent / "cel"))
sys.path.insert(0, str(BOX))

import blocky as B
import light3
import models
import raster
import wubu3d_z as wz

# one hue family plus ONE accent. The palette gate failed at 7 hue clusters and 23% dominant:
# a wall, a trim, a wood tone and a lamp each brought their own hue and no colour owned the frame.
WALL = (126, 148, 168)
WALL_D = (104, 124, 144)
FLOOR = (96, 108, 126)
TRIM = (150, 166, 182)
WOOD = (120, 130, 144)      # desaturated into the wall family; the gold stays the only accent
METAL = (140, 156, 172)
GLOW = (255, 226, 170)


def _box(faces, cx, cy, cz, sx, sy, sz, col, rot=(0, 0, 0)):
    faces.extend(B.box(cx, cy, cz, sx, sy, sz, col, rot=rot, shader=light3.shade))


def _slab(f, base, tip, half_w, half_d, col):
    """A box from `base` to `tip`, oriented by its own axis.

    Built from corners rather than by passing a rotation angle to B.box: the sign convention of that
    rot argument is not obvious, and a clock whose hands are mirrored reads as the wrong time.
    """
    b = np.array(base, float); t = np.array(tip, float)
    d = t - b
    L = float(np.linalg.norm(d))
    if L < 1e-6:
        return
    d /= L
    up = np.array([0.0, 0.0, 1.0])
    if abs(float(d @ up)) > 0.95:
        up = np.array([0.0, 1.0, 0.0])
    u = np.cross(d, up); u /= max(1e-9, float(np.linalg.norm(u)))
    v = np.cross(u, d)
    def corner(t_along, su, sv):
        return b + d * t_along + u * (half_w * su) + v * (half_d * sv)
    c = [corner(0, -1, -1), corner(0, 1, -1), corner(L, 1, -1), corner(L, -1, -1),
         corner(0, -1, 1), corner(0, 1, 1), corner(L, 1, 1), corner(L, -1, 1)]
    faces = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    for idx in faces:
        q = [c[i] for i in idx]
        # light3.shade takes a NORMAL and a colour; passing the quad raised inside the dot product
        n = np.cross(np.asarray(q[1]) - np.asarray(q[0]), np.asarray(q[3]) - np.asarray(q[0]))
        n = n / max(1e-9, float(np.linalg.norm(n)))
        f.append((q, col, light3.shade(n, col)))


def room():
    """A one-wall room with a counter, a door and a hanging lamp: the default stage."""
    f = []
    # 4.4 tall, not 3.0: a 3.0 wall in a 9:16 frame only fills half the height and leaves a band
    # of empty background above the set
    _box(f, 0, 2.5, -1.4, 4.4, 5.0, 0.12, WALL)                  # back wall
    # a DEEP floor: a wide shallow room letterboxes inside a 9:16 frame, and the empty bands read
    # as a diorama floating in white. Depth fills the vertical.
    _box(f, 0, 0.02, 1.6, 4.4, 0.04, 6.2, FLOOR)                 # floor
    _box(f, 0, 0.10, -1.32, 4.4, 0.16, 0.10, TRIM)               # skirting
    # a window with light behind it: a room with nothing on its walls has no depth cue at all
    _box(f, -1.45, 2.35, -1.33, 1.05, 0.85, 0.06, GLOW)
    _box(f, -1.45, 2.35, -1.30, 0.09, 0.85, 0.05, _shade(WOOD, 0.7))
    _box(f, -1.45, 2.35, -1.30, 1.05, 0.07, 0.05, _shade(WOOD, 0.7))
    _box(f, -1.05, 0.55, 0.15, 1.5, 0.10, 0.9, WOOD)             # counter top
    _box(f, -1.05, 0.30, 0.15, 1.3, 0.5, 0.7, WOOD)              # counter body
    _box(f, 1.15, 1.05, -1.32, 0.75, 1.9, 0.09, _shade(WOOD, 0.82))   # door
    _box(f, 1.52, 1.05, -1.26, 0.06, 0.06, 0.06, GLOW)           # handle
    _box(f, 0.0, 4.55, -1.0, 0.03, 0.55, 0.03, METAL)            # lamp cord
    _box(f, 0.0, 4.22, -1.0, 0.42, 0.16, 0.42, GLOW)             # lamp shade
    return f, dict(door=((1.15, 0.10, -1.32), (1.15, 2.0, -1.32)),
                   lamp=((0.0, 4.30, -1.0), (0.0, 3.80, -1.0)),
                   counter=((-1.05, 0.10, 0.15), (-1.05, 0.60, 0.15)),
                   wall=((0.0, 0.0, -1.34), (0.0, 4.4, -1.34)))


def alley():
    """Two walls converging, a doorway of light and a bin: a street stage with real depth."""
    f = []
    _box(f, -1.6, 2.0, 0.0, 0.14, 4.0, 7.0, WALL_D)              # left wall
    _box(f, 1.6, 2.0, 0.0, 0.14, 4.0, 7.0, WALL)                 # right wall
    _box(f, 0.0, 0.02, 0.0, 3.2, 0.04, 7.0, FLOOR)               # ground
    _box(f, 0.62, 1.30, -3.2, 0.9, 2.6, 0.10, GLOW)              # lit doorway far away
    _box(f, 1.05, 0.55, 1.4, 0.55, 1.1, 0.55, (110, 118, 96))    # bin
    _box(f, -1.05, 1.85, 0.6, 0.5, 0.7, 0.06, _shade(WALL_D, 0.8))  # window
    return f, dict(door=((0.62, 0.04, -3.2), (0.62, 2.55, -3.2)),
                   bin=((1.05, 0.0, 1.4), (1.05, 1.1, 1.4)),
                   window=((-1.05, 1.55, 0.6), (-1.05, 2.20, 0.6)))


def void():
    """A seamless backdrop and a pool of light: the stage for a gag with nothing else in it."""
    f = []
    # mid-blue-grey, not near-white: a 232 backdrop plus the vignette straddles the neutral-light
    # threshold and the frame splits across two hue classes, which failed the palette gate at 0.23
    _box(f, 0, -0.02, 0.0, 6.0, 0.04, 6.0, (168, 176, 190))
    _box(f, 0, 1.6, -2.2, 6.0, 3.2, 0.10, (150, 158, 174))
    return f, dict(back=((0.0, 0.0, -2.2), (0.0, 3.2, -2.2)))


def _shade(col, k):
    return tuple(int(max(0, min(255, c * k))) for c in col)


def town():
    """A residential street at night: houses in a row, picket fences, kerbs, lamps, a clock post.

    Built to the Frosteeze reference (720x1280 rule-horror): pastel facades on both sides, a road
    running into fog, warm lamp pools against cold blue air, and a clock the audience can read.
    Every house is the same six boxes so the street stays cheap enough to render per frame.
    """
    f = []
    # a night street is NOT black asphalt: at 0.2 ambient a (54,54,60) road renders as void, and the
    # whole frame reads as a silhouette of a street rather than a street at night
    ROAD = (86, 84, 94)
    PAVE = (150, 148, 144)
    KERB = (184, 180, 174)
    _box(f, 0.0, 0.01, -8.0, 6.2, 0.05, 30.0, ROAD)                  # road
    _box(f, -3.9, 0.05, -8.0, 1.8, 0.10, 30.0, PAVE)                 # near pavement
    _box(f, 3.9, 0.05, -8.0, 1.8, 0.10, 30.0, PAVE)                  # far pavement
    _box(f, -3.02, 0.13, -8.0, 0.16, 0.16, 30.0, KERB)
    _box(f, 3.02, 0.13, -8.0, 0.16, 0.16, 30.0, KERB)

    house_cols = [(226, 186, 196), (196, 214, 200), (232, 220, 190), (198, 200, 224),
                  (224, 200, 176), (204, 194, 210)]
    for i in range(6):
        z = -1.0 - 4.6 * i
        for side in (-1, 1):
            col = house_cols[(i * 2 + (0 if side < 0 else 1)) % len(house_cols)]
            x = side * 6.0
            _box(f, x, 1.7, z, 3.6, 3.4, 4.0, col)                    # facade block
            _box(f, x, 3.55, z, 3.9, 0.30, 4.3, _shade(col, 0.72))    # eaves
            _box(f, x, 3.95, z, 2.6, 0.50, 3.2, _shade(col, 0.62))    # upper roof step
            _box(f, x, 4.30, z, 1.4, 0.30, 2.2, _shade(col, 0.55))    # ridge
            # two windows and a door on the street face
            for k, wz_ in enumerate((-1.0, 1.0)):
                lit = ((i + k + (1 if side > 0 else 0)) % 3 == 0)
                _box(f, x - side * 1.83, 2.25, z + wz_, 0.06, 0.85, 0.95,
                     (255, 226, 168) if lit else (70, 76, 92))
                _box(f, x - side * 1.86, 2.25, z + wz_, 0.04, 1.00, 1.10, _shade(col, 0.55))
            _box(f, x - side * 1.84, 1.00, z, 0.06, 2.0, 0.95, _shade(col, 0.40))   # door
            # picket fence along the pavement
            for k in range(9):
                _box(f, side * (3.55 + 0.10 * k * 0), 0.45, z - 1.9 + 0.48 * k, 0.09, 0.9, 0.09,
                     (222, 220, 214))

    for i in range(4):
        z = -4.0 - 6.5 * i
        for side in (-1, 1):
            x = side * 3.35
            _box(f, x, 1.55, z, 0.10, 3.1, 0.10, (46, 46, 52))         # pole
            _box(f, x, 3.20, z, 0.34, 0.18, 0.34, (255, 232, 178))     # lamp head
            _box(f, x, 3.34, z, 0.40, 0.06, 0.40, (60, 60, 66))        # cap

    # the clock: a pole with a face, reading 3:33, and the hands are geometry so it always reads right
    _box(f, 0.0, 2.30, -9.0, 0.12, 4.6, 0.12, (40, 40, 46))
    _box(f, 0.0, 2.55, -9.00, 1.30, 1.30, 0.10, (58, 56, 62))          # rim
    _box(f, 0.0, 2.55, -8.97, 1.10, 1.10, 0.08, (246, 244, 236))        # face
    # hands must sit CLOSER to the camera than the face, or they are inside it and the clock reads
    # as a blank white square — which is what the first render showed
    # a hand pivots at the HUB, not at its own centre: a box rotated about its middle looks detached
    # from the axle and reads as a stray mark. direction(a) = (sin a, cos a), rot_z = -a.
    for ang_deg, length, wide in ((198.0, 0.44, 0.030), (106.5, 0.30, 0.038)):
        a = math.radians(ang_deg)
        hub = (0.0, 2.55, -8.92)
        tip = (math.sin(a) * length, 2.55 + math.cos(a) * length, -8.92)
        _slab(f, hub, tip, wide, 0.020, (22, 22, 26))
    _box(f, 0.0, 2.55, -8.91, 0.11, 0.11, 0.04, (22, 22, 26))           # hub
    return f, dict(clock=((0.0, 2.55, -9.0), (0.0, 2.95, -9.0)),
                   road=((0.0, 0.0, 0.0), (0.0, 0.0, -14.0)),
                   kerb=((-3.0, 0.0, -2.0), (-3.0, 0.2, -2.0)))

def cobbles(f, x0, z0, x1, z1, nx, nz, base=(96, 92, 88), seed=3):
    """Cobbles from a JITTERED LATTICE, not inset tiles.

    Each cell shares its corners with its neighbours, so the stones touch: the earlier version inset
    every tile by 5-14%, which left a regular dark gap on all four sides and read as bathroom tiles.
    Jittering the lattice points once gives irregular stones with no seams.
    """
    rng = np.random.default_rng(seed)
    dx = (x1 - x0) / nx
    dz = (z1 - z0) / nz
    P = np.zeros((nx + 1, nz + 1, 3), np.float64)
    for i in range(nx + 1):
        for j in range(nz + 1):
            edge = i in (0, nx) or j in (0, nz)
            jx = 0.0 if edge else rng.uniform(-0.30, 0.30) * dx
            jz = 0.0 if edge else rng.uniform(-0.30, 0.30) * dz
            P[i, j] = (x0 + i * dx + jx, rng.uniform(0.0, 0.022), z0 + j * dz + jz)
    up = light3.level(np.array([0.0, 1.0, 0.0]))
    for i in range(nx):
        for j in range(nz):
            k = rng.uniform(0.74, 1.16)
            col = tuple(int(max(0, min(255, c * k))) for c in base)
            q = [tuple(P[i, j]), tuple(P[i + 1, j]), tuple(P[i + 1, j + 1]), tuple(P[i, j + 1])]
            f.append((q, col, up))


def village():
    """A timber-frame village street: cobbles, jettied houses, thatch, lanterns, haze.

    Built to the Stellan reference (1080x1440, 60 fps): the set carries the shot and the characters are
    small inside it. That is the opposite of the ruleworld stage, where one avatar fills the frame.
    """
    f = []
    cobbles(f, -7.0, -24.0, 7.0, 6.0, 34, 60)
    THATCH = (128, 104, 70)
    TIMBER = (64, 48, 38)
    PLASTER = (206, 196, 176)

    for i in range(5):
        z = -2.0 - 4.8 * i
        for side in (-1, 1):
            x = side * 6.1
            col = tuple(int(c * (0.92 + 0.06 * ((i + (side > 0)) % 3))) for c in PLASTER)
            hh = 2.9 + 0.45 * ((i * 2 + (0 if side < 0 else 1)) % 3)      # varied eave heights
            _box(f, x, hh * 0.5, z, 3.0, hh, 3.4, col)                    # plaster body
            # jetty: the upper floor overhangs the street, which is the silhouette of the period
            _box(f, x - side * 0.28, hh + 0.10, z, 3.6, 0.42, 3.9, tuple(int(c * 0.9) for c in col))
            for k in range(4):                                            # timber studs
                _box(f, x - side * 1.52, hh * 0.5, z - 1.2 + 0.8 * k, 0.10, hh, 0.14, TIMBER)
            _box(f, x - side * 1.52, hh * 0.72, z, 0.10, 0.16, 3.3, TIMBER)  # rail
            # thatch: two overlapping slabs, warm, overhanging
            _box(f, x, hh + 0.60, z, 3.9, 0.34, 4.2, THATCH)
            _box(f, x, hh + 0.97, z, 3.0, 0.30, 3.4, tuple(int(c * 0.86) for c in THATCH))
            _box(f, x, hh + 1.30, z, 1.8, 0.26, 2.4, tuple(int(c * 0.74) for c in THATCH))
            # dark opening + a lit window
            _box(f, x - side * 1.55, 1.00, z, 0.06, 2.0, 1.10, (34, 28, 26))
            _box(f, x - side * 1.55, hh * 0.78, z + 1.05, 0.06, 0.70, 0.86, (255, 206, 138))
    # a well or market post in the middle distance gives the street a vanishing subject
    _box(f, 0.0, 0.55, -11.0, 0.9, 1.1, 0.9, (108, 102, 94))
    _box(f, 0.0, 1.30, -11.0, 0.14, 1.0, 0.14, TIMBER)
    _box(f, 0.0, 1.85, -11.0, 0.95, 0.14, 0.14, TIMBER)
    # lanterns down one side: warm pools on cobbles are what sell dusk
    lamps = []
    for i in range(5):
        z = -2.4 - 4.8 * i
        _box(f, 2.55, 1.25, z, 0.10, 2.5, 0.10, (40, 34, 30))
        _box(f, 2.55, 2.62, z, 0.30, 0.36, 0.30, (255, 226, 168))
        lamps.append((2.55, 2.62, z))
    return f, dict(lamps=lamps,
                   street=((0.0, 0.0, 2.0), (0.0, 0.0, -20.0)),
                   well=((0.0, 1.3, -11.0), (0.0, 1.9, -11.0)))

def classroom():
    """Bright brick classroom: the justblox12 grammar — saturated interior, desks, a wall clock.

    Bricks are laid as a running bond (every other course offset by half a brick) because a plain
    grid of bricks reads as tiles; the offset is the only thing that makes a wall read as masonry.
    """
    f = []
    WOOD = (168, 122, 78)
    _box(f, 0.0, 0.02, 0.4, 5.2, 0.04, 6.4, WOOD)                    # floor
    _box(f, 0.0, 0.06, -2.75, 5.2, 0.10, 0.10, (120, 86, 54))         # skirting at the wall

    rng = np.random.default_rng(11)
    bw, bh = 0.44, 0.22
    for row in range(19):                       # up to ~4.2: a 3.3 wall leaves black above it in a
        y = 0.11 + row * bh                     # level 9:16 shot, which is what the first frame showed
        off = 0.0 if row % 2 == 0 else bw * 0.5
        for k in range(12):
            x = -2.6 + k * bw + off
            if x > 2.55:
                continue
            k2 = rng.uniform(0.86, 1.10)
            col = tuple(int(max(0, min(255, c * k2))) for c in (150, 66, 58))
            _box(f, x, y, -2.72, bw * 0.94, bh * 0.86, 0.08, col)
    _box(f, 0.0, 2.10, -2.78, 5.2, 4.2, 0.06, (128, 60, 52))          # mortar behind the bricks
    _box(f, -2.58, 2.10, 0.4, 0.10, 4.2, 6.4, (214, 206, 190))        # side walls
    _box(f, 2.58, 2.10, 0.4, 0.10, 4.2, 6.4, (206, 198, 182))

    _box(f, -0.9, 1.75, -2.70, 2.2, 1.15, 0.05, (34, 52, 44))         # blackboard
    _box(f, -0.9, 1.75, -2.68, 2.36, 1.28, 0.03, (96, 70, 46))        # frame
    for k in range(4):                                                 # chalk lines
        _box(f, -0.9, 2.06 - 0.18 * k, -2.665, rng.uniform(0.8, 1.6), 0.022, 0.012, (216, 220, 210))

    # wall clock: 3:33, hands built from geometry so the time is always right
    cx, cy, cz = 1.55, 2.30, -2.66
    _box(f, cx, cy, cz, 0.86, 0.86, 0.06, (232, 232, 236))
    _box(f, cx, cy, cz + 0.01, 0.74, 0.74, 0.04, (250, 250, 252))
    for ang_deg, length, wide in ((198.0, 0.30, 0.026), (106.5, 0.20, 0.032)):
        a = math.radians(ang_deg)
        _slab(f, (cx, cy, cz + 0.03), (cx + math.sin(a) * length, cy + math.cos(a) * length, cz + 0.03),
              wide, 0.012, (28, 28, 34))

    _box(f, 2.52, 1.70, -0.9, 0.06, 1.30, 1.70, (150, 196, 226))      # window
    _box(f, 2.49, 1.70, -0.9, 0.04, 1.40, 0.06, (236, 236, 240))
    _box(f, 2.49, 1.70, -0.9, 0.04, 0.06, 1.80, (236, 236, 240))

    for i, z in enumerate((-0.5, 0.55, 1.6)):                          # desks
        _box(f, -0.55, 0.62, z, 1.5, 0.09, 0.72, (186, 142, 96))
        for sx in (-1.15, 0.05):
            for sz in (z - 0.28, z + 0.28):
                _box(f, sx, 0.31, sz, 0.08, 0.62, 0.08, (120, 92, 66))
    _box(f, 1.35, 0.55, 0.9, 0.9, 0.08, 0.42, (170, 128, 88))          # teacher desk
    _box(f, 1.35, 0.28, 0.9, 0.8, 0.55, 0.34, (140, 104, 72))
    return f, dict(clock=((cx, cy - 0.43, cz), (cx, cy + 0.43, cz)),
                   board=((-0.9, 1.18, -2.7), (-0.9, 2.32, -2.7)),
                   window=((2.5, 1.0, -0.9), (2.5, 2.4, -0.9)))

STAGES = {"room": room, "alley": alley, "void": void, "town": town, "village": village, "classroom": classroom}


def _fit(faces, w, h, fov, pad=0.95):
    """Frame the SET, not a guess. The first version used one fixed eye for every stage and cropped
    the room's own floor and counter — the same mistake the character sheets made."""
    xs = [float(p[0]) for item in faces for p in item[0]]
    ys = [float(p[1]) for item in faces for p in item[0]]
    zs = [float(p[2]) for item in faces for p in item[0]]
    cx = (min(xs) + max(xs)) * 0.5
    cy = (min(ys) + max(ys)) * 0.5
    width = (max(xs) - min(xs)) * pad
    height = (max(ys) - min(ys)) * pad
    # fit the HEIGHT: a tall frame wants the room to fill it, and letting the side walls run off
    # frame is correct staging — fitting the width instead letterboxes and the set floats in white
    half = height * 0.5
    dist = half / math.tan(math.radians(fov) * 0.5)
    zmax = max(zs)
    # distance measured from the TARGET, not from the set's far edge: adding it to zmax put the
    # camera ~40% further away than the fit assumed, and every set rendered smaller than planned
    target = (cx, cy * 0.99, (min(zs) + max(zs)) * 0.35)
    eye = (cx, cy - height * 0.02, target[2] + dist)
    return eye, target


def render(build, w=1080, h=1920, eye=None, target=None, fov=52):
    faces, bones = build()
    if eye is None:
        eye, target = _fit(faces, w, h, fov)
    cam = B.Cam(eye, target, fov=fov, w=w, h=h)
    P, D, K = [], [], []
    for q, col, z in faces:
        pr, zz = cam.project(q)
        if (zz <= 0.2).any():
            continue
        P.append(pr[[0, 1, 2]]); D.append(zz[[0, 1, 2]]); K.append(col)
        P.append(pr[[0, 2, 3]]); D.append(zz[[0, 2, 3]]); K.append(col)
    rgb = np.zeros((h, w, 3), np.uint8)
    zb = np.full((h, w), np.inf, np.float32)
    wz.clear(rgb, zb, (232, 230, 226))
    if P:
        wz.draw(rgb, zb, np.array(P, np.float32), np.array(D, np.float32),
                np.array(K, np.uint8))
    im = Image.fromarray(rgb)
    # a soft falloff toward the edges: a flat plate of colour has no depth cue, and the vignette is
    # the cheapest one that reads on every set
    yy, xx = np.mgrid[0:h, 0:w]
    nx = (xx - w * 0.5) / (w * 0.5)
    ny = (yy - h * 0.5) / (h * 0.5)
    vig = np.clip(1.0 - 0.18 * (nx * nx * 0.55 + ny * ny * 0.75), 0.62, 1.0)[..., None]
    im = Image.fromarray(np.clip(np.asarray(im, np.float32) * vig, 0, 255).astype(np.uint8))
    return im, bones


def shot(stage_name="room", actor="peanut", at=(0.55, 0.0, 0.55), scale=1.0,
         w=1080, h=1920, path=None, size="MS", ao=False):
    """A real frame: the set and the cast share world space, so they render in ONE camera.

    This is what stage plates are for — not a backdrop behind a sprite, but the same depth buffer,
    so the character can stand behind the counter and be occluded by it.
    """
    import face3
    import facefit

    faces, bones = STAGES[stage_name]()
    m = models.get(actor)
    af, acols, aopts = m.build(scale=scale, bare=True)
    acols = list(acols) + [(48, 38, 34)] * (3 - len(acols))
    moved = []
    for item in af:
        q = [[pp[0] + at[0], pp[1] + at[1], pp[2] + at[2]] for pp in item[0]]
        moved.append((q,) + tuple(item[1:]))
    allf = faces + moved

    if size:
        # shot vocabulary: distance from the ACTOR's height, aimed at the actor, not the room
        import craft
        ays = [float(pp[1]) + at[1] for item in moved for pp in item[0]]
        ah = max(ays) - min(ays)
        dist = craft.shot_distance(max(ah, 0.3), size, fov=52)
        eye = (at[0] + dist * 0.12, at[1] + ah * 0.62, at[2] + dist)
        hh = dist * np.tan(np.radians(52) * 0.5)
        target = craft.thirds((at[0], at[1] + ah * 0.55, at[2]), hh * (w / h), hh)
    else:
        eye, target = _fit(faces, w, h, 52)
    cam = B.Cam(eye, target, fov=52, w=w, h=h)
    P, D, K = [], [], []
    for q, col, z in allf:
        pr, zz = cam.project(q)
        if (zz <= 0.2).any():
            continue
        P.append(pr[[0, 1, 2]]); D.append(zz[[0, 1, 2]]); K.append(col)
        P.append(pr[[0, 2, 3]]); D.append(zz[[0, 2, 3]]); K.append(col)
    rgb = np.zeros((h, w, 3), np.uint8)
    zb = np.full((h, w), np.inf, np.float32)
    wz.clear(rgb, zb, (232, 230, 226))
    wz.draw(rgb, zb, np.array(P, np.float32), np.array(D, np.float32), np.array(K, np.uint8))

    fit = facefit.fit_bone(moved, *[(a[0] + at[0], a[1] + at[1], a[2] + at[2]) for a in aopts["head"]])
    look = dict(simple=True, transparent=True, mouth_curve=0.18)
    look["band"] = max(0.10, min(1.0, (2 * fit["half_h"]) / max(1e-6, 2 * fit["R"] * np.sin(fit["theta"]))))
    tex = face3.draw(512, skin=acols[0], hair=acols[2], look=look)
    wz.decal_cyl(rgb, zb, np.asarray(tex.convert("RGBA"), np.uint8), cam,
                 fit["centre"], fit["half_h"], fit["theta"])
    if ao:
        import craft
        rgb, dark = craft.apply_ao(rgb, zb)
        print("  ambient occlusion mean brightness %.3f" % dark)
    im = Image.fromarray(rgb)
    path = path or str(SCRATCH / ("shot_%s_%s.png" % (stage_name, actor)))
    im.save(path)
    return im


def contact_sheet(path=None):
    path = str(SCRATCH / "stages.png") if path is None else path
    tiles = []
    for name, build in STAGES.items():
        im, bones = render(build, w=420, h=560)
        tiles.append((name, im, bones))
    out = Image.new("RGB", (420 * len(tiles), 560 + 40), (250, 248, 244))
    from PIL import ImageDraw
    d = ImageDraw.Draw(out)
    for i, (name, im, bones) in enumerate(tiles):
        out.paste(im, (i * 420, 0))
        d.text((i * 420 + 12, 566), "%s — %d riggable pieces" % (name, len(bones)),
               fill=(60, 56, 52))
    out.save(path)
    return out


if __name__ == "__main__":
    import time
    t0 = time.perf_counter()
    for name, build in STAGES.items():
        im, bones = render(build, w=1080, h=1920)
        im.save(str(SCRATCH / ("stage_%s.png" % name)))
        print("%-6s 1080x1920  bones %s" % (name, ", ".join(sorted(bones))))
    print("three stage plates in %.2f s" % (time.perf_counter() - t0))
    contact_sheet()
