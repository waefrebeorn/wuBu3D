# A body outside the frame is not "hidden": the two-shot defect

Measured on twobit, a purpose-built two-hander with A at (0.00, 2.20) and B at (1.62, 2.65):

    autofix shot 1: chose 0 deg, subject 1.00 visible (actor A at u 0.00, worst of 3 sample(s))
    picture:        B's torso and head, no right side, cut by the frame edge

`cast_mask_depth` rasterises a body into a mask. Pixels outside the frame are simply never rasterised, so `seen` counts
only what fits and `seen/hidden` never learns that half the man is missing. The solver's visibility number is therefore
blind to the crop, and a shot that loses its second person scores 1.00.

## What was tried, and what each attempt measured

1. **Score the worst of the two bodies** (`rf_measure`, when `pose_b > 0`). Real change, no effect here: the written
   numbers were `A 0.95 B 1.00` on every sample, because B's crop does not enter either number.
2. **Clamp the two-shot lenses** (`ang` +/-8, `size` <= 0.40) in the document. Still cut: the lens points at A.
3. **`"look"` between the pair.** `filmc` has parsed `"look"` since it was written and honoured it **only for inserts**,
   so a document could not aim a lens at anything else. Now a normal shot's look moves the lens with it (same stand-off,
   same bearing). Emitted and verified: `{0.810f,0.980f,2.420f}`, `cam(0.81,1.57,11.25)` -- the pair's midpoint, 8.8 m
   back, which at 40 deg holds +/-1.8 m at that distance. Both men fit, on paper.
4. **Skip the solver for two-shots** (`toon.c`): it turns the lens around one body and cannot know it lost the other.
   Printed when `WU_RF_DEBUG=1`, not silent.

## Where it stands

The camera row is right and the picture is not, so the rendered framing comes from something other than the row's
`cam`/`look` -- the per-frame camera solve. That is the next thread: either that solve discards the authored look point,
or the frame is being rendered from a different shot's row than the one printed. Both are checkable with
`WU_SHOTDBG=1 ./twobit --from=N --to=N+1` and a pixel at a known screen position.

Until that is closed, the honest statement about twobit is: the palette is authored and measured (SATAVG 11.75 from
10.23), the two bodies are both drawn, and **the second one is clipped on the tight shots**.
