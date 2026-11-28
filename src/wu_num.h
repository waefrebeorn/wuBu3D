/* wu_num — the two primitives that had been written twice, byte for byte, in different modules.

This header exists because a measurement found them: a pass over every function body in src/ (391 of them) reported no
duplicate names and no identical bodies, then a Jaccard pass over token sets turned up `clamp01`/`cl01` and
`rnd`/`frnd` at **1.00** — two clamps and two linear congruential generators with the same constants
(1664525, 1013904223, `>>8 & 0xffff / 65535`) in four different files.

Small, but the RNG was the dangerous one: two generators with the same constants are indistinguishable until someone
changes one of them, and then grain and scatter stop being reproducible from the same seed — a bug that surfaces as
"the scatter pattern moved" months later, with nothing pointing at the cause.

Deliberately NOT a general maths header: it holds what was duplicated, as `static inline`, with no state and no
includes beyond stdint. A module that needs a clamp should not have to pull in a library to get one.
*/
#ifndef WU_WU_NUM_H
#define WU_WU_NUM_H

#include <stdint.h>

static inline float wu_clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

/* 16-bit output from the high bits of a 32-bit LCG. Kept bit-identical to the four copies it replaces: this is a
   de-duplication, not a change of sequence, and any test that asserts a value proves it. */
static inline float wu_rand01(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return (float)((*s >> 8) & 0xFFFF) / 65535.0f;
}

#endif /* WU_WU_NUM_H */
