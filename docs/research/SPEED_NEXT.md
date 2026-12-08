# Speed next — bloom pyramid + fog exp LUT

Researched 2026-12-08 (during check22; baselines to re-measure after it
lands, with tiling/f16/hive/LUT already in). Prior profile (film2 0-29,
pre-LUT): post 72-237 ms/f, shade 36-233, set 87-328. The sRGB decode LUT
landed since; `WU_NO_BLOOM=1` measured post dropping to 48-149 ms, so
bloom is the largest remaining post cost.

## Lever 1: quarter-resolution bloom pyramid

Standard practice (Frostbite/dual-Kawase writeups; Amnetic bloom wiki:
"half or quarter res is almost always the right call... you rarely see the
difference, and you save a lot of fill rate"; cost scales with
scale^2 x levels):

Current: `bloom()` in src/wu_post.c — threshold 0.92, strength 0.38,
radius 10 separable blur at full resolution (540x960 = 518k px/pass/tap).

New: threshold + extract at full res into a quarter-res buffer
(135x240), separable blur radius ~3 there (= radius 12 full-res
equivalent), bilinear upsample-add. Pass cost drops ~16x on the blur;
extract/downsample is one cheap pass.

Acceptance: WU_PROF post phase before/after on film2 frames 0-29;
regress exact-hash will move (deliberate re-bless) with dhash-distance
0/64 per frame and vision A/B of a bloom-heavy frame (street lamps);
flags_gate/street_gate FP-tolerance behaviour unchanged in kind.

Risk: bright-point shimmer at quarter res when radius is small relative
to texel (Frostbite notes small blurs shimmer at low res). Mitigation:
radius 3 at quarter res ~= 12 px full-res, above the shimmer regime for
our strength 0.38; verify by eye on lamp frames + flicker gate.

## Lever 2: fog exp via existing exp LUT

`shade_fog_amount` (src/wu_shade.c) calls expf twice per shaded pixel
(height falloff + depth), while `g_exp_lut` already exists for another
path. Route fog through a clamped-range table: exp(-x) for x in [0, 16]
in 4096 entries + linear interp (max rel err ~1e-4), saturating outside.
Pixel deltas expected (sub-1-LSB mostly) -> regress re-bless with
dhash 0/64 if needed; measure shade phase before/after.

## Sequencing

Re-profile first (WU_PROF film2 0-29 on the current tree) to confirm
bloom still dominates post; then lever 1 (bigger), gate, publish;
then lever 2. Set-phase work (per-frame geometric floor rebuild) only
after those numbers.
