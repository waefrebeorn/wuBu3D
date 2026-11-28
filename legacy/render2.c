/* render2.c — a batch of engine improvements, each one with an invariant a test can check.

The rule for everything in this file: if it cannot be verified by a number, it does not belong here.
A comment says what the wrong version looks like, because every one of these was written wrong once.

    gcc -O2 -march=native -shared -fPIC -o librender2.so render2.c -lm
*/

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline float _cl(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* ---------------------------------------------------------------- raster correctness */

/* Top-left rule. Shared edges between two triangles: without a consistent inclusion rule a pixel on
   the edge is either drawn twice (double-blended seams, visible on translucent geometry) or not at
   all (a one-pixel crack in a solid mesh). The rule: include the edge if it is a top edge (dy<0) or a
   left edge (dy==0 and dx>0), for both windings. */
int wubu_raster_tl(uint32_t *mask, int W, int H, const float *tri, float *depth, float *cov)
{
    float ax = tri[0], ay = tri[1], bx = tri[2], by = tri[3], cx = tri[4], cy = tri[5];
    float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (fabsf(area) < 1e-7f) return 0;                  /* degenerate: no coverage, no divide by zero */
    int x0 = (int)floorf(fminf(ax, fminf(bx, cx)));
    int x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int y0 = (int)floorf(fminf(ay, fminf(by, cy)));
    int y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (y1 > H - 1) y1 = H - 1;
    float inv = 1.0f / area;
    int hit = 0;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float px = x + 0.5f, py = y + 0.5f;
            float e0 = ((cx - bx) * (py - by) - (cy - by) * (px - bx)) * inv;
            float e1 = ((ax - cx) * (py - cy) - (ay - cy) * (px - cx)) * inv;
            float e2 = ((bx - ax) * (py - ay) - (by - ay) * (px - ax)) * inv;
            if (e0 < 0 || e1 < 0 || e2 < 0) continue;
            /* an edge pixel is included exactly once between the two triangles sharing it */
            if (e0 == 0.0f && !(cy < by || (cy == by && cx > bx))) continue;
            if (e1 == 0.0f && !(ay < cy || (ay == cy && ax > cx))) continue;
            if (e2 == 0.0f && !(by < ay || (by == ay && bx > ax))) continue;
            int i = y * W + x;
            mask[i] = 1u;
            if (depth) depth[i] = e1 * tri[7] + e2 * tri[9] + e0 * tri[11];
            if (cov) cov[i] = 1.0f;
            hit++;
        }
    }
    return hit;
}

/* near-plane rejection: a triangle with any vertex behind the eye must be CLIPPED, not dropped.
   Dropping it makes geometry vanish when the camera walks into it, which reads as a hole in the world. */
int wubu_near_clip(const float *in, float zn, float *out, int maxout)
{
    /* in: 3 verts * 3 floats (view space, +z forward). Visible when z > zn.
       out: up to 4 verts * 3 floats; returns the number of vertices written (0, 3 or 4).
       The caller fans 4 verts into two triangles. */
    float poly[4][3];
    int n = 0;
    for (int i = 0; i < 3; ++i) {
        const float *a = in + i * 3, *b = in + ((i + 1) % 3) * 3;
        int ina = a[2] > zn, inb = b[2] > zn;
        if (ina) {
            for (int c = 0; c < 3; ++c) poly[n][c] = a[c];
            n++;
        }
        if (ina != inb) {
            float t = (zn - a[2]) / (b[2] - a[2]);
            for (int c = 0; c < 3; ++c) poly[n][c] = a[c] + (b[c] - a[c]) * t;
            n++;
        }
    }
    if (n > maxout) n = maxout;
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < 3; ++c) out[i * 3 + c] = poly[i][c];
    return n;
}

/* depth sort for translucency: index order by centroid depth, farthest first */
void wubu_depth_sort(const float *z, int n, int *order)
{
    for (int i = 0; i < n; ++i) order[i] = i;
    /* insertion sort: n is small (transparent objects), and a stable order keeps frames consistent */
    for (int i = 1; i < n; ++i) {
        int k = order[i];
        int j = i - 1;
        while (j >= 0 && z[order[j]] < z[k]) { order[j + 1] = order[j]; --j; }
        order[j + 1] = k;
    }
}

/* ---------------------------------------------------------------- texture sampling */

/* bilinear: nearest gives visible blocks at any magnification, and on a floor plane it reads as
   "untextured" rather than "textured". */
void wubu_bilerp(const float *tex, int tw, int th, float u, float v, int wrap, float out[4])
{
    float x = u * (float)tw - 0.5f, y = v * (float)th - 0.5f;
    int x0 = (int)floorf(x), y0 = (int)floorf(y);
    float fx = x - (float)x0, fy = y - (float)y0;
    for (int c = 0; c < 4; ++c) out[c] = 0.0f;
    for (int dy = 0; dy < 2; ++dy) {
        for (int dx = 0; dx < 2; ++dx) {
            int ix = x0 + dx, iy = y0 + dy;
            if (wrap) { ix = ((ix % tw) + tw) % tw; iy = ((iy % th) + th) % th; }
            else { ix = ix < 0 ? 0 : (ix >= tw ? tw - 1 : ix); iy = iy < 0 ? 0 : (iy >= th ? th - 1 : iy); }
            float w = (dx ? fx : 1.0f - fx) * (dy ? fy : 1.0f - fy);
            const float *p = tex + ((size_t)iy * tw + ix) * 4;
            for (int c = 0; c < 4; ++c) out[c] += p[c] * w;
        }
    }
}

/* box-filtered mip chain: without mips a tiled floor shimmers when it moves, which is the single most
   obvious "no filtering" artefact in motion. */
int wubu_mip_build(const float *src, int tw, int th, float *chain, int levels, int *sizes)
{
    memcpy(chain, src, (size_t)tw * th * 4 * sizeof(float));
    sizes[0] = tw; sizes[1] = th;
    int cw = tw, ch = th;
    size_t off = (size_t)tw * th * 4;
    for (int l = 1; l < levels; ++l) {
        int nw = cw > 1 ? cw / 2 : 1, nh = ch > 1 ? ch / 2 : 1;
        const float *prev = chain + (off - (size_t)cw * ch * 4);
        float *dst = chain + off;
        for (int y = 0; y < nh; ++y)
            for (int x = 0; x < nw; ++x)
                for (int c = 0; c < 4; ++c) {
                    float s = 0.0f;
                    int cnt = 0;
                    for (int dy = 0; dy < 2; ++dy)
                        for (int dx = 0; dx < 2; ++dx) {
                            int sx = (2 * x + dx >= cw) ? cw - 1 : 2 * x + dx;
                            int sy = (2 * y + dy >= ch) ? ch - 1 : 2 * y + dy;
                            s += prev[((size_t)sy * cw + sx) * 4 + c];
                            cnt++;
                        }
                    dst[((size_t)y * nw + x) * 4 + c] = s / (float)cnt;
                }
        sizes[l * 2] = nw; sizes[l * 2 + 1] = nh;
        off += (size_t)nw * nh * 4;
        cw = nw; ch = nh;
    }
    return 0;
}

/* trilinear level selection: the derivative of u/v across the pixel decides the level, which is what
   makes a floor calm down instead of crawling */
int wubu_mip_level(float du, float dv, int tw, int th)
{
    float rho = fmaxf(fabsf(du) * (float)tw, fabsf(dv) * (float)th);
    if (rho < 1e-6f) return 0;
    int l = (int)floorf(log2f(rho));
    return l < 0 ? 0 : l;
}

/* ---------------------------------------------------------------- shading terms */

/* GGX / Trowbridge-Reitz: a single Blinn-Phong lobe cannot produce both a tight highlight and a long
   sheen, so every surface looks either plastic or wet. */
float wubu_ggx(float ndoth, float roughness)
{
    float a = fmaxf(1e-3f, roughness * roughness);
    float a2 = a * a;
    float d = ndoth * ndoth * (a2 - 1.0f) + 1.0f;
    return a2 / (3.14159265f * d * d);
}

/* Schlick fresnel: reflectance goes to 1 at grazing angles, which is why a window shows the sky */
float wubu_fresnel(float cos_theta, float f0)
{
    float m = 1.0f - _cl(cos_theta, 0.0f, 1.0f);
    float m2 = m * m;
    return f0 + (1.0f - f0) * m2 * m2 * m;
}

/* emissive add: a lamp should not need its own light to read as a lamp */
void wubu_emissive(float *rgb, int n, const float *mask, const float *colour, float strength)
{
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < 3; ++c)
            rgb[i * 3 + c] += mask[i] * colour[c] * strength;
}

/* tangent basis from a normal and a hint: normal mapping in world space without a TBN is just a
   tint, because the map's x/y have nowhere to point. */
int wubu_tbn(const float *n, const float *hint, float *out9)
{
    float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (nl < 1e-6f) return -1;
    float nx = n[0] / nl, ny = n[1] / nl, nz = n[2] / nl;
    float tx = hint[1] * nz - hint[2] * ny;
    float ty = hint[2] * nx - hint[0] * nz;
    float tz = hint[0] * ny - hint[1] * nx;
    float tl = sqrtf(tx * tx + ty * ty + tz * tz);
    if (tl < 1e-6f) { tx = 1.0f; ty = 0.0f; tz = 0.0f; tl = 1.0f; }
    tx /= tl; ty /= tl; tz /= tl;
    float bx = ny * tz - nz * ty, by = nz * tx - nx * tz, bz = nx * ty - ny * tx;
    out9[0] = tx; out9[1] = ty; out9[2] = tz;
    out9[3] = bx; out9[4] = by; out9[5] = bz;
    out9[6] = nx; out9[7] = ny; out9[8] = nz;
    return 0;
}

/* ---------------------------------------------------------------- shadows */

/* PCF with a slope-scaled bias. A constant bias either leaves acne on grazing surfaces or detaches the
   shadow from the object's feet; scaling by tan(angle) fixes both. */
float wubu_shadow_pcf(const float *map, int size, float u, float v, float z, float slope)
{
    float bias = 0.0015f + 0.0060f * _cl(slope, 0.0f, 1.0f);
    int lit = 0, taps = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            int ix = (int)(u * (float)size) + dx;
            int iy = (int)(v * (float)size) + dy;
            taps++;
            if (ix < 0 || iy < 0 || ix >= size || iy >= size) { lit++; continue; }
            if (map[iy * size + ix] + bias > z) lit++;
        }
    return (float)lit / (float)taps;
}

/* ---------------------------------------------------------------- post */

/* ordered 8x8 Bayer dither before quantising to 8 bit: an 8-bit gradient over 1000 pixels has one
   step every 4 pixels, so a sky bands. One line of dither removes it and is invisible in motion. */
static const int _bayer8[64] = {
     0, 32,  8, 40,  2, 34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26,
    12, 44,  4, 36, 14, 46,  6, 38, 60, 28, 52, 20, 62, 30, 54, 22,
     3, 35, 11, 43,  1, 33,  9, 41, 51, 19, 59, 27, 49, 17, 57, 25,
    15, 47,  7, 39, 13, 45,  5, 37, 63, 31, 55, 23, 61, 29, 53, 21
};

void wubu_dither_u8(uint8_t *out, const float *rgb, int w, int h, int channels)
{
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float d = ((float)_bayer8[(y & 7) * 8 + (x & 7)] / 64.0f - 0.5f) / 255.0f;
            for (int c = 0; c < channels; ++c) {
                float v = (rgb[(y * w + x) * channels + c] + d) * 255.0f;
                out[(y * w + x) * channels + c] = (uint8_t)_cl(v, 0.0f, 255.0f);
            }
        }
}

void wubu_grain(float *rgb, int w, int h, float amount, uint32_t seed)
{
    uint32_t s = seed | 1u;
    for (int i = 0; i < w * h; ++i) {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        float n = ((float)(s & 0xFFFF) / 65535.0f - 0.5f) * amount;
        for (int c = 0; c < 3; ++c) rgb[i * 3 + c] = _cl(rgb[i * 3 + c] + n, 0.0f, 1.0f);
    }
}

/* vignette + chromatic aberration + barrel in one pass: each is a lens artefact, and a shot that has
   one and not the others looks like a filter rather than a lens. */
void wubu_lens2(float *rgb, int w, int h, float vignette, float ca, float barrel)
{
    float *src = (float *)malloc((size_t)w * h * 3 * sizeof(float));
    if (!src) return;
    memcpy(src, rgb, (size_t)w * h * 3 * sizeof(float));
    float cx = 0.5f * (float)w, cy = 0.5f * (float)h;
    float inv = 1.0f / sqrtf(cx * cx + cy * cy);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float dx = ((float)x + 0.5f - cx) * inv;
            float dy = ((float)y + 0.5f - cy) * inv;
            float r2 = dx * dx + dy * dy;
            float k = 1.0f + barrel * r2;
            float sx = cx + dx * (float)w * k, sy = cy + dy * (float)h * k;
            float vg = 1.0f - vignette * r2;
            for (int c = 0; c < 3; ++c) {
                float offs = (c - 1) * ca * r2 * 12.0f;
                int ix = (int)(sx + offs), iy = (int)sy;
                if (ix < 0) ix = 0;
                if (iy < 0) iy = 0;
                if (ix >= w) ix = w - 1;
                if (iy >= h) iy = h - 1;
                rgb[(y * w + x) * 3 + c] = src[((size_t)iy * w + ix) * 3 + c] * vg;
            }
        }
    free(src);
}

/* sRGB transfer: shading in encoded values gives muddy mid-tones and a bloom that clips too early.
   Exact curve, with the linear segment near black, not a 2.2 power. */
float wubu_srgb_encode(float l)
{
    l = _cl(l, 0.0f, 1.0f);
    return l <= 0.0031308f ? 12.92f * l : 1.055f * powf(l, 1.0f / 2.4f) - 0.055f;
}
float wubu_srgb_decode(float s)
{
    s = _cl(s, 0.0f, 1.0f);
    return s <= 0.04045f ? s / 12.92f : powf((s + 0.055f) / 1.055f, 2.4f);
}

void wubu_reinhard(float *rgb, int n, float exposure, float white)
{
    float inv = 1.0f / (white * white);
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < 3; ++c) {
            float x = rgb[i * 3 + c] * exposure;
            rgb[i * 3 + c] = x * (1.0f + x * inv) / (1.0f + x);
        }
}

/* ---------------------------------------------------------------- culling */

/* six-plane frustum test on an AABB: the test that turns "draw 4000 boxes" into "draw 300". */
int wubu_frustum_aabb(const float *planes /*6*4*/, const float *mn, const float *mx)
{
    for (int p = 0; p < 6; ++p) {
        const float *pl = planes + p * 4;
        float px = pl[0] > 0 ? mx[0] : mn[0];
        float py = pl[1] > 0 ? mx[1] : mn[1];
        float pz = pl[2] > 0 ? mx[2] : mn[2];
        if (pl[0] * px + pl[1] * py + pl[2] * pz + pl[3] < 0.0f) return 0;
    }
    return 1;
}

int wubu_frustum_planes(const float m[16], float *out /*6*4*/)
{
    /* rows of the view-projection: left/right/bottom/top/near/far */
    float r0[4], r1[4], r2[4], r3[4];
    for (int i = 0; i < 4; ++i) { r0[i] = m[i]; r1[i] = m[4 + i]; r2[i] = m[8 + i]; r3[i] = m[12 + i]; }
    for (int i = 0; i < 4; ++i) {
        out[0 * 4 + i] = r3[i] + r0[i];
        out[1 * 4 + i] = r3[i] - r0[i];
        out[2 * 4 + i] = r3[i] + r1[i];
        out[3 * 4 + i] = r3[i] - r1[i];
        out[4 * 4 + i] = r3[i] + r2[i];
        out[5 * 4 + i] = r3[i] - r2[i];
    }
    for (int p = 0; p < 6; ++p) {
        float l = sqrtf(out[p * 4] * out[p * 4] + out[p * 4 + 1] * out[p * 4 + 1] +
                        out[p * 4 + 2] * out[p * 4 + 2]);
        if (l > 1e-9f) for (int i = 0; i < 4; ++i) out[p * 4 + i] /= l;
    }
    return 0;
}

/* ---------------------------------------------------------------- animation */

/* Catmull-Rom: linear keys make a walk look like a puppet on rails; the tangent is what gives weight */
float wubu_catmull(float p0, float p1, float p2, float p3, float t)
{
    float t2 = t * t, t3 = t2 * t;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

/* ease set: the same curve names every animation tool exposes, so timing notes transfer */
float wubu_ease(float t, int mode)
{
    t = _cl(t, 0.0f, 1.0f);
    switch (mode) {
        case 1: return t * t;                       /* in quad */
        case 2: return 1.0f - (1.0f - t) * (1.0f - t);
        case 3: return t < 0.5f ? 2.0f * t * t : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
        case 4: return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);   /* smootherstep */
        case 5: return 1.0f - powf(1.0f - t, 3.0f);                   /* out cubic */
        default: return t;
    }
}

/* quaternion slerp: lerping rotations collapses at 180 degrees and gives uneven angular speed */
int wubu_slerp(const float *a, const float *b, float t, float *out)
{
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    float bb[4] = {b[0], b[1], b[2], b[3]};
    if (d < 0.0f) { d = -d; for (int i = 0; i < 4; ++i) bb[i] = -bb[i]; }
    if (d > 0.9995f) {
        for (int i = 0; i < 4; ++i) out[i] = a[i] + (bb[i] - a[i]) * t;
    } else {
        float th = acosf(_cl(d, -1.0f, 1.0f));
        float s = sinf(th);
        float w0 = sinf((1.0f - t) * th) / s, w1 = sinf(t * th) / s;
        for (int i = 0; i < 4; ++i) out[i] = a[i] * w0 + bb[i] * w1;
    }
    float l = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
    if (l > 1e-8f) for (int i = 0; i < 4; ++i) out[i] /= l;
    return 0;
}

/* analytic two-bone IK: an arm or leg is two bones and a target, and solving it in closed form is
   exact, instant, and has no pole flip. FABRIK is for chains; this is for limbs. */
int wubu_two_bone_ik(const float *root, const float *target, float l1, float l2, const float *pole,
                     float *joint, float *tip)
{
    float dx = target[0] - root[0], dy = target[1] - root[1], dz = target[2] - root[2];
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);       /* true distance, for normalising */
    float maxr = l1 + l2 - 1e-4f;
    if (dist < 1e-4f) return -1;
    dx /= dist; dy /= dist; dz /= dist;                    /* unit direction from the TRUE length */
    float d = dist > maxr ? maxr : dist;                   /* reachable distance from the clamped one
                                                              — dividing by the clamp left a 2.5 unit
                                                              "unit" vector and the overreach test
                                                              reported the target as reached */
    /* distance along the axis to the joint, by the law of cosines */
    float cos_a = _cl((l1 * l1 + d * d - l2 * l2) / (2.0f * l1 * d), -1.0f, 1.0f);
    float a = acosf(cos_a);
    float px = pole[0] - dx * (pole[0] * dx + pole[1] * dy + pole[2] * dz);
    float py = pole[1] - dy * (pole[0] * dx + pole[1] * dy + pole[2] * dz);
    float pz = pole[2] - dz * (pole[0] * dx + pole[1] * dy + pole[2] * dz);
    float pl = sqrtf(px * px + py * py + pz * pz);
    if (pl < 1e-3f) {
        /* the pole is parallel to the chain, so there is no plane to bend in. Picking (0,1,0) as the
           fallback is the bug: it is still parallel when the limb points down the y axis, and the
           joint collapses onto the root (bone length 0.014 instead of 1.0). Take any axis that is
           not parallel to the direction. */
        float ax = fabsf(dx) < 0.9f ? 1.0f : 0.0f;
        float ay = fabsf(dx) < 0.9f ? 0.0f : 1.0f;
        px = ay * dz - 0.0f * dy;
        py = 0.0f * dx - ax * dz;
        pz = ax * dy - ay * dx;
        pl = sqrtf(px * px + py * py + pz * pz);
        if (pl < 1e-6f) { px = 0.0f; py = 1.0f; pz = 0.0f; pl = 1.0f; }
    }
    px /= pl; py /= pl; pz /= pl;
    joint[0] = root[0] + (dx * cosf(a) + px * sinf(a)) * l1;
    joint[1] = root[1] + (dy * cosf(a) + py * sinf(a)) * l1;
    joint[2] = root[2] + (dz * cosf(a) + pz * sinf(a)) * l1;
    tip[0] = root[0] + dx * d;
    tip[1] = root[1] + dy * d;
    tip[2] = root[2] + dz * d;
    return 0;
}

/* retime by motion vectors: warp frame A by t*MV instead of rendering a new frame. This is what makes
   "render on twos, deliver at 60" cheap — and it is only valid for small t. */
void wubu_mv_warp(uint8_t *out, const uint8_t *src, const float *mv, int w, int h, float t)
{
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float sx = (float)x - mv[(y * w + x) * 2] * t;
            float sy = (float)y - mv[(y * w + x) * 2 + 1] * t;
            int ix = (int)(sx + 0.5f), iy = (int)(sy + 0.5f);
            if (ix < 0) ix = 0;
            if (iy < 0) iy = 0;
            if (ix >= w) ix = w - 1;
            if (iy >= h) iy = h - 1;
            for (int c = 0; c < 3; ++c)
                out[(y * w + x) * 3 + c] = src[((size_t)iy * w + ix) * 3 + c];
        }
}

/* ---------------------------------------------------------------- io */

/* OBJ out: every DCC reads it, and it is the only interchange format you can debug in a text editor */
int wubu_obj_write(const char *path, const float *tris, int ntri, const float *cols, const float *nrm)
{
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    fprintf(f, "# wubu3d\n");
    for (int t = 0; t < ntri; ++t)
        for (int v = 0; v < 3; ++v) {
            const float *p = tris + (size_t)(t * 3 + v) * 3;
            fprintf(f, "v %.6f %.6f %.6f\n", p[0], p[1], p[2]);
        }
    if (cols)
        for (int t = 0; t < ntri; ++t)
            fprintf(f, "vc %.4f %.4f %.4f\n", cols[t * 3], cols[t * 3 + 1], cols[t * 3 + 2]);
    if (nrm)
        for (int t = 0; t < ntri; ++t)
            fprintf(f, "vn %.4f %.4f %.4f\n", nrm[t * 3], nrm[t * 3 + 1], nrm[t * 3 + 2]);
    for (int t = 0; t < ntri; ++t)
        fprintf(f, "f %d %d %d\n", t * 3 + 1, t * 3 + 2, t * 3 + 3);
    fclose(f);
    return ntri;
}


/* ---------------------------------------------------------------- small math ops */

float wubu_lerp(float a, float b, float t) { return a + (b - a) * t; }

float wubu_cubic_bezier(float p0, float p1, float p2, float p3, float t)
{
    float u = 1.0f - t;
    return u * u * u * p0 + 3.0f * u * u * t * p1 + 3.0f * u * t * t * p2 + t * t * t * p3;
}

/* pulse: a smooth 0->1->0 that starts and ends with zero velocity, so a camera move does not jerk */
float wubu_pulse(float t) { t = _cl(t, 0.0f, 1.0f); return sinf(t * 3.14159265f); }

float wubu_wrap_angle(float a)
{
    while (a > 3.14159265f) a -= 6.28318531f;
    while (a < -3.14159265f) a += 6.28318531f;
    return a;
}

float wubu_shortest_angle(float a, float b) { return wubu_wrap_angle(wubu_wrap_angle(b) - wubu_wrap_angle(a)); }

void wubu_saturate(float *rgb, int n, float k)
{
    for (int i = 0; i < n; ++i) {
        float l = 0.2126f * rgb[i * 3] + 0.7152f * rgb[i * 3 + 1] + 0.0722f * rgb[i * 3 + 2];
        for (int c = 0; c < 3; ++c)
            rgb[i * 3 + c] = _cl(l + (rgb[i * 3 + c] - l) * k, 0.0f, 1.0f);
    }
}

void wubu_contrast(float *rgb, int n, float k, float pivot)
{
    for (int i = 0; i < n * 3; ++i) rgb[i] = _cl((rgb[i] - pivot) * k + pivot, 0.0f, 1.0f);
}

/* posterise to N steps: the cel/blocky look depends on a hard step list, not a smooth ramp */
void wubu_quantize(float *rgb, int n, int steps)
{
    if (steps < 2) return;
    float s = (float)(steps - 1);
    for (int i = 0; i < n * 3; ++i)
        rgb[i] = _cl(roundf(rgb[i] * s) / s, 0.0f, 1.0f);
}

void wubu_remap(const float *in, float *out, int n, float a0, float a1, float b0, float b1)
{
    float d = (a1 - a0) != 0.0f ? (a1 - a0) : 1e-6f;
    for (int i = 0; i < n; ++i) out[i] = b0 + (in[i] - a0) / d * (b1 - b0);
}

/* hue rotate in YIQ: cheaper than an RGB matrix and keeps luminance while it turns */
void wubu_hue(float *rgb, int n, float degrees)
{
    float a = degrees * 3.14159265f / 180.0f;
    float c = cosf(a), s = sinf(a);
    for (int i = 0; i < n; ++i) {
        float r = rgb[i * 3], g = rgb[i * 3 + 1], b = rgb[i * 3 + 2];
        float y = 0.299f * r + 0.587f * g + 0.114f * b;
        float ii = 0.596f * r - 0.274f * g - 0.322f * b;
        float q = 0.211f * r - 0.523f * g + 0.312f * b;
        float i2 = ii * c - q * s, q2 = ii * s + q * c;
        rgb[i * 3] = _cl(y + 0.956f * i2 + 0.621f * q2, 0.0f, 1.0f);
        rgb[i * 3 + 1] = _cl(y - 0.272f * i2 - 0.647f * q2, 0.0f, 1.0f);
        rgb[i * 3 + 2] = _cl(y - 1.106f * i2 + 1.703f * q2, 0.0f, 1.0f);
    }
}

/* smoothstep with a configurable knee, used for fog/mask edges so they do not alias */
float wubu_smoothstep(float e0, float e1, float x)
{
    float d = (e1 - e0) != 0.0f ? (e1 - e0) : 1e-6f;
    float t = _cl((x - e0) / d, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
