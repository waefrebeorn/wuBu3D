# Loudness of the reference set — measured, not assumed

Measured 2026-11-29 with `ffmpeg -af ebur128=peak=true` on each reference's own audio stream.

| ref | title | integrated | LRA |
|---|---|---|---|
| 16 | We Glitched The System (@Stellan628605) | **−16.7 LUFS** | 2.5 LU |
| 17 | Why Elevators Have Mirrors (@roxisstory) | **−14.1 LUFS** | 1.3 LU |
| 19 | Why Steering Knobs now rare (@Jizelle_patriot) | **−10.6 LUFS** | 1.0 LU |

## What this says

1. **The lane is loud.** −10.6 to −16.7, median around −14. Our films have been mastered at **−16.3 LUFS**
   (the broadcast-ish target carried over from the first encode) — that is at the *quiet* end of the set, and it
   will read as "quiet" in a feed where everything else is −11 to −14.
2. **The lane is flat.** LRA 1.0–2.5 LU means almost no dynamic range: the voice, the music and the effects are
   all inside a couple of LU. Our LRA of 3.8 is twice that, which is why a mix that looks fine on its own sounds
   thin next to these.
3. Loudness and cut rate are not correlated in this set: ref19 is the loudest *and* the slowest-cutting; ref16 is
   the quietest and the fastest.

## New house target

```
loudnorm=I=-13:TP=-1.0:LRA=2
```

−13 sits inside the set (between ref17 and ref19), and LRA 2 matches the reference's flatness. Change it in every
`*_build.py` encode line and re-encode finals; do not re-render frames for a loudness change.

## How to check without guessing

```
ffmpeg -nostats -v info -i out.mp4 -af "ebur128=peak=true" -f null - 2>&1 | grep -A8 Summary
```
