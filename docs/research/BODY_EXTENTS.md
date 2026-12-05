# The torso was twice as wide as every comment believed

## What the frames showed
Both men rendered as wide slabs with a head on top, arms either buried or hanging in space, and two orange hands floating
beside them. The reference characters are narrow-bodied blocks with arms that touch the shoulder and hang to the hip.

## Root cause: half-extents passed as full width
`mk_torso(m, c, half, ...)` builds a box from `c ± half`, so its third argument is a HALF-extent. The call passed
`v3(1.85f * hd, ...)` under a comment that says *"the shirt is full width top to hem ... 1.85 hd wide"*. Full width and
half-extent were the same number, so the shirt came out **3.70 hd wide — exactly double what it was authored as**.

Every arm offset in the file (3.14, 2.98, 2.90, 2.62, 2.45, 2.24, 2.15, 1.45) was then tuned against a face plane that
was twice as far out as the author believed. That is why they alternate between "wings" (arm in space) and "nobody has
arms" (arm inside the body) and why nine numbers never converged: the value was being measured against the wrong surface
each time, not against a slightly different one.

## Second bug, introduced while fixing the first
The arm's centre was rewritten as `0.925f * hd + arad` — the bare offset, with no `o.x` and no `s2` side sign — so both
arms of every character were drawn at one world point roughly a metre off the man. The result looks exactly like a
missing-arm bug: clean torso, two hands in the air. The centre is `o.x + (float)s2 * (0.925f * hd + hd * 0.58f)`.

## The fix
- Torso half-extents: `v3(0.925f * hd, tst, 0.5f * hd + 0.006f * u)` → shirt 1.85 hd wide, ~1 hd deep.
- Arm centre: `o.x + s2 * (0.925f * hd + arad)` — the inner face exactly meets the shirt's side face, so the arm is
  attached at the shoulder and still separate in silhouette.
- Sleeve value split is a single uniform factor on R, G and B (82%), so the sleeve keeps the shirt's hue exactly and
  differs only in value. Three different multipliers was a hue rotation (blue sleeve came out pink); no multiplier at all
  dissolved the arm into the body.
- Arm height stays `ahh + arad` (0.25 u half-height): shoulder 1.42 down to 0.92, hands where the mitts already are.

## Rule
When a number in this file is tuned against a surface, read the function that builds that surface first and check whether
its argument is a half-extent or a full one. Nine blind re-tunings of the arm offset were nine experiments run against a
wrong premise.
