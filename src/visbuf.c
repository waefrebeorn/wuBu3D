/* visbuf.c — visibility-buffer rasterisation, then shade only what survived.

Measured reason this exists: on a 1188-triangle scene at 480x720 the forward path shaded 289,989
fragments to produce 84,182 visible pixels — overdraw 3.44x, so 71% of the shading work was on
fragments nobody sees. Shading is the expensive part (lights, shadow taps, fog exp); rasterising is
cheap. Split them.

Method (Burns & Hunt, "The Visibility Buffer", JCGT 2015; edge functions and hierarchical tile
rejection after Fabian Giesen, "Optimizing the basic rasterizer", 2013):
  1. rasterise triangles into a depth buffer + a triangle id per pixel, no shading at all
  2. collect the visible pixels into a compact list
  3. shade exactly that list

The barycentrics are stored during rasterisation, so the shading pass never re-derives them.

    gcc -O3 -march=native -funroll-loops -shared -fPIC -o libvisbuf.so visbuf.c -lm
*/

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static inline float _cl(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

typedef struct {
    float sx, sy, z, wx, wy, wz, nx, ny, nz, u, v;
} V11;

/* per-pixel shading inputs, written once by the raster and read once by the shader */
int wubu_vis_raster(float *zb, int32_t *tri, float *bary, uint32_t *count, int W, int H,
                    const float *verts, int ntri)
{
    int drawn = 0;
    for (int t = 0; t < ntri; ++t) {
        const V11 *a = (const V11 *)(verts + (size_t)t * 3 * 11);
        const V11 *b = a + 1, *c = a + 2;
        float area = (b->sx - a->sx) * (c->sy - a->sy) - (c->sx - a->sx) * (b->sy - a->sy);
        if (fabsf(area) < 1e-7f) continue;
        float inv = 1.0f / area;

        int x0 = (int)floorf(fminf(a->sx, fminf(b->sx, c->sx)));
        int x1 = (int)ceilf(fmaxf(a->sx, fmaxf(b->sx, c->sx)));
        int y0 = (int)floorf(fminf(a->sy, fminf(b->sy, c->sy)));
        int y1 = (int)ceilf(fmaxf(a->sy, fmaxf(b->sy, c->sy)));
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > W - 1) x1 = W - 1;
        if (y1 > H - 1) y1 = H - 1;

        /* barycentric edge functions, evaluated once at the tile origin and stepped per pixel. This is
           the incremental part: 3 adds per pixel instead of 3 multiplies and 2 subtracts each. */
        for (int ty = y0 & ~7; ty <= y1; ty += 8) {
            for (int tx = x0 & ~7; tx <= x1; tx += 8) {
                int px0 = tx < x0 ? x0 : tx;
                int py0 = ty < y0 ? y0 : ty;
                int px1 = tx + 7 > x1 ? x1 : tx + 7;
                int py1 = ty + 7 > y1 ? y1 : ty + 7;
                if (px0 > px1 || py0 > py1) continue;

                /* hierarchical reject: if all four tile corners are on the same side of ONE edge, the
                   whole tile is outside and no pixel in it gets a barycentric. Four evaluations per
                   tile instead of 64 per pixel. */
                float cx[4] = {(float)px0, (float)(px1 + 1), (float)(px1 + 1), (float)px0};
                float cy[4] = {(float)py0, (float)py0, (float)(py1 + 1), (float)(py1 + 1)};
                int outside = 0;
                for (int e = 0; e < 3; ++e) {
                    const V11 *p = (e == 0) ? b : (e == 1 ? c : a);
                    const V11 *q = (e == 0) ? c : (e == 1 ? a : b);
                    int neg = 1, pos = 1;
                    for (int k = 0; k < 4; ++k) {
                        float d = ((q->sx - p->sx) * (cy[k] - p->sy) - (q->sy - p->sy) * (cx[k] - p->sx)) * inv;
                        if (d >= 0.0f) neg = 0;
                        if (d < 0.0f) pos = 0;
                    }
                    /* neg = every corner had d < 0 -> the whole tile is on the outside of this edge.
                       pos is the opposite case: every corner is inside, which is a fast ACCEPT. Testing
                       "neg || pos" threw away almost every covered tile — 481 pixels survived out of
                       84,182. */
                    if (neg) { outside = 1; break; }
                }
                if (outside) continue;

                /* w0 = area(P,B,C)/area(A,B,C) = cross(B-P, C-P). Writing cross(C-P, B-P) instead is
                   the classic sign flip: it evaluates NEGATIVE for an interior point, so the inside
                   test r0>=0 rejects every covered pixel and only a handful of triangles survive.
                   Derivatives follow from the same form. */
                float e0x = (b->sy - c->sy) * inv, e0y = -(b->sx - c->sx) * inv;
                float e1x = (c->sy - a->sy) * inv, e1y = -(c->sx - a->sx) * inv;
                float e2x = (a->sy - b->sy) * inv, e2y = -(a->sx - b->sx) * inv;
                float px = (float)px0 + 0.5f, py = (float)py0 + 0.5f;
                float w0 = ((b->sx - px) * (c->sy - py) - (c->sx - px) * (b->sy - py)) * inv;
                float w1 = ((c->sx - px) * (a->sy - py) - (a->sx - px) * (c->sy - py)) * inv;
                float w2 = 1.0f - w0 - w1;
                for (int y = py0; y <= py1; ++y) {
                    float r0 = w0, r1 = w1, r2 = w2;
                    for (int x = px0; x <= px1; ++x) {
                        if (r0 >= 0.0f && r1 >= 0.0f && r2 >= 0.0f) {
                            float z = 1.0f / (r0 / a->z + r1 / b->z + r2 / c->z);
                            int i = y * W + x;
                            if (z < zb[i]) {
                                zb[i] = z;
                                tri[i] = t;
                                bary[i * 3] = r0;
                                bary[i * 3 + 1] = r1;
                                bary[i * 3 + 2] = r2;
                                drawn++;
                            }
                        }
                        r0 += e0x;
                        r1 += e1x;
                        r2 += e2x;
                    }
                    w0 += e0y;
                    w1 += e1y;
                    w2 += e2y;
                }
            }
        }
    }
    if (count) *count = (uint32_t)drawn;
    return drawn;
}

/* compact the visible pixels: one pass over the id buffer, no branch per pixel in the shader */
int wubu_vis_gather(const int32_t *tri, int W, int H, int32_t *px, int max)
{
    int n = 0;
    for (int i = 0; i < W * H; ++i)
        if (tri[i] >= 0) {
            if (n < max) px[n] = i;
            n++;
        }
    return n;
}

/* ---- the shader, run only on gathered pixels. Same lighting model as shade_tri, but it takes the
   barycentrics instead of re-deriving them from the triangle. */
typedef struct {
    const float *lights;
    int nlights;
    float ambient, gain, rim, spec, gloss;
    const float *eye;
    const float *cols;
    const float *verts;
    const int32_t *tri;
    const float *bary;
    const float *smap;
    int ssize;
    float smat[12];
    float stan, sbias;
    float fogd, fogh;
    float fogc[3];
} ShadeCtx;

static inline float shadow_at(const ShadeCtx *c, float wx, float wy, float wz)
{
    if (!c->smap) return 1.0f;
    float x = c->smat[0] * wx + c->smat[1] * wy + c->smat[2] * wz + c->smat[3];
    float y = c->smat[4] * wx + c->smat[5] * wy + c->smat[6] * wz + c->smat[7];
    float z = c->smat[8] * wx + c->smat[9] * wy + c->smat[10] * wz + c->smat[11];
    if (z <= 0.05f) return 1.0f;
    float u = (x / (z * c->stan) * 0.5f + 0.5f) * (float)c->ssize;
    float v = (0.5f - y / (z * c->stan) * 0.5f) * (float)c->ssize;
    int ix = (int)u, iy = (int)v;
    if (ix < 0 || iy < 0 || ix >= c->ssize || iy >= c->ssize) return 1.0f;
    return (c->smap[iy * c->ssize + ix] + c->sbias > z) ? 1.0f : 0.0f;
}

int wubu_vis_shade(uint8_t *rgb, const float *zb, int W, int H, const int32_t *pxlist, int npx,
                   const float *verts, const int32_t *tri, const float *bary, const float *cols,
                   const float *lights, int nlights, float ambient, float gain, float rimk,
                   const float *eye, float spec_k, float gloss,
                   const float *smap, int ssize, const float *smat, float stan, float sbias,
                   float fogd, float fogh, const float *fogc)
{
    ShadeCtx c;
    c.lights = lights; c.nlights = nlights; c.ambient = ambient; c.gain = gain; c.rim = rimk;
    c.spec = spec_k; c.gloss = gloss; c.eye = eye; c.cols = cols; c.verts = verts; c.tri = tri;
    c.bary = bary; c.smap = smap; c.ssize = ssize; c.stan = stan; c.sbias = sbias;
    c.fogd = fogd; c.fogh = fogh;
    if (smat) for (int i = 0; i < 12; ++i) c.smat[i] = smat[i];
    for (int i = 0; i < 3; ++i) c.fogc[i] = fogc ? fogc[i] : 0.6f;

    for (int k = 0; k < npx; ++k) {
        int i = pxlist[k];
        int t = tri[i];
        if (t < 0) continue;
        const V11 *a = (const V11 *)(verts + (size_t)t * 3 * 11);
        const V11 *b = a + 1, *cc = a + 2;
        float w0 = bary[i * 3], w1 = bary[i * 3 + 1], w2 = bary[i * 3 + 2];
        float z = 1.0f / (w0 / a->z + w1 / b->z + w2 / cc->z);
        float pw = w0 / a->z * z, qw = w1 / b->z * z, rw = w2 / cc->z * z;

        float wx = pw * a->wx + qw * b->wx + rw * cc->wx;
        float wy = pw * a->wy + qw * b->wy + rw * cc->wy;
        float wz = pw * a->wz + qw * b->wz + rw * cc->wz;
        float nx = pw * a->nx + qw * b->nx + rw * cc->nx;
        float ny = pw * a->ny + qw * b->ny + rw * cc->ny;
        float nz = pw * a->nz + qw * b->nz + rw * cc->nz;
        float nl = sqrtf(nx * nx + ny * ny + nz * nz);
        if (nl > 1e-6f) { nx /= nl; ny /= nl; nz /= nl; }

        const float *base = cols + (size_t)t * 3;
        float br = base[0], bg = base[1], bb = base[2];
        float s = ambient, spec = 0.0f;
        float ex = c.eye[0] - wx, ey = c.eye[1] - wy, ez = c.eye[2] - wz;
        float el = sqrtf(ex * ex + ey * ey + ez * ez) + 1e-6f;
        ex /= el; ey /= el; ez /= el;

        float sh = shadow_at(&c, wx, wy, wz);
        for (int l = 0; l < c.nlights; ++l) {
            const float *L = c.lights + l * 4;
            float lx = L[0] - wx, ly = L[1] - wy, lz = L[2] - wz;
            float d = sqrtf(lx * lx + ly * ly + lz * lz) + 1e-4f;
            lx /= d; ly /= d; lz /= d;
            float ndl = nx * lx + ny * ly + nz * lz;
            if (ndl <= 0.0f) continue;
            float att = L[3] / (1.0f + d * d);
            s += ndl * att * c.gain;
            if (c.spec > 0.0f) {
                float hx = lx + ex, hy = ly + ey, hz = lz + ez;
                float hl = sqrtf(hx * hx + hy * hy + hz * hz) + 1e-6f;
                float ndh = (nx * hx + ny * hy + nz * hz) / hl;
                if (ndh > 0.0f) spec += powf(ndh, c.gloss) * c.spec * att;
            }
        }
        s *= (0.30f + 0.70f * sh);
        float rim = 0.0f;
        if (c.rim > 0.0f) {
            float f = 1.0f - fabsf(nx * ex + ny * ey + nz * ez);
            f = f * f * f;
            rim = c.rim * f;
        }
        float r = br * s + 255.0f * rim + 255.0f * spec;
        float g = bg * s + 255.0f * rim + 255.0f * spec;
        float bl = bb * s + 255.0f * rim + 255.0f * spec;
        if (c.fogd > 0.0f) {
            float hz = expf(-c.fogh * fmaxf(0.0f, wy));
            float t2 = 1.0f - expf(-c.fogd * z * hz);
            t2 = _cl(t2, 0.0f, 1.0f);
            r = r * (1.0f - t2) + 255.0f * c.fogc[0] * t2;
            g = g * (1.0f - t2) + 255.0f * c.fogc[1] * t2;
            bl = bl * (1.0f - t2) + 255.0f * c.fogc[2] * t2;
        }
        int o = i * 3;
        rgb[o] = (uint8_t)_cl(r, 0.0f, 255.0f);
        rgb[o + 1] = (uint8_t)_cl(g, 0.0f, 255.0f);
        rgb[o + 2] = (uint8_t)_cl(bl, 0.0f, 255.0f);
    }
    return npx;
}
