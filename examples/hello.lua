-- hello.lua — a scene built entirely from Lua, driven through the C11 engine's host ABI.
--
--   ./wu3d_host hello.lua /tmp/hello.ppm
--
-- Nothing here knows about C structs: every call crosses the same plain-C boundary a .NET P/Invoke
-- stub would cross (strings, floats, ints, booleans).

wu.light(2.2, 4.0, 2.4, 26.0)
wu.light(-2.4, 2.6, 0.8, 10.0)
wu.fog(0.020, 0.08, 0.42, 0.48, 0.58)

-- floor
wu.prim('box', 'floor', 0, -0.05, -4.0, 6.0, 0.05, 10.0, 96, 94, 100)

-- a character out of primitives, parented so the body carries everything
wu.prim('box',     'body', 0, 1.05, -2.0, 0.26, 0.34, 0.18, 210, 90, 70)
wu.prim('sphere',  'head', 0, 1.05, -2.0, 0.30, 18, 12, 238, 206, 176)
wu.parent('head', 'body')
wu.pos('head', 0, 0.62, 0)

wu.prim('capsule', 'arm_l', 0, 1.05, -2.0, 0.085, 0.20, 12, 210, 90, 70)
wu.parent('arm_l', 'body')
wu.pos('arm_l', -0.34, 0.24, 0)

wu.prim('capsule', 'arm_r', 0, 1.05, -2.0, 0.085, 0.20, 12, 210, 90, 70)
wu.parent('arm_r', 'body')
wu.pos('arm_r', 0.34, 0.24, 0)

wu.prim('capsule', 'leg_l', 0, 1.05, -2.0, 0.095, 0.30, 12, 70, 84, 120)
wu.parent('leg_l', 'body')
wu.pos('leg_l', -0.12, -0.34, 0)

wu.prim('capsule', 'leg_r', 0, 1.05, -2.0, 0.095, 0.30, 12, 70, 84, 120)
wu.parent('leg_r', 'body')
wu.pos('leg_r', 0.12, -0.34, 0)

-- props that exercise the rest of the primitive set
wu.prim('lathe', 'vase', -1.25, 0.0, -2.9, 0.20, 0.14, 0.22, 176, 176, 186)
wu.prim('torus', 'ring', 1.35, 0.42, -3.4, 0.28, 0.075, 18, 220, 186, 96)
wu.prim('cone',  'tree', 1.15, 0.0, -1.6, 0.22, 0.02, 0.22, 120, 190, 150)

-- pose: a walk frame, expressed as script rather than baked geometry
local phase = 0.7
wu.rot('leg_l',  math.sin(phase) * 0.5)
wu.rot('leg_r', -math.sin(phase) * 0.5)
wu.rot('arm_l', -math.sin(phase) * 0.35)
wu.rot('arm_r',  math.sin(phase) * 0.35)
wu.rot('body', 0.06)

print('nodes:', wu.count())
print('head world y:', wu.y('head'))
