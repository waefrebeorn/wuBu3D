/* wu_fastmath — the x86 counterparts of SH4ZAM's hardware fast-math, in wu3d's own idiom.
 *
 * SH4ZAM (github.com/gyrovorbis/sh4zam, Falco Girgis) gets its speed on Dreamcast from four SH4
 * instructions: FSRRA (approx reciprocal sqrt), FIPR (4-wide dot), FTRV (transform vector) and
 * store-queue memcpy. Its portable SW back-end — what runs anywhere else, x86 included — is plain
 * C: `1.0f/sqrtf(x)` and `memcpy`. Measured here (docs/FAST_MATH.md): importing the SW back-end on
 * x86_64 buys nothing, and the SH4 back-end does not compile off SH4. What transfers is the design:
 * hardware estimate + one Newton step wherever the target has the instruction, and a compile-time
 * size/alignment fast path wherever the size is known.
 *
 * This header is that design for x86_64, single-sourced: wu_rsqrt/wu_rcp used to live inside
 * wu_raster.h, so wu_math.h's vnorm — the common case — kept paying sqrtss+divss while the shade
 * pass used the fast pair. Now the primitives live here, wu_raster.h re-exports them, and vnorm_fast
 * below is the vector form. Accuracy: rsqrtss+1 Newton worst relative error 1.92e-07 over 666k
 * samples (probe in docs/FAST_MATH.md), i.e. ~1 ulp — same gate the rim path already passes.
 * vnorm_fast is therefore NOT bit-identical to vnorm; callers that need bytes locked use vnorm. */
#ifndef WU_WU_FASTMATH_H
#define WU_WU_FASTMATH_H

#include <math.h>
#include "wu_math.h"

static inline float wu_rsqrt(float x)
{
#if defined(__x86_64__) || defined(__i386__)
    float r;
    __asm__("rsqrtss %1, %0" : "=x"(r) : "x"(x));   /* SSE1 estimate, ~1e-3; the step below takes it to ~1 ulp */
    r = r * (1.5f - 0.5f * x * r * r);
    return r;
#else
    return 1.0f / __builtin_sqrtf(x);
#endif
}

/* fast reciprocal: hardware estimate refined by one Newton-Raphson step. Error after the step is under 1 ulp of
   float, so depth ordering does not change; the cost is ~5 cycles against ~12 for divss. */
static inline float wu_rcp(float x)
{
#if defined(__x86_64__) || defined(__i386__)
    float r;
    __asm__("rcpss %1, %0" : "=x"(r) : "x"(x));   /* SSE1: available everywhere this ships */
    r = r * (2.0f - x * r);
    return r;
#else
    return 1.0f / x;
#endif
}

/* vnorm without the sqrt+divide pair: one rsqrt estimate, one Newton step, three multiplies.
   Same degenerate contract as vnorm (zero vector -> +Y) so a caller can swap without changing
   behaviour shape, only last-bit values. Measured ~20% over vnorm isolated (docs/FAST_MATH.md);
   the win grows where vnorm sat in a serial dependency chain, shrinks where it was pipelined. */
static inline V3 vnorm_fast(V3 a)
{
    float d = vdot(a, a);
    if (!(d > 1e-18f)) return v3(0, 1, 0);
    float r = wu_rsqrt(d);
    return v3(a.x * r, a.y * r, a.z * r);
}

/* The other two degenerate contracts, named as SH4ZAM names them (normalize_safe / normalize_or,
   researched 2026-12-11): safe returns the ZERO vector, or returns the caller's alternate. wubu's
   vnorm returning +Y for a zero vector is a third semantics that hides a degenerate normal behind
   an up-lit facet; callers that would rather see the hole (sky sun direction, mesh normals with a
   +Z alternate) should say so with these names instead of a ternary. Exact sqrt+div path: callers
   migrating from vnorm ternaries stay byte-identical. */
static inline V3 vnorm_safe(V3 a)
{
    float l = vlen(a);
    return l > 1e-9f ? vmul(a, 1.0f / l) : v3(0, 0, 0);
}

static inline V3 vnorm_or(V3 a, V3 alt)
{
    float l = vlen(a);
    return l > 1e-9f ? vmul(a, 1.0f / l) : alt;
}

#endif /* WU_WU_FASTMATH_H */
