# The calibrated corpus — generated from `docs/REF_CALIBRATED.tsv`

**Every number here comes from `tools/refsweep.sh` at 30 fps with threshold 12** — the setting that reproduces the
one hand count in the project: ten distinct setups in fifteen seconds of jizelle_patriot's short, a 1.5 s mean shot,
measured 1.56 s. Regenerate with `sh tools/refsweep.sh` then `python3 tools/corpus_doc.py`. Do not hand-edit.

The merge window is `max(2, fps*0.35)` frames and it is **compared as a float**. It was integer-truncated in the C
tool (`(int)(30*0.35)` = 10) while the python reference compares `< 10.5`, so a pair of candidates exactly ten frames
apart counted as two cuts in one implementation and one in the other. That single boundary moved a 53 s film between
33 cuts / 1.56 s and 32 cuts / 1.61 s, and earlier sweeps passed `10` explicitly, which pinned the truncated value.

**n = 17 films · mean shot 1.185 s** (median 1.180, range 0.83–1.61) · **1603 cuts** · duration mean 110.0 s
(median 66.9, range 53.1–480.0) · luma 107.7 (65.1–155.6) · saturation 0.478 (0.354–0.613).

Excluded from every mean: 2127117657723793620 (29.767 s, 3 cuts), 2127177978006118718 (7.433 s, 0 cuts), 2127262560219217929 (101.533 s, 28 cuts).

| film | duration s | cuts | mean shot s | luma | sat |
|---|---|---|---|---|---|
| 2127264743169851821 | 110.2 | 132 | 0.83 | 110.6 | 0.561 |
| 2127079311958253887 | 110.7 | 123 | 0.89 | 124.5 | 0.405 |
| 2127083060814647701 | 145.4 | 162 | 0.89 | 126.9 | 0.363 |
| 2127246120388895202 | 65.9 | 68 | 0.96 | 77.0 | 0.568 |
| 2127027508835230126 | 141.5 | 141 | 1.00 | 108.6 | 0.563 |
| 2127245472511520988 | 65.0 | 64 | 1.00 | 88.8 | 0.612 |
| 2127090667252019711 | 130.8 | 122 | 1.06 | 153.5 | 0.354 |
| 2127019746004767054 | 66.9 | 61 | 1.08 | 108.8 | 0.394 |
| 2127108403034284477 | 64.6 | 54 | 1.18 | 145.3 | 0.482 |
| 2126642634718323026 | 71.9 | 57 | 1.24 | 107.3 | 0.431 |
| 2127131720181064064 | 66.5 | 50 | 1.30 | 155.6 | 0.364 |
| 2127002503124549735 | 64.5 | 48 | 1.32 | 79.3 | 0.613 |
| 2126979467872817481 | 108.6 | 80 | 1.34 | 109.7 | 0.490 |
| 2127043822261788720 | 66.8 | 47 | 1.39 | 65.2 | 0.570 |
| 2127209526869049364 | 480.0 | 327 | 1.46 | 88.3 | 0.575 |
| 2127133389224612013 | 57.2 | 35 | 1.59 | 116.8 | 0.374 |
| 2126491569096397160 | 53.1 | 32 | 1.61 | 65.1 | 0.401 |
| 2127262560219217929 | 101.5 | 28 | 3.50 | 101.4 | 0.218 |
| 2127177978006118718 | 7.4 | 0 | 7.43 | 197.8 | 0.311 |
| 2127117657723793620 | 29.8 | 3 | 7.44 | 73.3 | 0.136 |

## Why there is only one table here

This file used to carry a second, older table read at **2 fps**. At 2 fps a cut shorter than half a second is
invisible, so every shot length in it came back as a multiple of 0.5 s and the mean shot inflated by roughly 40%
(1.25–1.39 s where the calibrated table spans 0.80–1.59 s with a median near 1.15). Keeping both meant the same
film had two different numbers depending on which table a reader scrolled to, and the wrong one looked equally
authoritative. The 2 fps measurements are gone; `tools/study_ref.py` now defaults to 30 fps for the same reason.
