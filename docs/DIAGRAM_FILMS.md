# Diagram films — the rules that cost a day to learn

Two films so far: `tools/mathfilm.c` (golden decomposition) and `tools/nestfilm.c` (WuBu nesting).
Both link `tools/wu_type.h`, which is the shared drawing kit: supersampled buffer, strokes, arcs,
Anton captions, baked monospace, and the box filter that produces the anti-aliasing.

## Sequence

1. Write the narration first. Synthesise it, measure it with `ffprobe`, and set every scene boundary
   to the measured end of its line. Guessed timings always drift.
2. Build stills at the scene midpoints and look at them. Not at the numbers — at the picture.
3. Render the segment, encode, re-extract frames, look again. The encode is part of the look.

## Drawing

- **`arc()` segments follow arc length.** A fixed 40-segment circle of radius 300 is a visible 30-gon.
  The eye finds the flat spots before it finds the shape, which is fatal in a film about curvature.
- **Text on a circle is unreadable.** Put a legend at the margin instead of riding labels on strokes.
- **Minimum type size is 11 px** in a 720x1280 frame. At 9 px the mono face stops being text.
- **Supersample at 2 and box-filter down.** Rendering the frame at 2x and averaging 2x2 is what makes
  thin strokes survive h264 at crf 19.

## The golden spiral: three constructions that do not work

1. Arcs of radius `side/2` centred on square corners — disconnected thimbles.
2. Arcs of radius `side` chained corner to corner, chosen by collinear centres — continuous endpoints,
   but the tangent flips at every join, so it renders as a four-lobed clover with cusps.
3. **There is no smooth arc chain at all.** Brute-forcing all 4^8 corner choices with a tangency test
   (`dot(t1,t2) > 0.995` at each join) returns **zero** valid chains. The construction as usually drawn
   in textbooks cannot be assembled from quarter circles of radius = side.

What works is the object the squares encode: `r(θ) = r0 · φ^(-2θ/π)`, with the centre fixed by requiring
that the shared corner `P0` maps to the next shared corner `P1` under a quarter turn plus a scale of `1/φ`:

    P1 - E = (1/φ)·R(90°)·(P0 - E)   =>   E = (P1 - k·R·P0)·(I - k·R)^-1

Fitted from every consecutive pair of shared corners, that eye lands on the same point to 0.1 px — which
is the check that it is the right construction. Use the *shared* corners, not the outer corner of the
first square: the outer corner solves the same equation and gives an eye that traps every inner turn
inside square 0.

Sweep in +θ. The mirrored solution also satisfies the equation and bulges the first quarter turn outside
the frame. Both are exact; only one is the spiral.

## Encoding

    ffmpeg -i film.y4m -i vo/l0.wav … -filter_complex "adelay=…,amix=inputs=N:normalize=0,loudnorm=I=-16:TP=-1.5:LRA=11,apad" \
           -map 0:v -map "[aout]" -t SECONDS -c:v libx264 -preset slow -crf 19 -pix_fmt yuv420p -c:a aac -b:a 128k -movflags +faststart

`normalize=0` matters: the default mix normalises by input count and drops the voice by 8 dB.
