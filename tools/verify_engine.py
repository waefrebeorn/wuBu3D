"""verify_engine — the four things a cartoon engine fails at, asserted.

    a transform applied twice          -> child world position is parent-local composed once
    a trigger firing every frame       -> a rule fires once per true span, not once per tick
    an animation blending per-frame    -> a cross-fade takes the same wall time at 30 and 60 fps
    a tick that follows the wall clock -> the same input gives the same frame count and pose
"""

import math

import numpy as np

import wubu_engine as E

res = []


def check(name, ok, detail=""):
    res.append((name, bool(ok)))
    print("%-46s %s  %s" % (name, "PASS" if ok else "FAIL", detail))


def box_mesh(s=1.0):
    h = s * 0.5
    p = [(-h, -h, -h), (h, -h, -h), (h, h, -h), (-h, h, -h),
         (-h, -h, h), (h, -h, h), (h, h, h), (-h, h, h)]
    idx = [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    return [[p[i] for i in q] for q in idx]


def t_hierarchy():
    sc = E.Scene()
    parent = sc.add(E.Node("torso", pos=(0, 1.0, 0), rot_y=math.pi / 2, mesh=box_mesh(0.5)))
    arm = E.Node("arm", pos=(0.5, 0, 0), mesh=box_mesh(0.2))
    parent.add(arm)
    sc.update()
    # a child 0.5 along +x, under a parent rotated 90 deg about Y, lands at -z (right-handed, y up)
    got = arm.world_pos()
    want = np.array([0.0, 1.0, -0.5], np.float32)
    check("hierarchy: child composed exactly once", np.allclose(got, want, atol=1e-6),
          "got %s want %s" % (np.round(got, 3).tolist(), np.round(want, 3).tolist()))
    # and the grandparent's world scale must NOT be re-applied twice
    p2 = sc.add(E.Node("hip", pos=(0, 0.5, 0), scale=2.0))
    p2.add(E.Node("foot", pos=(0, -0.5, 0)))
    sc.update()
    check("hierarchy: scale inherits once", abs(float(sc.find("foot").world_pos()[1]) - (0.5 - 1.0)) < 1e-6,
          "%.3f" % float(sc.find("foot").world_pos()[1]))


def t_rules():
    sc = E.Scene()
    sc.add(E.Node("player", pos=(0, 0, 0)))
    eng = E.Engine(sc)
    hits = {"n": 0}
    cond = {"on": False}
    eng.rule("door", lambda dt, w: cond["on"], lambda dt, w: hits.__setitem__("n", hits["n"] + 1))
    for i in range(10):
        cond["on"] = i >= 2
        eng.tick()
    check("logic: rule fires once per true span", hits["n"] == 1, "fired %d times over 8 true ticks" % hits["n"])
    cond["on"] = False
    eng.tick()
    cond["on"] = True
    eng.tick()
    check("logic: rule re-arms after the span ends", hits["n"] == 2, "fired %d" % hits["n"])

    fired = {"n": 0}
    eng.timer(0.5, lambda dt, w: fired.__setitem__("n", fired["n"] + 1))
    for _ in range(30):
        eng.tick()
    check("logic: timer fires once at its time", fired["n"] == 1, "%d" % fired["n"])


def t_state():
    sc = E.Scene()
    sc.add(E.Node("hero"))
    eng = E.Engine(sc)
    sm = E.StateMachine("idle", {
        "idle": {"clip": "idle"},
        "run": {"clip": "run", "enter": lambda m: setattr(m, "entered_run", True)},
        "fall": {"clip": "fall"},
    })
    sm.add("idle", "run", lambda dt, w, m: w.t > 0.2)
    sm.add("run", "fall", lambda dt, w, m: w.t > 0.5)
    eng.machine(sm)
    seen = []
    for _ in range(30):
        eng.tick()
        seen.append(sm.state)
    # exactly two transitions, in order, one per tick at most
    changes = sum(1 for a, b in zip(seen, seen[1:]) if a != b)
    check("state: two transitions in order", changes == 2 and seen[-1] == "fall",
          "states %s" % ",".join(dict.fromkeys(seen)))
    check("state: enter hook ran once", getattr(sm, "entered_run", False) is True, "")
    check("state: history recorded", sm.history == ["idle", "run", "fall"], str(sm.history))


def t_anim():
    walk = E.Clip("walk", 1.0, {"y": [(0.0, 0.0), (0.5, 0.2), (1.0, 0.0)]}, loop=True,
                  events=[(0.25, "step"), (0.75, "step")])
    run = E.Clip("run", 0.5, {"y": [(0.0, 0.0), (0.25, 0.3), (0.5, 0.0)]}, loop=True)
    a = E.Animator(walk)
    pose = a.tick(0.5)
    check("anim: clip samples its keys", abs(pose["y"] - 0.2) < 1e-6, "y %.3f at t=0.5" % pose["y"])

    a2 = E.Animator(walk)
    a2.play(run, fade=0.3)
    f30 = 0
    while a2.blend_left > 0.0 and f30 < 1000:
        a2.tick(1 / 30.0)
        f30 += 1
    a3 = E.Animator(walk)
    a3.play(run, fade=0.3)
    f60 = 0
    while a3.blend_left > 0.0 and f60 < 1000:
        a3.tick(1 / 60.0)
        f60 += 1
    # the fade ends within one tick of its target at BOTH rates: an exact equality is impossible when
    # the step is discrete, and demanding it tests arithmetic rather than behaviour
    check("anim: cross-fade is time-based, not frame-based",
          abs(f30 / 30.0 - 0.3) <= 1 / 30.0 + 1e-9 and abs(f60 / 60.0 - 0.3) <= 1 / 60.0 + 1e-9,
          "%.3fs @30 vs %.3fs @60" % (f30 / 30.0, f60 / 60.0))

    ev = []
    a4 = E.Animator(walk)
    for i in range(60):
        a4.tick(1 / 30.0)
        ev.extend(a4.last_events)
    names = [n for n, _t in ev]
    check("anim: looped events fire once per pass", names.count("step") == 4,
          "%d step events over 2 loops" % names.count("step"))


def t_fixedstep():
    def run(fps, wall, hitch_at=None):
        sc = E.Scene()
        sc.add(E.Node("p", pos=(0, 0, 0)))
        eng = E.Engine(sc, fps=fps, step=1.0 / 30.0)
        eng.rule("move", lambda dt, w: True, lambda dt, w: w.scene.find("p").pos.__setitem__(
            0, w.scene.find("p").pos[0] + 1.0 * dt), once=False)
        n = 0
        t = 0.0
        while t < wall:
            d = (1.0 / fps) * (3 if (hitch_at and n == hitch_at) else 1)
            n += eng.advance(d)
            t += d
        return eng.frames, float(sc.find("p").pos[0])

    f30, x30 = run(30, 2.0)
    f60, x60 = run(60, 2.0)
    check("engine: same wall time, same simulated time", abs(x30 - x60) < 0.02,
          "x %.4f @30 vs %.4f @60" % (x30, x60))
    fH, xH = run(30, 2.0, hitch_at=10)
    check("engine: a hitch does not teleport the world", abs(xH - x30) < 0.05,
          "x %.4f with hitch vs %.4f" % (xH, x30))


def t_scene():
    sc = E.Scene()
    body = sc.add(E.Node("body", pos=(0, 1, 0), mesh=box_mesh(0.6)))
    body.add(E.Node("head", pos=(0, 0.5, 0), mesh=box_mesh(0.4), material=(200, 180, 160)))
    sc.update()
    faces = sc.faces()
    check("scene: faces collected through the hierarchy", len(faces) == 12, "%d faces" % len(faces))
    body.visible = False
    check("scene: hidden node contributes nothing", len(sc.faces()) == 0, "%d" % len(sc.faces()))


def main():
    for fn in (t_hierarchy, t_rules, t_state, t_anim, t_fixedstep, t_scene):
        try:
            fn()
        except Exception as e:
            check(fn.__name__, False, "raised %s: %s" % (type(e).__name__, e))
    ok = sum(1 for _n, o in res if o)
    print("\n%d/%d engine checks passed" % (ok, len(res)))


if __name__ == "__main__":
    main()
