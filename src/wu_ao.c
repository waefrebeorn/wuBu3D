/* wu_ao implementation. See wu_ao.h for the estimator and why it has a closed form. */
#include "wu_f16.h"
#include "wu_ao.h"
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>   /* ao_table once-init claim */

#define AO_FAR 1e29f          /* the same "nothing here" the depth pass and the DOF test use */
#define AO_TAU 6.2831853f
#define AO_CH 3 /* RGB channels per pixel */
#define AO_MAX_SAMPLES 256

/* Deterministic per-pixel decorrelation. A counter would make the pass depend on the order pixels were
   visited — the same bug class as a grain seed taken from the wall clock (docs/DEFECTS.md entry 13) — and a
   threaded pass would then give different pictures at different thread counts. */
static uint32_t ao_hash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}

/* van der Corput: the low-discrepancy second dimension of the sample set. With only the polar angle
   stratified and the azimuth rotated per pixel, the estimate converges as a stratified one — the
   tolerance in the test is measured against this, not asserted from theory. */
static float ao_vdc(uint32_t i)
{
    float f = 0.5f, r = 0.0f;
    while (i) { if (i & 1u) r += f; i >>= 1; f *= 0.5f; }
    return r;
}

/* The azimuth half of every sample direction is FIXED (the van der Corput sequence), and only the per-pixel
   rotation moves. cos/sin of the fixed part are computed once instead of twice per sample per pixel: two libm
   calls per sample were most of the first version's 919 ns/px, and the estimator is unchanged because the
   rotation is applied exactly (cos(a+b) = cos a cos b - sin a sin b). */
static float g_ao_tab[AO_MAX_SAMPLES][2];
static int g_ao_tab_ready;

static void ao_table(void)
{
    /* Thread-safe once-init (same CAS claim as exp_lut_init/post_enc_lut_build): a plain ready flag raced
       under concurrent first use. No production caller today, so this shapes the pattern before one exists. */
    static _Atomic int building;
    if (g_ao_tab_ready) return;
    int expected = 0;
    if (atomic_compare_exchange_strong_explicit(&building, &expected, 1,
                                                memory_order_acq_rel, memory_order_acquire)) {
        for (int i = 0; i < AO_MAX_SAMPLES; ++i) {
            float a = AO_TAU * ao_vdc((uint32_t)i);
            g_ao_tab[i][0] = cosf(a);
            g_ao_tab[i][1] = sinf(a);
        }
        atomic_store_explicit(&building, 2, memory_order_release);
        g_ao_tab_ready = 1;
        return;
    }
    if (expected == 2) return;
    while (atomic_load_explicit(&building, memory_order_acquire) == 1) { }
}

static V3 ao_tangent_basis(V3 n, V3 *b)
{
    /* any reference axis that is not parallel to n; the y-axis is the common case and the x-axis is the
       one that cannot collapse when a floor or ceiling is the surface in question */
    V3 ref = fabsf(n.y) < 0.9f ? v3(0.0f, 1.0f, 0.0f) : v3(1.0f, 0.0f, 0.0f);
    V3 t = vnorm(vcross(ref, n));
    *b = vcross(n, t);
    return t;
}

float ao_pixel(const Frame *f, const Cam *cam, int x, int y, const AoParams *p)
{
    if (!f || !cam || !p) return 1.0f;
    if (!(p->radius > 0.0f) || !(p->strength > 0.0f)) return 1.0f;
    if (!f->gwp || !f->gnrm || !f->zb) return 1.0f;      /* forward frame: there is no surface to sample around */
    if (x < 0 || y < 0 || x >= f->w || y >= f->h) return 1.0f;
    int i = y * f->w + x;
    if (!(f->zb[i] < AO_FAR)) return 1.0f;               /* background is open by definition, not by test */

    V3 wp = v3(f->gwp[i * AO_CH], f->gwp[i * AO_CH + 1], f->gwp[i * AO_CH + 2]);
    V3 nr = vnorm(v3(wu_f16_decode(f->gnrm[i * AO_CH]), wu_f16_decode(f->gnrm[i * AO_CH + 1]), wu_f16_decode(f->gnrm[i * AO_CH + 2])));
#ifdef WU_AO_NO_NORMAL
    /* The negative control (`make aoctl`). Hemisphere around the VIEW direction instead of the surface
       normal: the geometry of an open floor is unchanged, but half the hemisphere now points into the
       floor, every one of those shell points lands behind the depth buffer and the open plane darkens.
       That is the "AO halo" failure, and it is what an unoriented screen-space estimate actually does. */
    nr = vnorm(vsub(wp, cam->eye));
#endif
    V3 b;
    V3 t = ao_tangent_basis(nr, &b);

    int ns = p->samples;
    if (ns <= 0) ns = 16;
    if (ns > AO_MAX_SAMPLES) ns = AO_MAX_SAMPLES;

    /* Cranley-Patterson rotation of the azimuth only: the polar strata stay intact, which is what keeps the
       corner estimate inside a few percent at 64 samples. */
    ao_table();
    float rot = (float)(ao_hash((uint32_t)x * 1973u ^ (uint32_t)y * 9277u) >> 8) * (1.0f / 16777216.0f);
    float cr = cosf(AO_TAU * rot), sr = sinf(AO_TAU * rot);
    float bias = 0.01f * p->radius;
    int occluded = 0;

    for (int s = 0; s < ns; ++s) {
        /* uniform on the hemisphere: z is uniform on [0,1] and the disc is its complement — sampling the
           cosine-weighted distribution would concentrate samples at the pole and break the closed form */
        float zz = ((float)s + 0.5f) / (float)ns;
        float rad = sqrtf(1.0f - zz * zz);
        float c0 = g_ao_tab[s][0], s0 = g_ao_tab[s][1];
        float c = c0 * cr - s0 * sr, sn = s0 * cr + c0 * sr;
        V3 dir = vadd(vadd(vmul(t, rad * c), vmul(b, rad * sn)), vmul(nr, zz));
        V3 sp = vadd(wp, vmul(dir, p->radius));
        /* Inline projection (cam_view then cam_project is two out-of-line calls per sample, and this loop
           runs samples*pixels times). Same arithmetic, same pixel centres: sx = cx + v.x*f/v.z. */
        V3 v = vsub(sp, cam->eye);
        float vz = vdot(v, cam->fwd);
        if (!(vz > 1e-4f)) continue;
        float iz = 1.0f / vz;
        int ix = (int)floorf(cam->cx + vdot(v, cam->right) * cam->f * iz);
        int iy = (int)floorf(cam->cy - vdot(v, cam->up) * cam->f * iz);
        if (ix < 0 || iy < 0 || ix >= f->w || iy >= f->h) continue;   /* off-frame: nothing stored there */
        int j = iy * f->w + ix;
        float dbuf = f->zb[j];
        if (!(dbuf < AO_FAR)) continue;                              /* a shell point over the sky is open */
        if (!(vz > dbuf + bias)) continue;                           /* in front of the stored surface: the
                                                                        plane test below cannot say otherwise,
                                                                        and skipping it saves two loads */
        /* Is the shell point BEHIND the surface stored at the pixel it lands in? The test is against that
           surface's own plane — normal and world position come from the G-buffer — not against its depth.

           Depth alone gets this wrong at grazing angles, and the corner test caught it: a floor pixel 14 m
           out has a pixel footprint of ~0.2 m, so a shell point 0.5 m away landed on a pixel whose floor was
           0.3 m NEARER than itself and was counted as an occluder. With the depth test alone, 1838 of 6780
           pixels of an open plane came out below 1.000 (mean 0.9913) — one sample in 32. The plane test is
           exact on a plane: a point above the floor is in front of it at every distance, and a point behind
           a wall is behind it however far away it is. */
        V3 bw = v3(f->gwp[j * AO_CH], f->gwp[j * AO_CH + 1], f->gwp[j * AO_CH + 2]);
        V3 bn = v3(wu_f16_decode(f->gnrm[j * AO_CH]), wu_f16_decode(f->gnrm[j * AO_CH + 1]), wu_f16_decode(f->gnrm[j * AO_CH + 2]));
        float behind = -vdot(vsub(sp, bw), bn);
        if (behind > bias) occluded++;
    }

    float frac = (float)occluded / (float)ns;
    return clampf(1.0f - p->strength * frac, 0.0f, 1.0f);
}

int ao_pass(Frame *f, const Cam *cam, const AoParams *p, AoStats *st)
{
    if (st) memset(st, 0, sizeof(*st));
    if (!f || !cam || !p || !f->rgb) return 0;
    if (!(p->radius > 0.0f) || !(p->strength > 0.0f)) return 0;
    if (!f->gwp || !f->gnrm) {
        fprintf(stderr, "ao_pass: needs a deferred frame — no G-buffer, so there is no surface to sample around\n");
        return 0;
    }
    long applied = 0;
    for (int y = band_y0(f); y < band_y1(f); ++y) {
        for (int x = 0; x < f->w; ++x) {
            int i = y * f->w + x;
            float m = ao_pixel(f, cam, x, y, p);
            if (!(f->zb[i] < AO_FAR)) { if (st) st->background++; continue; }
            if (st) { st->pixels++; st->occ_sum += (double)(1.0f - m) / (double)p->strength; }
            if (m < 1.0f) { if (st) st->darkened++; }
            /* round-half-up, and m == 1.0f must leave the byte alone exactly: a truncating multiply would
               shave a level off every pixel of an open frame and the "1.0 = untouched" claim would be false */
            for (int k = 0; k < 3; ++k) {
                float v = (float)f->rgb[i * AO_CH + k] * m + 0.5f;
                f->rgb[i * AO_CH + k] = to8(v);
            }
            applied++;
        }
    }
    return (int)applied;
}
