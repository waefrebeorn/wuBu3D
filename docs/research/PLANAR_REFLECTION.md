# Planar reflection — CPU design (docs/research)

Status: route-C spike BUILT + gated 2026-12-08 (`tools/planar_probe.c`,
`planar_gate`: 3175 reflection px on / 0 off; reflection eyeballed
 geometrically aligned at the box base, inverted gradient, dimmed blend).
Engine film-pass integration (cast/set AABB list in the toon stage) is the
follow-up. Queue item from the dormant-module audit + GAPS §W.

## What exists

- `wu_depth.depth_planar_reflect(p, plane_y)` — point mirror through y=plane_y
  (fixed point on the plane; the correctness anchor).
- Forward path (`draw_mesh_forward`) and deferred path (`draw_mesh_deferred`)
  both rasterise world-space meshes through `cam_make` cameras. Nothing
  consumes a clip plane today.

## The two routes

### A. Mirrored camera + oblique clip (the GPU-standard way)
Render the scene from a camera mirrored through the plane (eye y flipped,
up vector flipped, winding reversed), with the projection tweaked so the
near plane coincides with the mirror plane (oblique frustum). Composite:
where the floor covers the pixel, show the reflection texel.

- GPU: clean. CPU: our rasteriser has no clip-plane concept; an oblique
  projection matrix can be folded into `cam_make` only with real surgery
  (project() assumes symmetric frustum), and the near-plane clip in
  `clip_near_poly` compares against `RASTER_NEAR_Z` along view-forward —
  an oblique plane is not view-aligned. High risk, high fiddle.

### B. Mirrored geometry + ground-plane rejection (the CPU-sensible way)
Draw the SAME scene a second time with every vertex mirrored through the
plane (y' = 2*plane_y - y) into a MASK/stencil pass, then darken-blend the
floor pixels by the mirrored coverage, modulated by the floor's own shading.

Simplification that fits this engine: reflections only matter on the floor
set pieces and water surfaces, which are FLAT (y = const). So:

1. Render floor into G-buffer as usual (deferred path already gives alb/gwp).
2. Second draw: cast + props only (not the floor), vertices mirrored through
   the floor plane, winding flipped (mirror reverses handedness — backface
   cull would eat everything; draw two-sided or flip triangle order).
3. Per fragment: keep only fragments whose MIRRORED world y is below the
   plane (true by construction for originals above) AND whose screen pixel
   is floor (zb from step 1 is the floor at that pixel — compare mirrored
   fragment depth against floor depth at the pixel: mirrored geometry is
   BEHIND the floor surface along the reflected ray, so a depth test against
   the floor's zb with the mirrored camera...).

The clean formulation without a second camera: reflect the VIEW RAY.
For each floor pixel with world point P (from gwp) and view direction V
(camera→P), the reflected ray R = reflect(V, N_floor) from P hits the scene
above the floor; sampling the scene's colour along R is what a real planar
reflection shows. On CPU with a full G-buffer render available, that is a
raycast per floor pixel — expensive but only over floor pixels, and our
scene is boxes: analytic ray-AABB per box is cheap and exact.

### C. Ray-reflection over the box scene (recommended spike)
- After the deferred shade, for floor pixels (normal ≈ up, y≈plane):
  reflect view dir about (0,1,0) (plus small normal perturbation for water
  ripple), march ray against the scene's box list (cast joints are boxes;
  set pieces are boxes/quads — reuse `mesh_at` quad AABBs or the grasp
  collider registry).
- Hit colour: flat albedo × simple lambert from the frame rig (no second
  render). Miss: sky/fog colour.
- Blend: `out = mix(floor_shaded, refl_colour * refl_strength, fresnel)`.
- Deterministic, no extra raster pass, cost ∝ floor pixels × boxes
  (early-exit on nearest hit; BVH not needed at our box counts).

This is the "other room demo" shape: mirror rooms in demos fake it exactly
this way (reflect geometry, clip by the floor). Route C is the same physics
computed analytically instead of rasterised.

## Spike plan (when CPU is free)

1. `tools/planar_probe.c`: fixed camera over a floor plane with one red box
   above it; reflect rays; output PNG. Pass: red reflection visible in floor,
   geometrically under the box, no smear at grazing angles.
2. Ripple: perturb reflection normal by sin(uv*k + t) for water variant.
3. Freestanding mirror (vertical plane, GAPS §W elevator): same code with
   plane normal parameterised (plane = point + normal, not just y=const).
   `depth_planar_reflect` generalises: p' = p - 2n·(p−q).
4. Gate: `planar_gate` — probe image has reflection-coloured pixels in the
   floor region, control (strength 0) has none; twin-render identical.

## Risks

- Box-list completeness: reflections missing thin geometry (cloth, kerned
  text plates) — acceptable for v1 (cast + set boxes cover the read).
- Grazing-angle precision: reflected ray nearly parallel to floor amplifies
  normal perturbation; clamp perturbation by fresnel.
- Cost at 4K: floor pixels × boxes; cap raycast to floor mask and use the
  tiled shade order so reflection reads stay cache-local.
