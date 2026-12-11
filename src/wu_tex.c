/* wu_tex — see wu_tex.h for why bilinear-and-clamped and why 1/z. */
#include "wu_f16.h"
#include "wu_raster.h"
#include "wu_tex.h"
#include <stdlib.h>
#include <stdio.h>
#include <stdatomic.h>

/* Sampler constants (values unchanged): the 8.8 fixed-point weight range and the
   footprint->tap-count thresholds shared by tex_sample_avg and the rasterisers. */
#define TEX_FP_W    256      /* fixed-point weight max (8.8 weights) */
#define TEX_FP_WF   256.0f
#define TEX_TAP_HI  3.0f     /* footprint above this: 4 taps */
#define TEX_TAP_LO  1.7f     /* footprint above this: 3 taps (else 2) */
#define TEX_CH      3        /* RGB stride in the G-buffer writeback */
#define TEX_BYTE_MAX 255.0f /* byte scale/clamp in the texel conversions */
#define TEX_EPS      1e-6f /* affine-test + barycentric-skip tolerance */
#define TEX_SPAN_INF 1e30   /* per-row span sentinel (tex_tri) */

/* `WU_PICK=x,y` is read once, lazily: -1 means not read yet, -2 means off.
   ATOMIC because band threads race this parse (TSan, 2026-12-09): every
   racer resolves to the same value, but plain ints made that a data race. */
static atomic_int pick_x_px = ATOMIC_VAR_INIT(-1), pick_y_px = ATOMIC_VAR_INIT(-1);
/* THE PICK PIXEL, ONCE. wu_raster.c had its own copy of this parser for the mesh path, which dupcheck scored as an
   identical body -- 13 tokens, Jaccard 1.00 -- and two copies of a lazily-parsed environment variable is two answers
   to "is a pick active". The textured path owns the state; the mesh path asks. */
int wu_pick_xy(int *x, int *y)
{
    if (atomic_load(&pick_x_px) == -1) {
        int px = -2, py = -2;
        const char *e = getenv("WU_PICK");
        if (e && sscanf(e, "%d,%d", &px, &py) != 2) px = py = -2;
        atomic_store(&pick_x_px, px);
        atomic_store(&pick_y_px, py);
    }
    int vx = atomic_load(&pick_x_px), vy = atomic_load(&pick_y_px);
    if (vx < 0) return 0;
    if (x) *x = vx;
    if (y) *y = vy;
    return 1;
}
static void pick_parse(void)
{
    /* parse into locals, publish atomically — see pick_x_px above */
    if (atomic_load(&pick_x_px) != -1) return;
    int px = -2, py = -2;
    const char *e = getenv("WU_PICK");
    if (e && sscanf(e, "%d,%d", &px, &py) != 2) px = py = -2;
    atomic_store(&pick_x_px, px);
    atomic_store(&pick_y_px, py);
}

int tex_sample(const Tex *t, float u, float v, float out[3])
{
    if (!t || !t->px || t->w < 1 || t->h < 1) return 0;
    /* texel space, then half-texel offset so u = 0 and u = 1 land ON the edge texels rather than outside them */
    float x = u * (float)t->w - 0.5f;
    float y = v * (float)t->h - 0.5f;
    if (x < 0.0f) x = 0.0f;
    if (y < 0.0f) y = 0.0f;
    /* REPEAT ADDRESSING. The sampler clamped at both edges, so any uv beyond 1.0 read the edge texel: a floor tiled
       14 times across a slab sampled one colour everywhere, and changing a repeat from 1.5 to 14 changed which pixels
       clamped rather than what they showed. Measured: +-64/255 of grain in a 64x64 ballast tile moved the rendered
       standard deviation inside the bed by 0.2 -- the texture was never being read. Wrapping the out-of-range part only
       leaves every existing 0..1 texture bit-identical, which is the whole builder's current usage. */
    if (x > (float)(t->w - 1) + 1e-3f) x = x - floorf(x / (float)t->w) * (float)t->w;
    if (y > (float)(t->h - 1) + 1e-3f) y = y - floorf(y / (float)t->h) * (float)t->h;
    if (x > (float)(t->w - 1)) x = (float)(t->w - 1);
    if (y > (float)(t->h - 1)) y = (float)(t->h - 1);
    int x0 = (int)x, y0 = (int)y;
    int x1 = x0 + 1 < t->w ? x0 + 1 : x0;
    int y1 = y0 + 1 < t->h ? y0 + 1 : y0;
    /* FIXED POINT, 8.8 WEIGHTS. The source texels are uint8 and the frame is written as uint8, so the twelve float
       multiplies and the twelve float->int conversions here were producing a value with eight bits of meaning from a
       path carrying twenty-four. Eight-bit weights and a 32-bit accumulator are exact for 0..255 inputs (worst case
       255*256*256 = 16.7M, well inside int), and the single division happens once at the end. */
    int fx = (int)((x - (float)x0) * TEX_FP_WF + 0.5f);
    int fy = (int)((y - (float)y0) * TEX_FP_WF + 0.5f);
    /* ONE STATEMENT PER LINE. These two were written as `if (a) x; if (b) y;` on a single line each, which is what it does --
       but -Wall -Wextra reads the second `if` as misleadingly indented, as though it were guarded by the first, and the README
       claims a warning-free build. Same instructions, one per line. */
    if (fx < 0) fx = 0;
    if (fx > TEX_FP_W) fx = TEX_FP_W;
    if (fy < 0) fy = 0;
    if (fy > TEX_FP_W) fy = TEX_FP_W;
    const int ix = TEX_FP_W - fx, iy = TEX_FP_W - fy;
    const uint8_t *r0 = t->px + (size_t)y0 * (size_t)t->w * TEX_CH;
    const uint8_t *r1 = t->px + (size_t)y1 * (size_t)t->w * TEX_CH;
    for (int k = 0; k < 3; ++k) {
        int a = (int)r0[x0 * TEX_CH + k] * ix + (int)r0[x1 * TEX_CH + k] * fx;
        int b = (int)r1[x0 * TEX_CH + k] * ix + (int)r1[x1 * TEX_CH + k] * fx;
        int val = (a * iy + b * fy) >> 16;
        out[k] = (float)val * (1.0f / TEX_BYTE_MAX);
    }
    return 1;
}

int tex_sample_avg(const Tex *t, float u, float v, float footprint, float out[3])
{
    if (!t || !t->px || t->w <= 0 || t->h <= 0) return 0;
    /* `footprint` is the width of the pixel's footprint in TEXELS. The first version of this took a tap count and stepped
       one texel per tap, which averages a 4-texel box no matter how large the footprint is -- the blur never reached the
       area that aliased, and the render came back byte-identical. The step has to span the footprint. */
    if (footprint <= 1.0f) return tex_sample(t, u, v, out);
    int taps = footprint > TEX_TAP_HI ? 4 : footprint > TEX_TAP_LO ? 3 : 2;
    float stepu = footprint / (float)t->w, stepv = footprint / (float)t->h;
    float acc[3] = { 0, 0, 0 }, s[3];
    float u0 = u - 0.5f * stepu * (float)(taps - 1) / (float)taps;
    float v0 = v - 0.5f * stepv * (float)(taps - 1) / (float)taps;
    int hit = 0;
    for (int j = 0; j < taps; ++j)
        for (int i = 0; i < taps; ++i) {
            if (!tex_sample(t, u0 + (float)i * stepu / (float)taps, v0 + (float)j * stepv / (float)taps, s)) return 0;
            acc[0] += s[0]; acc[1] += s[1]; acc[2] += s[2];
            ++hit;
        }
    float k = 1.0f / (float)(hit ? hit : 1);
    out[0] = acc[0] * k; out[1] = acc[1] * k; out[2] = acc[2] * k;
    return 1;
}

/* --- the pyramid ------------------------------------------------------------------------------------
   Measured, not assumed: the ballast covers up to 25 texels per pixel, and re-averaging that per pixel is a 16% area
   sample for 15% of the frame time. A pyramid pays the reduction ONCE and then reads one texel: level n is the box average
   of 2^n x 2^n source texels, built on first use and cached by source pointer. Four levels cover a 16x16 footprint and six
   cover 64x64, which is the widest anything here measures. */
#define WU_MIP_MAX_LEVELS 6
#define WU_MIP_CACHE 8
/* Slot states: 0 unclaimed, 1 key published + pyramid being built, 2 ready. tex_tri runs on band-pool
   threads, so first-use builds race: claim by atomic fetch-add, publish the key with a release store,
   and spin readers until the release store of 2 -- the field reads after that acquire are ordered.
   (C11 call_once/pthread_once fits one-shot globals, not N interchangeable slots.) */
static struct {
    const uint8_t *key; int w, h, n;
    uint8_t *px[WU_MIP_MAX_LEVELS]; int lw[WU_MIP_MAX_LEVELS], lh[WU_MIP_MAX_LEVELS];
    _Atomic int st;
} g_mipcache[WU_MIP_CACHE];
static _Atomic int g_mipcache_n;

static int mip_build(const Tex *t)
{
    if (!t || !t->px || t->w < 2 || t->h < 2) return -1;
    int nc = atomic_load_explicit(&g_mipcache_n, memory_order_acquire);
    if (nc > WU_MIP_CACHE) nc = WU_MIP_CACHE;
    for (int i = 0; i < nc; ++i) {
        int st = atomic_load_explicit(&g_mipcache[i].st, memory_order_acquire);
        if (st == 1) {   /* a builder is on this slot: its key fields are already published */
            if (g_mipcache[i].key == t->px && g_mipcache[i].w == t->w && g_mipcache[i].h == t->h) {
                while (atomic_load_explicit(&g_mipcache[i].st, memory_order_acquire) == 1) { }
                return i;
            }
            continue;
        }
        if (st == 2 && g_mipcache[i].key == t->px && g_mipcache[i].w == t->w && g_mipcache[i].h == t->h) return i;
    }
    int k = atomic_fetch_add_explicit(&g_mipcache_n, 1, memory_order_acq_rel);
    if (k >= WU_MIP_CACHE) return -1;
    g_mipcache[k].key = t->px; g_mipcache[k].w = t->w; g_mipcache[k].h = t->h;
    atomic_store_explicit(&g_mipcache[k].st, 1, memory_order_release);
    int w = t->w, h = t->h, n = 0;
    g_mipcache[k].px[0] = NULL; g_mipcache[k].lw[0] = w; g_mipcache[k].lh[0] = h;
    while (n + 1 < WU_MIP_MAX_LEVELS && w > 1 && h > 1) {
        int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
        uint8_t *dst = (uint8_t *)malloc((size_t)nw * (size_t)nh * TEX_CH);
        if (!dst) break;
        const uint8_t *src = (n == 0) ? t->px : g_mipcache[k].px[n];
        for (int y = 0; y < nh; ++y)
            for (int x = 0; x < nw; ++x) {
                int acc[3] = { 0, 0, 0 }, cnt = 0;
                for (int dy = 0; dy < 2; ++dy)
                    for (int dx = 0; dx < 2; ++dx) {
                        int sx = x * 2 + dx, sy = y * 2 + dy;
                        if (sx >= w || sy >= h) continue;
                        const uint8_t *p = src + ((size_t)sy * (size_t)w + (size_t)sx) * TEX_CH;
                        acc[0] += p[0]; acc[1] += p[1]; acc[2] += p[2]; ++cnt;
                    }
                uint8_t *q = dst + ((size_t)y * (size_t)nw + (size_t)x) * TEX_CH;
                q[0] = (uint8_t)(acc[0] / (cnt ? cnt : 1));
                q[1] = (uint8_t)(acc[1] / (cnt ? cnt : 1));
                q[2] = (uint8_t)(acc[2] / (cnt ? cnt : 1));
            }
        ++n;
        g_mipcache[k].px[n] = dst; g_mipcache[k].lw[n] = nw; g_mipcache[k].lh[n] = nh;
        w = nw; h = nh;
    }
    g_mipcache[k].n = n;
    atomic_store_explicit(&g_mipcache[k].st, 2, memory_order_release);
    return k;
}

/* Mip level selection is per-ROW work, not per-pixel: tex_tri resolves the level's Tex view once per row
   (footprint is a row constant) and samples through it. The old tex_sample_mip did a mip-cache scan and a
   log2f on EVERY pixel -- including every lvl-0 pixel, where the scan's only job was to confirm level 0.
   Same level math, same sampler, byte-identical; the per-pixel cache scan is gone. */
static const Tex *tex_row_view(const Tex *t, float footprint, Tex *lv_view)
{
    if (!t || !t->px || footprint <= 1.0f) return t;
    int k = mip_build(t);
    if (k < 0) return t;
    int lvl = (int)(log2f(footprint) + 0.5f);
    if (lvl < 0) lvl = 0;
    if (lvl > g_mipcache[k].n) lvl = g_mipcache[k].n;
    if (lvl == 0) return t;
    lv_view->px = g_mipcache[k].px[lvl];
    lv_view->w = g_mipcache[k].lw[lvl];
    lv_view->h = g_mipcache[k].lh[lvl];
    return lv_view;
}

int tex_sample8(const Tex *t, float u, float v, uint8_t out[3])
{
    float s[3];
    if (!tex_sample(t, u, v, s)) return 0;
    for (int k = 0; k < 3; ++k) {
        float v8 = s[k] * TEX_BYTE_MAX + 0.5f;
        out[k] = (uint8_t)(v8 < 0.0f ? 0.0f : (v8 > TEX_BYTE_MAX ? TEX_BYTE_MAX : v8));
    }
    return 1;
}

/* One triangle of the quad. u,v arrive as the per-vertex texture coordinates and are interpolated as u/z, v/z. */
static void tex_tri(Frame *f, Cam *cam, const Tex *t, const V3 w[3], const float u[3], const float vv[3],
                    V3 n, const float tint[3], int excl, int emit, int *written)
{
    float ax, ay, az, bx, by, bz, cx2, cy2, cz;
    V3 va = cam_view(cam, w[0]), vb = cam_view(cam, w[1]), vc = cam_view(cam, w[2]);
    if (va.z <= 0.05f || vb.z <= 0.05f || vc.z <= 0.05f) return;   /* no near clipping: a card, not a wall */
    cam_project(cam, va, &ax, &ay, &az);
    cam_project(cam, vb, &bx, &by, &bz);
    cam_project(cam, vc, &cx2, &cy2, &cz);
    float area = (bx - ax) * (cy2 - ay) - (cx2 - ax) * (by - ay);
    if (fabsf(area) < 1e-7f) return;

    int gx0 = (int)floorf(fminf(ax, fminf(bx, cx2))), gx1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx2)));
    int gy0 = (int)floorf(fminf(ay, fminf(by, cy2))), gy1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy2)));
    if (gx1 < 0 || gy1 < 0 || gx0 > f->w - 1 || gy0 > f->h - 1) return;
    int x0 = gx0 < 0 ? 0 : gx0, x1 = gx1 > f->w - 1 ? f->w - 1 : gx1;
    int y0 = gy0 < 0 ? 0 : gy0, y1 = gy1 > f->h - 1 ? f->h - 1 : gy1;
    if (y0 < band_y0(f)) y0 = band_y0(f);
    if (y1 > band_y1(f) - 1) y1 = band_y1(f) - 1;
    if (x0 > x1 || y0 > y1) return;

    float inv = 1.0f / area;
    float iza = 1.0f / az, izb = 1.0f / bz, izc = 1.0f / cz;
    /* u/z and v/z at each vertex: the pair that interpolates linearly in screen space */
    float ua = u[0] * iza, ub = u[1] * izb, uc = u[2] * izc;
    float eva = vv[0] * iza, evb = vv[1] * izb, evc = vv[2] * izc;
    /* AFFINE FAST PATH. When all three vertices share one 1/w the perspective divide is a no-op: z is constant over
       the triangle and u,v interpolate linearly in screen space, so the per-pixel divide and the two multiply-by-z
       both disappear. Every face-on box in this renderer is that case — it is most of the frame — and simdpipe's
       published result is that these structural paths are byte-identical to the slow one, not approximate. */
    const float tol = TEX_EPS;
    int affine = (fabsf(iza - izb) <= tol * (fabsf(iza) + TEX_EPS)) &&
                 (fabsf(iza - izc) <= tol * (fabsf(iza) + TEX_EPS));
    float zfix = 0.0f;
    if (affine) {
        zfix = 1.0f / iza;
        ua = u[0]; ub = u[1]; uc = u[2];
        eva = vv[0]; evb = vv[1]; evc = vv[2];
    }
    for (int y = y0; y <= y1; ++y) {
        /* FOOTPRINT FOR THIS ROW, THEN ONE FILTER FOR THE WHOLE ROW. The aliasing on the ballast was never a mip problem:
           the pixel covered eight texels and the sampler read one. The rasteriser is the thing that knows the projection,
           so it measures the row's own footprint -- u and v at the row's first and last covered pixel, divided by the span
           -- and asks the sampler to average that many texels. One extra pass of the cheap barycentric test per row. */
        static _Atomic int no_filt = -1;   /* atomic: tex_tri runs on band threads; a plain lazy static raced (same-value writes, still a race) */
        /* DEFAULT OFF, because it is not yet a win. Measured on the rail set: the ballast's footprint is up to 25 texels
           per pixel, and a 4-tap box over that span covers 16% of the area -- it costs 15% of frame time and does not
           change the image. Tap-averaging is the wrong answer to a 25-texel footprint; that needs a mip pyramid. The
           capability is kept behind WU_TEXFILT=1 so the pyramid has something to be compared against. */
        /* DEFAULT OFF. The pyramid is correct and costs what a pyramid costs, but on the content this engine ships it is
           not worth it: measured on notforme shot 6, the mean absolute difference against plain bilinear is **0.17 levels**
           with a peak of 10 over 39 pixels, and the frame takes **9% longer** (0.86 s vs 0.78 s, best of two). The ballast
           was the aliasing case and it was already fixed by making the texture low-frequency; the pyramid only pays once
           something in frame actually covers many texels per pixel. WU_TEXFILT=1 turns it on for that comparison. */
        int no_filt_v = atomic_load_explicit(&no_filt, memory_order_relaxed);
        if (no_filt_v < 0) { const char *e = getenv("WU_TEXFILT"); no_filt_v = (e && e[0] == '1') ? 0 : 1; atomic_store_explicit(&no_filt, no_filt_v, memory_order_relaxed); }
        int taps_row = 1;
        float fp_row = 1.0f;
        if (!no_filt_v) {
            int xa = -1, xb = -1;
            for (int x = x0; x <= x1; ++x) {
                float px = (float)x + 0.5f, py = (float)y + 0.5f;
                float b0 = ((bx - px) * (cy2 - py) - (cx2 - px) * (by - py)) * inv;
                float b1 = ((cx2 - px) * (ay - py) - (ax - px) * (cy2 - py)) * inv;
                float b2 = 1.0f - b0 - b1;
                if (b0 < 0.0f || b1 < 0.0f || b2 < 0.0f) continue;
                if (xa < 0) xa = x;
                xb = x;
            }
            if (xa >= 0 && xb > xa) {
                float pa[2], pb2[2];
                for (int e = 0; e < 2; ++e) {
                    int x = e ? xb : xa;
                    float px = (float)x + 0.5f, py = (float)y + 0.5f;
                    float b0 = ((bx - px) * (cy2 - py) - (cx2 - px) * (by - py)) * inv;
                    float b1 = ((cx2 - px) * (ay - py) - (ax - px) * (cy2 - py)) * inv;
                    float b2 = 1.0f - b0 - b1;
                    float iz = b0 * iza + b1 * izb + b2 * izc;
                    float zz = affine ? zfix : (iz > 0.0f ? wu_rcp(iz) : 0.0f);
                    float uu2 = b0 * ua + b1 * ub + b2 * uc;
                    float ev2 = b0 * eva + b1 * evb + b2 * evc;
                    if (!affine) { uu2 *= zz; ev2 *= zz; }
                    pa[e] = uu2;
                    pb2[e] = ev2;
                }
                float du = fabsf(pb2[0] - pa[0]) * (float)t->w / (float)(xb - xa);
                float dv = fabsf(pb2[1] - pa[1]) * (float)t->h / (float)(xb - xa);
                /* THE FOOTPRINT IS NOT THE ROW'S. On a receding floor the row step is tiny and the COLUMN step -- one
                   scanline down -- is the one that covers texels, which is exactly the grazing case that aliased. Measured
                   from the same left edge one row lower. */
                {
                    float px = (float)xa + 0.5f, py = (float)y + 1.5f;
                    float b0 = ((bx - px) * (cy2 - py) - (cx2 - px) * (by - py)) * inv;
                    float b1 = ((cx2 - px) * (ay - py) - (ax - px) * (cy2 - py)) * inv;
                    float b2 = 1.0f - b0 - b1;
                    if (b0 >= 0.0f && b1 >= 0.0f && b2 >= 0.0f) {
                        float iz = b0 * iza + b1 * izb + b2 * izc;
                        float zz = affine ? zfix : (iz > 0.0f ? wu_rcp(iz) : 0.0f);
                        float uc2 = b0 * ua + b1 * ub + b2 * uc;
                        float vc2 = b0 * eva + b1 * evb + b2 * evc;
                        if (!affine) { uc2 *= zz; vc2 *= zz; }
                        float dcu = fabsf(uc2 - pa[0]) * (float)t->w;
                        float dcv = fabsf(vc2 - pb2[0]) * (float)t->h;
                        if (dcu > du) du = dcu;
                        if (dcv > dv) dv = dcv;
                    }
                }
                float fp = du > dv ? du : dv;
                fp_row = fp;
                taps_row = fp > TEX_TAP_HI ? 4 : fp > TEX_TAP_LO ? 3 : fp > 0.9f ? 2 : 1;
                { static _Atomic int tfd = -1; int tfdv = atomic_load(&tfd);
                  if (tfdv < 0) { tfdv = getenv("WU_TEXFILT_DEBUG") ? 1 : 0; atomic_store(&tfd, tfdv); }
                  if (tfdv && (y % 40) == 0)
                      fprintf(stderr, "texfilt y %d span %d-%d du %.2f dv %.2f fp %.2f taps %d\n", y, xa, xb, du, dv, fp, taps_row); }
            }
        }
        Tex lv_view;
        const Tex *sview = tex_row_view(t, fp_row, &lv_view);   /* per-row mip view; per-pixel loop just samples */
        /* PER-ROW SPAN RESTRICTION. The scan below is the triangle's bounding box; for a grazing
           road quad the box is mostly outside the sliver, and every outside pixel paid the full
           barycentric test to be rejected. The row's true x-interval (edge intersections at the
           pixel-centre scanline, computed in double) widened by one pixel each side is a superset
           of every pixel the barycentric test could accept, so restricting the loop to it writes
           exactly the same pixels with exactly the same arithmetic. */
        int sx0 = x0, sx1 = x1;
        /* INCREMENTAL BARYCENTRIC (default on; WU_TEXFAST=0 selects the direct form): b0/b1 are affine in x with per-triangle constant
           steps db0 = (by-cy)*inv and db1 = (cy-ay)*inv, so a row can start from the direct float evaluation at
           sx0 and add the step per pixel instead of re-evaluating both edge functions. Double accumulators keep
           drift over a 2160-px span at ~1e-13, but the result is still not bit-identical to the direct float form
           (<=1 ulp on b): shipped 2026-12-11 on three evidences — interleaved A/B on twobit frame 557 won all
           5 pairs (~5% of the 49 ms road phase), byte diff mean 1.6/255 levels max 12 over 3512 bytes, dHash
           distance 0/64 on all six regress frames, frame eyeballed intact. Baseline re-blessed for this cause.
           Downstream arithmetic is unchanged. */
        static _Atomic int tex_fast = -1;   /* atomic: see no_filt above */
        int tex_fast_v = atomic_load_explicit(&tex_fast, memory_order_relaxed);
        if (tex_fast_v < 0) { const char *e = getenv("WU_TEXFAST"); tex_fast_v = !(e && e[0] == '0'); atomic_store_explicit(&tex_fast, tex_fast_v, memory_order_relaxed); }   /* default on; WU_TEXFAST=0 is the direct-form A/B control */
        double b0d = 0.0, b1d = 0.0, db0d = 0.0, db1d = 0.0;
        {
            double py = (double)y + 0.5, lo = TEX_SPAN_INF, hi = -TEX_SPAN_INF;
            const double exx[3] = { ax, bx, cx2 }, eyy[3] = { ay, by, cy2 };
            int nv = (int)(sizeof(exx) / sizeof(exx[0]));
            for (int e = 0; e < nv; ++e) {
                double x_0 = exx[e], y_0 = eyy[e], x_1 = exx[(e + 1) % nv], y_1 = eyy[(e + 1) % nv];
                if (y_0 == y_1) continue;
                double tt = (py - y_0) / (y_1 - y_0);
                if (tt < 0.0 || tt > 1.0) continue;
                double xi = x_0 + tt * (x_1 - x_0);
                if (xi < lo) lo = xi;
                if (xi > hi) hi = xi;
            }
            if (lo > hi) continue;
            sx0 = (int)floor(lo) - 1;
            sx1 = (int)ceil(hi) + 1;
            if (sx0 < x0) sx0 = x0;
            if (sx1 > x1) sx1 = x1;
        }
        if (tex_fast_v && sx0 <= sx1) {
            float px = (float)sx0 + 0.5f, py = (float)y + 0.5f;
            b0d = ((bx - px) * (cy2 - py) - (cx2 - px) * (by - py)) * inv;
            b1d = ((cx2 - px) * (ay - py) - (ax - px) * (cy2 - py)) * inv;
            db0d = (double)(by - cy2) * (double)inv;
            db1d = (double)(cy2 - ay) * (double)inv;
        }
        for (int x = sx0; x <= sx1; ++x) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f;
            float b0, b1;
            if (tex_fast_v) {
                b0 = (float)b0d; b1 = (float)b1d; b0d += db0d; b1d += db1d;
            } else {
                b0 = ((bx - px) * (cy2 - py) - (cx2 - px) * (by - py)) * inv;
                b1 = ((cx2 - px) * (ay - py) - (ax - px) * (cy2 - py)) * inv;
            }
            float b2 = 1.0f - b0 - b1;
            if (b0 < 0.0f || b1 < 0.0f || b2 < 0.0f) continue;
            /* eps, not zero: the two halves compute the shared edge in opposite vertex order, so they disagree by
               an ULP and a pixel lying on the line was claimed by both — two pixels emitted twice (4.0 + 4.0) in the
               first version of this rule. 1e-6 of a triangle is far below a pixel, so no gap opens. */
            if (excl == 0 ? (b0 <= TEX_EPS) : excl == 1 ? (b1 <= TEX_EPS) : excl == 2 ? (b2 <= TEX_EPS) : 0) continue;
            float iz = b0 * iza + b1 * izb + b2 * izc;
            if (iz <= 0.0f) continue;
            float z = affine ? zfix : wu_rcp(iz);
            int i = y * f->w + x;
            if (emit) {
                /* emission: depth-READ only, and additive, so two overlapping glows add like light does */
                if (!f->emis || z > f->zb[i] + 1e-3f) continue;
            } else if (z >= f->zb[i]) {
                continue;
            }
            float uu, ev;
            if (affine) {                                      /* z is constant: no divide, no multiply by it */
                uu = b0 * ua + b1 * ub + b2 * uc;
                ev = b0 * eva + b1 * evb + b2 * evc;
            } else {
                uu = (b0 * ua + b1 * ub + b2 * uc) * z;         /* divide by interpolated 1/z: the perspective fix */
                ev = (b0 * eva + b1 * evb + b2 * evc) * z;
            }
#ifdef WU_TEX_DEBUG
            if (y == 60 && (x % 10) == 0) printf("  x %3d  z %.3f  u %.4f  v %.4f\n", x, (double)z, (double)uu, (double)ev);
#endif
            float s[3];
            if (!tex_sample(sview, uu, ev, s)) return;
            if (emit) {
                for (int k = 0; k < 3; ++k) f->emis[i * TEX_CH + k] += s[k] * tint[k];
                if (f->emis_z && (f->emis_z[i] == 0.0f || z < f->emis_z[i])) f->emis_z[i] = z;
                (*written)++;
                continue;                                  /* an emitter is not a surface: no depth write */
            }
            f->zb[i] = z;
            /* PIXEL PICKER, EXACT. Reports only the fragment that WON the depth test at this pixel, with the fragment's
               own depth and its interpolated world position -- not the quad's bounding box and centroid, which is what
               the first version reported and why it named a 25 m backdrop panel as the object 5 m from the camera.
               `WU_PICK=x,y`. */
            if (atomic_load(&pick_x_px) >= 0 && x == atomic_load(&pick_x_px) && y == atomic_load(&pick_y_px))
                fprintf(stderr, "PICK tex %dx%d tint %.2f %.2f %.2f z %.3f world %.2f %.2f %.2f\n",
                        t ? t->w : 0, t ? t->h : 0, (double)tint[0], (double)tint[1], (double)tint[2], (double)z,
                        (double)(b0 * w[0].x + b1 * w[1].x + b2 * w[2].x),
                        (double)(b0 * w[0].y + b1 * w[1].y + b2 * w[2].y),
                        (double)(b0 * w[0].z + b1 * w[1].z + b2 * w[2].z));
            f->alb[i * TEX_CH] = (uint8_t)(s[0] * tint[0] * TEX_BYTE_MAX + 0.5f);
            f->alb[i * TEX_CH + 1] = (uint8_t)(s[1] * tint[1] * TEX_BYTE_MAX + 0.5f);
            f->alb[i * TEX_CH + 2] = (uint8_t)(s[2] * tint[2] * TEX_BYTE_MAX + 0.5f);
            if (f->gnrm) {
                f->gnrm[i * TEX_CH] = wu_f16_encode(n.x); f->gnrm[i * TEX_CH + 1] = wu_f16_encode(n.y); f->gnrm[i * TEX_CH + 2] = wu_f16_encode(n.z);
            }
            if (f->gwp) {
                float pw = b0 * iza * z, qw = b1 * izb * z, rw = b2 * izc * z;
                f->gwp[i * TEX_CH] = pw * w[0].x + qw * w[1].x + rw * w[2].x;
                f->gwp[i * TEX_CH + 1] = pw * w[0].y + qw * w[1].y + rw * w[2].y;
                f->gwp[i * TEX_CH + 2] = pw * w[0].z + qw * w[1].z + rw * w[2].z;
            }
            (*written)++;
        }
    }
}

static int tex_quad_mode(Frame *f, Cam *cam, const Tex *t, const V3 c[4], V3 n, const float tint[3],
                         int two_sided, int emit, float u0, float v0, float du, float dv)
{
    pick_parse();
    if (!f || !f->zb || !f->alb || !cam || !t || !c) return 0;
    V3 nn = vnorm(n);
    V3 cen = vmul(vadd(vadd(c[0], c[1]), vadd(c[2], c[3])), 0.25f);
    if (!two_sided && vdot(nn, vsub(cam->eye, cen)) <= 0.0f) return 0;
    if (two_sided && vdot(nn, vsub(cam->eye, cen)) <= 0.0f) nn = v3(-nn.x, -nn.y, -nn.z); /* item 93/94: back face gets the flipped normal in gnrm */

    /* corner order is (0,0),(1,0),(1,1),(0,1) */
    static const float cu[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
    static const float cv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    static const int tri[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    float ti[3] = { 1.0f, 1.0f, 1.0f };
    const float *tn = tint ? tint : ti;
    { static _Atomic int tintdbg = -1; int td = atomic_load(&tintdbg);
      if (td < 0) { td = getenv("WU_TINTDBG") ? 1 : 0; atomic_store(&tintdbg, td); }
      if (td) {
        float sm[3] = { 0, 0, 0 };
        tex_sample(t, 0.5f, 0.5f, sm);
        fprintf(stderr, "tint %.3f %.3f %.3f  tex %dx%d centre %.3f %.3f %.3f\n",
                (double)tn[0], (double)tn[1], (double)tn[2], t->w, t->h,
                (double)sm[0], (double)sm[1], (double)sm[2]);
    } }
    int written = 0;
    for (int k = 0; k < 2; ++k) {
        V3 w[3];
        float u[3], vv3[3];
        for (int j = 0; j < 3; ++j) {
            int cj = tri[k][j];
            w[j] = c[cj];
            u[j] = u0 + cu[cj] * du;
            vv3[j] = v0 + cv[cj] * dv;
        }
        tex_tri(f, cam, t, w, u, vv3, nn, tn, k == 0 ? -1 : 2, emit, &written);
    }
    return written;
}

int tex_quad(Frame *f, Cam *cam, const Tex *t, const V3 c[4], V3 n, const float tint[3], int two_sided)
{
    /* 0 + u*1 is u exactly, so this is bit-identical to the pre-parameter version; the suite's texture checks were run before
       and after the parameter existed and neither moved. */
    return tex_quad_mode(f, cam, t, c, n, tint, two_sided, 0, 0.0f, 0.0f, 1.0f, 1.0f);
}

int tex_quad_uv(Frame *f, Cam *cam, const Tex *t, const V3 c[4], V3 n, const float tint[3], int two_sided,
                float u0, float v0, float du, float dv)
{
    return tex_quad_mode(f, cam, t, c, n, tint, two_sided, 0, u0, v0, du, dv);
}

int tex_quad_emit(Frame *f, Cam *cam, const Tex *t, const V3 c[4], V3 n, const float tint[3], int two_sided)
{
    return tex_quad_mode(f, cam, t, c, n, tint, two_sided, 1, 0.0f, 0.0f, 1.0f, 1.0f);
}
