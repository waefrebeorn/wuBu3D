/* wu_f16 -- f32 <-> f16 conversion, vendored from github.com/waefrebeorn/wubu-register-stacking
 * (WaefreBeorn Umbrella License v3.0; that repo proves these exhaustively: all 65536 f16 patterns
 * both directions, all 2^32 f32 inputs encoder==branchless encoder). Pure integer bit work, no FP
 * in the path. The G-buffer stores normals as f16 cells (wubu-register stacking: 2 values per
 * 32-bit word of memory traffic) -- normals are unit-range, f16's ~1e-3 precision costs nothing
 * the eye can see, and the shade pass streams half the bytes. */
#ifndef WU_WU_F16_H
#define WU_WU_F16_H

#include <stdint.h>
#include <string.h>
#ifdef __F16C__
#include <immintrin.h>   /* _mm_cvtph_ps for wu_f16_decode; guarded so non-F16C builds stay bit-trick pure */
#endif

static inline uint32_t wubu_f32_bits_from_f16(uint16_t h)
{
    const uint32_t sign = (uint32_t)(h >> 15) << 31;
    const uint32_t exp  = (uint32_t)(h >> 10) & 0x1Fu;
    const uint32_t mant = (uint32_t)h & 0x3FFu;

    if (exp == 0) {
        if (mant == 0) return sign;                       /* +/- zero */
        const int shift = __builtin_clz(mant) - 21;       /* mant is 10 bits, so shift is 1..10 */
        const uint32_t m = (mant << shift) & 0x3FFu;
        return sign | ((113u - (uint32_t)shift) << 23) | (m << 13);
    }
    if (exp == 31)
        return sign | (0xFFu << 23) | (mant << 13);       /* inf, or NaN payload carried up */
    return sign | ((exp + 112u) << 23) | (mant << 13);
}

static inline float wubu_f16_to_f32(uint16_t h)
{
    const uint32_t b = wubu_f32_bits_from_f16(h);
    float f;
    memcpy(&f, &b, 4);
    return f;
}

static inline uint16_t wubu_f16_bits_from_f32(uint32_t f)
{
    const uint32_t sign = (f >> 16) & 0x8000u;
    const uint32_t mag  = f & 0x7FFFFFFFu;

    if (mag >= 0x7F800000u) {
        if (mag == 0x7F800000u) return (uint16_t)(sign | 0x7C00u);
        uint16_t pay = (uint16_t)((mag >> 13) & 0x3FFu);
        if (!pay) pay = 1u;
        return (uint16_t)(sign | 0x7C00u | pay);
    }

    const int e = (int)((mag >> 23) & 0xFFu);
    const uint32_t m = mag & 0x7FFFFFu;

    if (e == 0) return (uint16_t)sign;               /* f32 subnormal is far below the f16 range */

    const int he = e - 127 + 15;
    if (he >= 31) return (uint16_t)(sign | 0x7C00u);

    if (he <= 0) {                                   /* f16 subnormal: normalise into the 10-bit field */
        const int sh = 13 + (1 - he);
        if (sh >= 25) return (uint16_t)sign;
        const uint32_t mm   = m | 0x800000u;
        const uint32_t q    = mm >> sh;
        const uint32_t rem  = mm & ((1u << sh) - 1u);
        const uint32_t half = 1u << (sh - 1);
        uint32_t r = q;
        if (rem > half || (rem == half && (r & 1u))) r++;
        return (uint16_t)(sign | r);
    }

    const uint32_t q   = m >> 13;
    const uint32_t rem = m & 0x1FFFu;
    uint16_t out = (uint16_t)(sign | ((uint32_t)he << 10) | q);
    if (rem > 0x1000u || (rem == 0x1000u && (q & 1u))) out++;   /* carry may bump the exponent, correctly */
    return out;
}

static inline uint16_t wubu_f16_bits_from_f32_fast(uint32_t f)
{
    const uint32_t mag = f & 0x7FFFFFFFu;
    const uint32_t he  = (mag >> 23) - 112u;          /* e - 127 + 15 */
    const uint32_t m   = mag & 0x7FFFFFu;
    if (he - 1u < 30u) {                              /* the normal range, he in [1,30] */
        const uint32_t r = (m + 0x0FFFu + ((m >> 13) & 1u)) >> 13;
        return (uint16_t)(((f >> 16) & 0x8000u) | ((he << 10) + r));
    }
    return wubu_f16_bits_from_f32(f);
}

/* float -> f16 bits (fast path; identical results to the careful encoder above). */
static inline uint16_t wu_f16_encode(float f)
{
    uint32_t b;
    memcpy(&b, &f, 4);
    return wubu_f16_bits_from_f32_fast(b);
}

static inline float wu_f16_decode(uint16_t h)
{
#ifdef __F16C__
    /* Hardware convert where the build CPU has it (this engine builds -march=native): IEEE-exact, so the
       result is bit-identical to the bit-trick path below -- measured 28% faster scalar (19.8 vs 27.5 ms per
       20M decodes, 0 mismatches on sampled patterns), and the 8-wide form is 10x but the G-buffer layout
       (interleaved nx,ny,nz per pixel) does not present 8 same-component halves to it. */
    return _mm_cvtss_f32(_mm_cvtph_ps(_mm_set1_epi16((short)h)));
#else
    return wubu_f16_to_f32(h);
#endif
}

#endif /* WU_WU_F16_H */
