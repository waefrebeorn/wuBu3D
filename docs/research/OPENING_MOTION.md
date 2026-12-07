# Opening motion — descriptive measure (GAPS section H, 2026-12-07)

Source: @Jimosax `2129794309516075152` — films he did not like average ~5x lower frame
difference in the first second; movement from frame one, no dead time.

Tool: `wu_flicker --opening clip.y4m` — raw changed-area (|Δluma| > 28, NO camera
alignment) averaged over the first 24 frame pairs (second 1) and pairs 24–47 (second 2).
**Descriptive only: no exit-code verdict, no threshold.** Per the lane edict, numbers never
judge a frame; this prints a number so a human looks at the strip. Always exits 0.

Measured 2026-12-07 (270x480 renders, frames 0–47):

| film | second 1 | second 2 | eyeball read (4-frame strip, 0.5 s steps) |
|---|---|---|---|
| why | 0.514% | 0.952% | Camera locked off; lead stands still (idle head/eye shift only); the only real motion is background traffic crossing the street behind him. The static-opening pattern the article warns about, softened by traffic + idle. |
| twobit | 7.921% | 5.736% | Lead walks in from frame left and turns front; camera pans and pulls back from ~1 s; second character turns and gestures. Lively opening by the article's standard already. |

Reading: the measure separates the two openings by ~15x and the strips agree with it —
why's first second is a locked portrait with traffic, twobit's is an entrance. If a future
film opens on why's pattern, the fix is staging (entrance, camera move, action in frame
one), not a threshold. Re-measure any new film's first 48 frames with `--opening` before
calling its opening strong.
