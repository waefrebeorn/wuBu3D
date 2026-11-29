# FILM 9 — "Why School Buses Are Yellow"

Source: Wikipedia *School bus yellow* §Origin (accessed 2026-11-29), citing Columbia University's obituary of
Frank W. Cyr and the New York Times ("Why the School Bus Never Comes in Red or Green", Barron, 2013).

## Checked facts

- **April 1939**: **Frank W. Cyr**, a professor at **Teachers College, Columbia University**, organises a
  conference that sets **44 uniform national standards** for American school buses — including the body colour.
- The conference was funded by a **$5,000 grant**; attendees included transportation officials from **all 48
  states**, bus chassis and body manufacturers, and paint experts from **DuPont** and **Pittsburgh Paints**.
- The yellow-orange was chosen because **black lettering on it was most legible in semi-darkness**, because it was
  conspicuous at a distance, and because it was unusual enough to become associated with school buses — so a
  driver reads "children" before reading anything else.
- The colour's official name was **"National School Bus Chrome"** (it was literally chrome yellow pigment, lead
  chromate); it is now **"National School Bus Glossy Yellow"** because the original pigment was toxic.
- Cyr became known as the **"Father of the Yellow School Bus"**.

## The film's line

**Forty-eight states, one professor, five thousand dollars.** The colour was not chosen to be cheerful; it was
chosen because black letters read on it in half-dark, and because no other vehicle was that colour.

## Beats (one-word captions)

1. `Yellow` — "School buses are yellow for one reason, and it is not cheerfulness."
2. `1939` — "April 1939. A professor at Columbia calls a conference."
3. `Cyr` — "Frank Cyr. Teachers College."
4. `Five` — "It was funded by a five thousand dollar grant."
5. `FortyEight` — "Officials from all forty-eight states came."
6. `Paint` — "DuPont and Pittsburgh Paints sent the paint experts."
7. `Standards` — "They wrote forty-four standards. One of them was the colour."
8. `Dark` — "Black letters read best on that yellow in half-dark."
9. `Distance` — "It is conspicuous a long way off."
10. `Only` — "And no other vehicle is that colour, so it means one thing."
11. `Chrome` — "It was called National School Bus Chrome. It was lead chromate."
12. `Lead` — "The pigment was toxic, so the paint changed. The colour stayed."
13. `Father` — "They called Cyr the father of the yellow school bus."

## Staging

- The proof is **legibility**: the same black lettering on red, green and yellow, and only the yellow one readable
  in a dimmed shot. That needs a **bus body** prop the engine does not have: a long yellow box, a black window
  band, wheels from `disc_quads_v`, and a `SCHOOL BUS` plate.
- The 1939 beat wants **48 small state blocks** on a table (a grid of boxes) — cheap and it reads instantly as
  "every state".
- The lead-chromate beat is a **paint tin** (a small cylinder) with `CHROME YELLOW` on it.

## Engine additions

- `mk_bus()` built from `box_quads` + `disc_quads_v` wheels, with a `film_set_bus_colour(int)` so the same coach
  can be painted red / green / yellow for the legibility test.
- `film_set_bus(int on)` gate like the covers and the sign.

## Known defect (2026-11-29 22:05) — parked, not shipped

The script is built and passes the gate (`54.24 s, 1627 frames, 113 captions`), the binary compiles, and the three
cycled set-ups show the coach in yellow, red and green. But **the road renders pale in this film** and the frame
reads as a white field with a talking head.

Measured, not guessed: sampling a 20x20 patch of "ground" at frame 700 gives **RGB 157,176,199**, and the sky at the
same frame gives **151,180,213** — the ground is within a few counts of the sky. It is *geometry*, not a hole: the
narrator's shadow lands on it, and shadows only land on drawn surfaces. So the road quad is rasterised with a light
tint rather than asphalt.

What has been ruled out, each by a probe frame:

| ruled out | how |
|---|---|
| the crosswalk patch covering the road | `g_crosswalk` defaulted 1 → 0; the pale field stayed |
| the pavement being the foreground | camera moved onto the road at z = -6.50; the pale field stayed |
| the road being culled as a sliver at grazing angles | road split into 12 strips of 1.54 m; unchanged |
| a general lightness change in the set | `film8` compiles the same `film_street.c` and its *shallow* shot is dark |

What differs between the two films that share the code: `film9_script.h` defines **`TOON_HAS_BUS 1`** and
`film8_script.h` defines `TOON_HAS_CENTRE 1`. The next pass should start there: comment out the `film_street_bus`
call and re-probe frame 700. If the ground turns dark, the bus's six-sided box (drawn `two_sided`, underside at
y = 0.0, directly over the road at y = 0.01) is writing over the road, and the fix is to lift the coach's body or
skip its bottom face.

## Open bug (2026-11-30) — the near ground renders at the clear colour

Character stands on a flat pale-lavender field. Measured, per-quad, with `WU_ROAD_DEBUG=1`:

```
road:  9/12 strips wrote   eye=(-0.23,1.57,-0.29)
walkN: 0/6  tiles wrote    eye_z=-0.29
```

- The yellow centre line at `y = 0.012` **does** render, and the far road (under the buildings) renders dark.
- Every pavement tile returns 0, including the tile at `z = -0.80..-1.61` that lies wholly in front of the eye at
  `z = -0.29`.
- `tex_quad_uv` has no near clipping: it rejects a whole triangle if **any** corner has view `z <= 0.05`.
- Ruled out so far: albedo (0.12 → 0.02 → 0.016 changes nothing at the sampled pixels); grazing specular (clamped
  `ndotv` to 0.12, frame unchanged); the generic floor strips (already gated off for street sets); plane height
  (0.14 → 0.22 unchanged).

Next probe should print, inside `tex_quad_uv`, the four view-space `z` values and the projected screen bounds for
one road strip and one pavement tile in the same frame. That distinguishes "rejected by the eye-plane test" from
"rasterised but never wins the depth test", which is the fork this session did not resolve.
