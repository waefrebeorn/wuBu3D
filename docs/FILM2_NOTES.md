# NOTE — two bugs that cost this session a render each (film 2)

## 1. Word alignment by forward scan collapses an entire cut

`align_beats` in film 2's first pass walked the transcript forward: "advance until the first authored word
matches, then take the next N words". One beat the ASR wrote differently made the scan jump to the end of the
audio, and every later beat matched *there*. The result: 23 shots over 65 s where shot 5 was **37.34 s** long and
shots 6–22 were all clamped to 0.45 s stubs — a film that was one long take of the stand followed by a
slideshow. The host then refused the whole film (`toon: shot 6 rejected`) because a clamped duration had gone
negative before the clamp.

The fix is a **global alignment**, not a scan: `difflib.SequenceMatcher` over the authored word sequence against
the transcript, then map each beat's index range through the opcodes. It is one pass, it tolerates the words a
transcript spells differently (`lamp` → `lap`, `colours` → `colors`), and the resulting durations came back in
the 1.4–4.7 s band where the cut belongs.

Lesson: a per-item search that can advance without a bound will eventually consume the whole document. If the
items are ordered, align the sequences.

## 2. `tex_quad_uv` does not cull back faces, so "draw both windings" draws one sign twice

The stand card read `TS NIAM` from one side of the counter and `MAIN ST` from the other. Flipping the tile fixed
one camera and broke another; drawing the quad twice with opposite windings changed nothing, because the raster
paints both and the last one wins from every angle.

What works is a **single quad whose winding is chosen from the camera's side of its plane**:

```c
int front = cam->eye.z > c.z;
/* x-decreasing order when the camera is in front, x-increasing when it is behind; and the tile variant
   (st_tex / st_tex2 — built by build_street_sign(px, 1|2)) that reads correctly from that side. */
```

Verified by rendering the frame and reading the sign: `MAIN ST`, upright, from both sides.

## 3. Which tile variant pairs with which side

Found empirically, and worth writing down because it is not derivable from the source: with the quad wound
x-decreasing and the camera in front, the **180°-rotated** tile (`flip == 2`, both axes) reads correctly. The
u-mirrored variant reads correctly from the other side. `build_street_sign` builds both, and `plate_quad` picks.

## 4. Set dressing is not free of the camera

Adding a mailbox, a hydrant, a bench and a bin filled three shots whose lenses sat inside them, and adding four
background citizens put a head in front of a sign. Every new prop needs the shots that pass within a metre of it
re-rendered and read — a wide is not safe just because it was safe before the prop existed.
