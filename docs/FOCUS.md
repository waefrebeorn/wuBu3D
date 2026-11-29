# FOCUS — the shot's depth of field, and the three things that had to be true to ship it

`src/wu_dof.c` was correct and uncalled for the whole life of the film lane. This is what wiring it actually took,
what the numbers are, and the two places the obvious wiring is wrong.

## The pass that already existed

Three fixed-radius box blurs of the colour buffer (2, 5, 11 px at the default ladder), composited per pixel by a circle
of confusion read from the depth buffer:

    coc = clamp(|z - focus_z| / band)      radius = lerp between the two nearest rungs

`wu_test_dof_26` holds it: on a 240x240 frame with two striped cards, the card on the focal plane keeps its stripe
contrast and the card four metres in front loses 45% of its squared-gradient energy. The composite is driven by each
pixel's OWN CoC, so a blurred foreground cannot bleed backwards into a sharp background — there is no halo term to
tune, which is the property that makes an early-out safe.

## Three things that had to be true

**1. Off has to be a byte no-op.** Every baseline hash in this repo (lua_gate, street_gate, flags_gate, the demo md5)
was taken on a renderer with no focus pass at all. The record's `dof` field is zero in every record written before it
existed, `film_light_dof()` answers 0 for a zeroed record, and the pass is then not called. `make dof_gate` renders
frame 30 with `--dof=2:400` — a band so wide nothing in an interior can reach full blur — and gets the frame back
**byte-identical** (`0ffaa2d2…`), with the pass reporting **0 of 110,592 px** rewritten. That 0 is the early-out
(`coc * max_radius < 0.75`), and it is the reason the pass can sit in front of every frame without a flag guarding it.

**2. Focus has to land in the right place in the chain.** `film_finish` runs it FIRST: before dust, before FXAA, before
the grade and LUT, and long before the caption. Depth of field is what the LENS did, so anti-aliasing a defocused
shoulder is a double edge, and type that was laid on a finished picture has to stay crisp — the demo shipped this order
first and the caption is drawn last for the same reason.

**3. The plane must be a parameter, not a switch.** Frame 130 with `--dof=2:0.8` differs from the sharp frame in
**88,229 px** (max 57 levels); with `--dof=12:0.8`, on the same band, the two focal planes differ from each other in
**6,742 px** (max 29). A flag that blurred everything would pass a "differs from baseline" check and fail this one.

## Two numbers, and why

`--dof=<metres>[:<band>]`. The band is "metres from the focal plane to fully blurred" and defaults to `0.6 × focus`:
a 0.6 m band at 1 m and a 3.6 m band at 6 m read as the same amount of falloff, which is roughly what a fast lens does
and is what a shot list means by "shallow". The second number exists because a GATE that compares two focal planes has
to hold the falloff fixed while the plane moves — otherwise the two pictures differ in two ways at once and the
comparison proves nothing.

The record route and the flag route are the same lens, and the gate proves it by rendering both:
`examples/film.lua` with `dof = 1, dof_focus = 2, dof_band = 0.8` on every shot and `--dof=2:0.8` produce the same
bytes (`2d85bf80…`).

## What a frame with sky can and cannot say

`dof_coc` returns 1.0 where the depth buffer is still at the far plane: the sky is at infinity, so it is always fully
blurred — that is the correct answer, and it is deliberate. It also means a frame with sky in it can never report "0 of
N px defocused", so the no-op claim above is made on an interior (frame 30) and the gate says which frame and why. A
gate that picked a frame with sky and called the difference a bug would be measuring the sky.
