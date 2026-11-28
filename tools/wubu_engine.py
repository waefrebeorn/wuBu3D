"""wubu_engine — the standard layer: scene graph, fixed-step game logic, animation, one render call.

Everything below is deliberately boring. A cartoon engine fails in production for boring reasons: a
transform applied twice, a trigger firing every frame instead of once, an animation that blends at the
wrong rate, a tick that varies with the wall clock so the same input plays differently on a faster
machine. This module makes those four things testable and then does not do them.

    scene  — nodes with local transforms, parented, world matrices recomputed per tick
    logic  — rules (condition -> action, fire once), timers, state machines with transitions
    anim   — clip sampling, cross-fade, additive layer, root motion, event tracks
    engine — fixed timestep accumulator, one update, one render

The render path is the existing shaded_batch; this layer only decides WHAT to draw and WHERE.
"""

import math

import numpy as np

import render_shaded as RS


# ---------------------------------------------------------------- transforms

def trs(pos=(0, 0, 0), rot_y=0.0, scale=1.0):
    """A 4x4 transform. Rotation about Y only: that is the axis a character turns on."""
    c, s = math.cos(rot_y), math.sin(rot_y)
    m = np.eye(4, dtype=np.float32)
    m[0, 0] = c * scale
    m[0, 2] = s * scale
    m[2, 0] = -s * scale
    m[2, 2] = c * scale
    m[1, 1] = scale
    m[0, 3], m[1, 3], m[2, 3] = pos
    return m


def xform(m, p):
    q = np.asarray(p, np.float32)
    out = q @ m[:3, :3].T + m[:3, 3]
    return out


class Node:
    """A scene node. Children inherit the parent's world matrix; nothing else is inherited."""

    def __init__(self, name="node", pos=(0, 0, 0), rot_y=0.0, scale=1.0, mesh=None,
                 material=(150, 150, 150), parent=None):
        self.name = name
        self.pos = np.array(pos, np.float32)
        self.rot_y = float(rot_y)
        self.scale = float(scale)
        self.mesh = mesh or []             # list of quads in LOCAL space
        self.material = material
        self.parent = None
        self.children = []
        self.world = np.eye(4, dtype=np.float32)
        self.visible = True
        if parent is not None:
            parent.add(self)

    def add(self, child):
        if child.parent is not None:
            child.parent.children.remove(child)
        child.parent = self
        self.children.append(child)
        return child

    def local(self):
        return trs(self.pos, self.rot_y, self.scale)

    def update(self, parent_world=None):
        base = parent_world if parent_world is not None else np.eye(4, dtype=np.float32)
        self.world = base @ self.local()
        for c in self.children:
            c.update(self.world)

    def world_pos(self):
        return self.world[:3, 3].copy()

    def faces(self):
        """Local quads -> world quads, for the renderer."""
        if not self.mesh or not self.visible:
            return []
        R = self.world[:3, :3]
        t = self.world[:3, 3]
        out = []
        for q in self.mesh:
            w = [tuple((np.asarray(p, np.float32) @ R.T + t).tolist()) for p in q]
            out.append((w, self.material, {"n": None}))
        return out


# ---------------------------------------------------------------- game logic

class Rule:
    """condition -> action, fired ONCE per continuous true span.

    A rule that fires every frame is the single most common cartoon-engine bug: a door opens 60 times
    a second, a sound restarts, a counter runs away. `fire_once` is the default.
    """

    def __init__(self, name, when, then, fire_once=True):
        self.name = name
        self.when = when
        self.then = then
        self.fire_once = fire_once
        self._was = False
        self.fires = 0

    def tick(self, dt, world):
        now = bool(self.when(dt, world))
        if now and (not self._was or not self.fire_once):
            self.then(dt, world)
            self.fires += 1
        self._was = now
        return now


class Timer:
    def __init__(self, seconds, action, repeat=False):
        self.left = float(seconds)
        self.period = float(seconds)
        self.action = action
        self.repeat = repeat
        self.done = False

    def tick(self, dt, world):
        if self.done:
            return
        self.left -= dt
        if self.left <= 0.0:
            self.action(dt, world)
            if self.repeat:
                self.left += self.period
            else:
                self.done = True


class StateMachine:
    """Named states, transitions with a guard, and an enter/exit hook.

    Transitions are checked in order and only one fires per tick — two simultaneous transitions is how
    a character ends up in a state whose clip it never blended into.
    """

    def __init__(self, initial, states):
        self.state = initial
        self.states = states            # name -> dict(enter=fn, exit=fn, update=fn, clip=name)
        self.transitions = []           # (from, to, guard, action)
        self.t = 0.0
        self.history = [initial]
        self._enter(initial)

    def _enter(self, name):
        st = self.states.get(name, {})
        self.t = 0.0
        if st.get("enter"):
            st["enter"](self)

    def _exit(self, name):
        st = self.states.get(name, {})
        if st.get("exit"):
            st["exit"](self)

    def add(self, src, dst, guard, action=None):
        self.transitions.append((src, dst, guard, action))

    def tick(self, dt, world):
        for (src, dst, guard, action) in self.transitions:
            if src != self.state and src != "*":
                continue
            if guard(dt, world, self):
                self._exit(self.state)
                if action:
                    action(dt, world, self)
                self.state = dst
                self.history.append(dst)
                self._enter(dst)
                break
        self.t += dt
        st = self.states.get(self.state, {})
        if st.get("update"):
            st["update"](dt, world, self)
        return self.state


# ---------------------------------------------------------------- animation

class Clip:
    """Keyframed channels: {channel: [(time, value), ...]} sampled with linear interpolation."""

    def __init__(self, name, length, channels, loop=True, events=()):
        self.name = name
        self.length = float(length)
        self.channels = {k: sorted(v) for k, v in channels.items()}
        self.loop = loop
        self.events = sorted(events)          # (time, name)
        self._fired = set()

    def sample(self, t):
        tt = t % self.length if self.loop and self.length > 0 else min(t, self.length)
        out = {}
        for ch, keys in self.channels.items():
            if not keys:
                continue
            if tt <= keys[0][0]:
                out[ch] = keys[0][1]
                continue
            if tt >= keys[-1][0]:
                out[ch] = keys[-1][1]
                continue
            for i in range(len(keys) - 1):
                t0, v0 = keys[i]
                t1, v1 = keys[i + 1]
                if t0 <= tt <= t1:
                    u = (tt - t0) / max(1e-9, t1 - t0)
                    out[ch] = v0 + (v1 - v0) * u
                    break
        return out

    def events_between(self, t0, t1):
        """Events in (t0, t1] by ABSOLUTE time, so a looping clip fires each marker exactly once per
        pass with no bookkeeping. Modular arithmetic with a dedupe set dropped half the events."""
        out = []
        span = self.length
        if span <= 0.0 or t1 <= t0:
            return out
        k0 = int(math.floor(t0 / span))
        k1 = int(math.floor(t1 / span))
        for (et, name) in self.events:
            for k in range(k0, k1 + 1):
                at = k * span + et
                if t0 < at <= t1:
                    out.append((name, et))
        return out


class Animator:
    """Holds the current clip, blends between two, and can carry an additive layer.

    The blend weight is in SECONDS of cross-fade, not a per-frame lerp: a per-frame lerp makes the
    transition speed depend on the frame rate, which is exactly the bug a fixed step exists to avoid.
    """

    def __init__(self, clip=None, speed=1.0):
        self.clip = clip
        self.time = 0.0
        self.speed = float(speed)
        self.prev = None
        self.prev_time = 0.0
        self.blend_left = 0.0
        self.blend_total = 0.0
        self.additive = None
        self.add_weight = 0.0
        self.last_events = []

    def play(self, clip, fade=0.0):
        if clip is self.clip:
            return
        self.prev, self.prev_time = self.clip, self.time
        self.clip, self.time = clip, 0.0
        self.blend_left = self.blend_total = max(0.0, float(fade))

    def tick(self, dt):
        if self.clip is None:
            return {}
        self.time += dt * self.speed
        if self.blend_left > 0.0:
            self.blend_left = max(0.0, self.blend_left - dt)
            self.prev_time += dt * self.speed
        a = self.clip.sample(self.time)
        if self.prev is not None and self.blend_left > 0.0 and self.blend_total > 0.0:
            w = self.blend_left / self.blend_total
            b = self.prev.sample(self.prev_time)
            for k in a:
                if k in b:
                    a[k] = a[k] * (1.0 - w) + b[k] * w
        elif self.blend_left <= 0.0:
            self.prev = None
        if self.additive is not None and self.add_weight > 0.0:
            add = self.additive.sample(self.time)
            for k, v in add.items():
                if k in a:
                    a[k] = a[k] + v * self.add_weight
        t0 = self.time - dt * self.speed
        self.last_events = self.clip.events_between(t0, self.time)
        return a


# ---------------------------------------------------------------- engine

class Engine:
    """Fixed-step world: logic and animation advance at a fixed dt, rendering happens once per frame.

    A cartoon engine with a variable timestep plays the same shot differently on a faster machine.
    Everything downstream of `tick` is quantised, so a render on twos is reproducible frame for frame.
    """

    def __init__(self, scene, fps=30.0, step=1.0 / 30.0):
        self.scene = scene
        self.fps = fps
        self.step = step
        self.t = 0.0
        self.frames = 0
        self._acc = 0.0
        self.rules = []
        self.timers = []
        self.machines = []
        self.animators = {}
        self.log = []

    def rule(self, name, when, then, once=True):
        r = Rule(name, when, then, once)
        self.rules.append(r)
        return r

    def timer(self, seconds, action, repeat=False):
        t = Timer(seconds, action, repeat)
        self.timers.append(t)
        return t

    def machine(self, m):
        self.machines.append(m)
        return m

    def animator(self, node, anim):
        self.animators[node.name] = anim
        return anim

    def tick(self):
        world = self
        for r in self.rules:
            r.tick(self.step, world)
        for t in list(self.timers):
            t.tick(self.step, world)
        self.timers = [t for t in self.timers if not t.done]
        for m in self.machines:
            m.tick(self.step, world)
        for name, a in self.animators.items():
            pose = a.tick(self.step)
            node = self.scene.find(name)
            if node is None:
                continue
            if "y" in pose:
                node.pos[1] = pose["y"]
            if "rot_y" in pose:
                node.rot_y = pose["rot_y"]
            if "z" in pose:
                node.pos[2] = pose["z"]
            if "x" in pose:
                node.pos[0] = pose["x"]
            if "scale" in pose:
                node.scale = pose["scale"]
        self.scene.update()
        self.t += self.step
        self.frames += 1
        return self.t

    def advance(self, wall_dt, max_steps=8):
        """Turn wall time into whole fixed steps. Returns how many ran, so a test can assert the
        accumulator never runs away after a hitch."""
        self._acc += wall_dt
        n = 0
        while self._acc >= self.step and n < max_steps:
            self.tick()
            self._acc -= self.step
            n += 1
        if self._acc > self.step * max_steps:
            self._acc = 0.0                    # drop the backlog instead of spiralling
        return n


class Scene:
    def __init__(self):
        self.roots = []
        self._by_name = {}

    def add(self, node, parent=None):
        if parent is not None:
            parent.add(node)
        else:
            self.roots.append(node)
        self._by_name[node.name] = node
        return node

    def find(self, name):
        """Walk the tree, not just the root index: a child added with parent.add() is not in the
        registry, and find() returning None for a node that clearly exists is a very slow bug to spot."""
        if name in self._by_name:
            return self._by_name[name]
        for r in self.roots:
            stack = [r]
            while stack:
                n = stack.pop()
                if n.name == name:
                    self._by_name[name] = n
                    return n
                stack.extend(n.children)
        return None

    def update(self):
        for r in self.roots:
            r.update()

    def faces(self):
        out = []
        for r in self.roots:
            out.extend(r._collect())
        return out

    def flat(self):
        out = []

        def walk(n):
            out.append(n)
            for c in n.children:
                walk(c)
        for r in self.roots:
            walk(r)
        return out


def _collect(self):
    # visibility inherits: hiding a limb hides what is attached to it, which is what a scene graph
    # is for. Without this a "hidden" character still renders its children.
    if not self.visible:
        return []
    out = self.faces()
    for c in self.children:
        out.extend(c._collect())
    return out


Node._collect = _collect
