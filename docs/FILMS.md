# The film ledger — what exists, what it measured, what it taught

Every film below was rendered by this engine (C, `tools/toon.c` + a generated script header) and encoded with
`tools/encode.sh`. "Decode-clean" means `ffmpeg -f null -` over the whole file with no error.

| # | film | set | length | frames | audio | state | file |
|---|---|---|---|---|---|---|---|
| 1 | THE ROOM (metafiction) | STAGE | 47.13 s | 1414 | −16 | shipped | `renders/one_cartoon.mp4` |
| 2 | MAIN ST (NPC story) | CITY | 42.47 s | 1274 | −16.4 LUFS | shipped | `renders/main_st.mp4` |
| 3 | NPC ROUTE (wrong route) | CITY | 59.73 s | 1792 | −16 | shipped | `renders/npc_route.mp4` |
| 4 | Why Traffic Lights Are Red, Amber, Green | RAIL + CITY | 58.27 s | 1748 | −14.0 LUFS | v2 shipped (one-word captions); v3 queued (ballast fix) | `renders/why_red_amber.mp4` |
| 5 | Why Manhole Covers Are Round | CITY | 43.43 s | 1303 | −13.7 LUFS | shipped; v5 queued (presenter-beat headroom) | `renders/manhole_round.mp4` |
| 6 | Why Stop Signs Are Eight-Sided | CITY | 46.57 s | 1397 | −16 | shipped (fog pre-fix) | `renders/stopsign_eight.mp4` |
| 7 | Why Hydrants Are Different Colours | CITY | 50.00 s | 1500 | −14.0 LUFS | shipped; v3 rendering (headroom) | `renders/hydrant_colours.mp4` |
| 8 | Who Painted The First Centre Line | CITY | 57.34 s | 1720 | −13 target | queued, script + binary built and probed | `renders/centreline.mp4` |
| 9 | Why School Buses Are Yellow | CITY | — | — | — | doc only (`FILM9_BUSYELLOW.md`), needs a bus prop | — |
| 10 | Why Crosswalks Have Stripes | CITY | — | — | — | doc + generator + `film_set_crosswalk` written, not yet built | — |

## Known-flaw list (pick these up first)

**Resume the queue with one command** (it renders and encodes serially, and continues a partial y4m from its last
complete frame):

```
cd /opt/data/work/wubu3d && tools/render_queue.sh film7 film5 film8 why
```

The queue was stopped deliberately, not crashed: the host was giving the single-threaded renderer 0.02–0.25 cores
because another tenant was running its own gate renders, so ~12 frames per ten minutes was all the progress
available. A partial y4m for film 7 (107 complete frames) is on disk and will be resumed, not restarted.

- **Films 5 and 7**: the presenter's head is cropped at the frame edge on the beats where he stands beside the
  object. Fix is a raised lens (1.46 m looking at 0.60 m) plus standing him 3.2 m out; both generators carry the
  change, the renders are queued.
- **Film 6**: rendered before the fog was halved (`fogd 0.018 → 0.009`), so its road reads pale at grazing angles.
  Re-encode needs a re-render, not a re-mux.
- **Film 4**: the "IN 1917" beat has the locomotive parked in front of the lens; `tx=12` in `why_build.py` puts it
  there. Change to `tx=-20` and the tag reads against the signal instead of a black slab.
- **Nothing has prop glow yet.** `film_post` has a global bloom; ref 19 aims a warm ring at the object being named.
  That is the next real craft upgrade.

## What each film added to the engine

1. **THE ROOM** — the frame host itself, captions after the tonemap, the 9-column ground split.
2. **MAIN ST** — `WU_SET_CITY`, name tags, the system panel, the glitch, `TOON_SCRIPT_FILE` so one host renders
   many films.
3. **NPC ROUTE** — `film_set_car`, `film_set_stand`, the tag that changes when a name is deleted, crowd NPCs.
4. **TRAFFIC LIGHTS** — `WU_SET_RAIL` (ballast, sleepers, signal with per-shot lamp state, a train that can be
   drawn twice), dusk rig, `film_set_lamp` / `film_set_train`.
5. **MANHOLE** — `disc_quads` / `ring_quads` (the first round props), `film_set_cover`, `plate_quad` that reads its
   sign from whichever side the camera is on, and the road-above-strips fix that un-blanked every close ground
   shot in the project.
6. **STOP SIGNS** — `disc_quads_v` (upright discs: signs, wheels, clocks), `film_set_signmode` with four shapes.
7. **HYDRANTS** — `film_set_hydrant(body, cap)`, six body presets and four cap presets from NFPA 291.
8. **CENTRE LINE** — `film_set_centre(mode)` (none / white / black / yellow), which is the film's argument.

## The five lessons that cost the most

1. **The ground was never the exposure.** The generic 9-column strips are drawn at `y = 0` before the set branch,
   so a set's own road at `y = 0` loses the depth test and never appears — the "blown white pavement" in films 2,
   5 and 6 was the strips' white tile. Road now at `y = 0.01`.
2. **A forward-scanning aligner eats a film.** One beat the ASR spells differently sent 19 beats to the end of the
   audio; shot 5 became 37 s and shots 6–22 became 0.45 s stubs. `difflib.SequenceMatcher` over the whole
   narration fixed it.
3. **Author a distance class, not a camera position.** Hand-written `cam`/`look` triples crop heads and fill the
   frame with pavement. `framing_cam`'s 1.92 m subject / 1.55 m eye constants place the lens correctly.
4. **Signage mirrors per camera side, and `tex_quad_uv` does not cull back faces.** Drawing both windings draws
   one sign twice; pick the winding from the camera's side of the plane (`plate_quad`).
5. **"frame N failed" is usually ENOSPC.** A 540x960 y4m is ~1.5 MB per frame; two films at once filled the
   volume and the host reported a render failure. One y4m on disk at a time.

## Measured targets the films are held to

- canvas 540x960 at 30 fps (refs 16–19 are 9:16);
- −13 LUFS / TP −1.0 / LRA 2 (`docs/AUDIO_LOUDNESS.md`, from three measured references);
- one word per caption in the WHY lane, 2–3 word chunks in the story lane;
- mean shot 3.0–3.5 s with at least one hold over 6 s.

## Film 9 and 10 — production state (2026-11-30)

| film | script | binary | render |
|---|---|---|---|
| 9 Why School Buses Are Yellow | 54.24 s, 1627 frames, 32 captions | clean | re-rendering after the rig/light/grade rebuild |
| 10 Crosswalk (stripes, 1934 beacons) | built, gate clean | clean | queued behind film 9 — first render |

Both now run on the same build: canonical rig, checked cloth front, no cast in the shadow map, planar contact shadow
at road height, warm daylight grade, bloom threshold 0.92.

What changed for these two films specifically, after ref 20 and ref 21 were studied:

- **the cast is the platform's canonical rig** — one box per limb, flush, torso 2x2x1, head 2 studs wide;
- **the shirt front is printed** — `mk_torso` pushes a 6x5 grid of abutting quads in two shades, so cloth reads as
  check without a texture pipeline and without a single coplanar overlap;
- **the grade is warm** — lift/gamma/gain on linear (cool shadow lift, warm highlights, +16% saturation) applied in
  `film_post_frame`; every earlier street frame was neutral, which reads as grey-blue;
- **bloom is thresholded** — 0.92 with strength 0.38, because a low threshold let the pale sky emit and bled a bright
  row into every dark shape beneath it.

## Delivered set — QC after the 2026-11-30 rebuild

`tools/qc_films.sh renders/*.mp4` on every delivered film. DRIFT is video-duration minus audio-duration; FREEZE is
the longest `freezedetect` run at n=0.003/d=1.0; FIRST is mean luma of the opening 15 frames.

| film | len | drift | freeze | first | note |
|---|---|---|---|---|---|
| main_st.mp4 | 42.47 | 0.00 | 0 | 103 | opens bright |
| npc_route.mp4 | 59.73 | 0.00 | 0 | 83 | |
| why_red_amber.mp4 | 58.27 | 0.01 | 0 | 92 | one-word captions, daylight hook |
| manhole_round.mp4 | 43.43 | 0.00 | 0 | 50 | |
| stopsign_eight.mp4 | 46.57 | 0.01 | 0 | 97 | |
| hydrant_colours.mp4 | 50.00 | 0.01 | 0 | 62 | three cycled set-ups |
| one_cartoon.mp4 | 47.13 | 0.01 | 1.03 | 56 | |
| bus_yellow.mp4 | 54.23 | 0.01 | 3.33 | 65 | checked cloth, warm grade, gain 1.28 |
| crosswalk_stripes.mp4 | 52.03 | 0.01 | 1.13 | 50 | stripes above the road, three set-ups |

Freeze is the one number still moving: 0 on the older films, 3.3 s on the bus film where an object-only setup holds
on the coach flank. A held object shot is legitimate, but 3.3 s is above the lane's 0.5-0.8 s insert length and
should be cut down on the next pass by cycling the set-up more tightly.
