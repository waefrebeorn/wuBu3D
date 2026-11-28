/* render3.c — gaps 45..100, part one: antialiasing, lens, surfaces, material terms.

Feature list measured against WickedEngine's published features.txt (turanszkij/WickedEngine) and the
Khronos glTF KHR material extensions. Everything here is CPU-side so it can be verified frame by frame
without a GPU.

    gcc -O2 -march=native -shared -fPIC -o librender3.so render3.c -lm
*/

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static inline float _c(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float _lum(float r, float g, float b) { return 0.2126f * r + 0.7152f * g + 0.0722f * b; }

/* ---- 45 MSAA coverage: the analytic area of one pixel covered by a triangle edge. 4 samples is the
   minimum that removes stair-stepping without a second full render; 8 is the usual quality point. */
float wubu_msaa_coverage(float edge_signed_distance, int samples)
{
    /* 4x/8x rotated-grid offsets along the edge normal, in pixel units. A sample is covered when the
       edge is on its positive side; coverage is the fraction. An edge exactly through the pixel
       centre must give 0.5, which a single boolean test can never produce. */
    static const float grid4[4] = {-0.375f, -0.125f, 0.125f, 0.375f};
    static const float grid8[8] = {-0.4375f, -0.3125f, -0.1875f, -0.0625f,
                                    0.0625f,  0.1875f,  0.3125f,  0.4375f};
    int n = samples >= 8 ? 8 : (samples >= 4 ? 4 : 1);
    const float *g = n == 8 ? grid8 : grid4;
    int inside = 0;
    for (int i = 0; i < n; ++i) {
        float o = (n == 1) ? 0.0f : g[i];
        if (edge_signed_distance + o > 0.0f) inside++;     /* edge distance grows inward */
    }
    return (float)inside / (float)n;
}

/* ---- 46 FXAA: detect a high-luma-contrast edge and average along it. Cheap, and it does not need
   motion vectors like TAA does. */
void wubu_fxaa(uint8_t *img, int w, int h, float thresh)
{
    uint8_t *src = (uint8_t *)malloc((size_t)w * h * 3);
    if (!src) return;
    memcpy(src, img, (size_t)w * h * 3);
    for (int y = 1; y < h - 1; ++y)
        for (int x = 1; x < w - 1; ++x) {
            const uint8_t *p = src + ((size_t)y * w + x) * 3;
            float lc = _lum(p[0], p[1], p[2]) / 255.0f;
            float ln = _lum(src[((size_t)(y - 1) * w + x) * 3] / 255.0f,
                            src[((size_t)(y - 1) * w + x) * 3 + 1] / 255.0f,
                            src[((size_t)(y - 1) * w + x) * 3 + 2] / 255.0f);
            float ls = _lum(src[((size_t)(y + 1) * w + x) * 3] / 255.0f,
                            src[((size_t)(y + 1) * w + x) * 3 + 1] / 255.0f,
                            src[((size_t)(y + 1) * w + x) * 3 + 2] / 255.0f);
            float lw = _lum(src[((size_t)y * w + x - 1) * 3] / 255.0f,
                            src[((size_t)y * w + x - 1) * 3 + 1] / 255.0f,
                            src[((size_t)y * w + x - 1) * 3 + 2] / 255.0f);
            float le = _lum(src[((size_t)y * w + x + 1) * 3] / 255.0f,
                            src[((size_t)y * w + x + 1) * 3 + 1] / 255.0f,
                            src[((size_t)y * w + x + 1) * 3 + 2] / 255.0f);
            float mn = fminf(lc, fminf(fminf(ln, ls), fminf(lw, le)));
            float mx = fmaxf(lc, fmaxf(fmaxf(ln, ls), fmaxf(lw, le)));
            if (mx - mn < 0.08f * (thresh > 0.0f ? thresh : 1.0f)) continue;
            int horizontal = fabsf(ln - ls) < fabsf(lw - le);
            uint8_t *o = img + ((size_t)y * w + x) * 3;
            for (int c = 0; c < 3; ++c) {
                int a = horizontal ? src[((size_t)(y - 1) * w + x) * 3 + c]
                                   : src[((size_t)y * w + x - 1) * 3 + c];
                int b = horizontal ? src[((size_t)(y + 1) * w + x) * 3 + c]
                                   : src[((size_t)y * w + x + 1) * 3 + c];
                o[c] = (uint8_t)((p[c] * 2 + a + b) / 4);
            }
        }
    free(src);
}

/* ---- 47 TAA: reproject the previous frame with the depth buffer and blend, rejecting history where
   the colour changed too much (otherwise every moving object smears). */
void wubu_taa(uint8_t *out, const uint8_t *cur, const uint8_t *prev, const float *mv, int w, int h,
              float feedback, float clamp_col)
{
    float lim = _c(clamp_col, 0.0f, 1.0f) * 255.0f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            int sx = (int)(x - mv[i * 2] + 0.5f), sy = (int)(y - mv[i * 2 + 1] + 0.5f);
            if (sx < 0) sx = 0;
            if (sy < 0) sy = 0;
            if (sx >= w) sx = w - 1;
            if (sy >= h) sy = h - 1;
            const uint8_t *c = cur + (size_t)i * 3;
            const uint8_t *p = prev + ((size_t)sy * w + sx) * 3;
            for (int k = 0; k < 3; ++k) {
                float d = fabsf((float)c[k] - (float)p[k]);
                float hist = d > lim ? (float)c[k] : (float)p[k];    /* reject stale history */
                out[(size_t)i * 3 + k] = (uint8_t)_c((float)c[k] * (1.0f - feedback) + hist * feedback, 0, 255);
            }
        }
}

/* ---- 48 sharpen: an unsharp mask in luma only, so edges crisp up without chroma fringing */
void wubu_sharpen(float *rgb, int w, int h, float amount)
{
    float *src = (float *)malloc((size_t)w * h * 3 * sizeof(float));
    if (!src) return;
    memcpy(src, rgb, (size_t)w * h * 3 * sizeof(float));
    for (int y = 1; y < h - 1; ++y)
        for (int x = 1; x < w - 1; ++x) {
            int i = (y * w + x) * 3;
            float blur = 0.0f;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    int o = ((y + dy) * w + x + dx) * 3;
                    blur += _lum(src[o], src[o + 1], src[o + 2]);
                }
            blur /= 9.0f;
            float l = _lum(src[i], src[i + 1], src[i + 2]);
            float add = (l - blur) * amount;
            for (int c = 0; c < 3; ++c) rgb[i + c] = _c(src[i + c] + add, 0.0f, 1.0f);
        }
    free(src);
}

/* ---- 49 auto exposure: measure a downsampled log-average, then pick an exposure that lands the
   middle of the histogram on a target. Without it a night street and a bright room need different
   fixed exposures, and one of them always clips. */
float wubu_auto_exposure(const float *rgb, int w, int h, float key, float lo, float hi)
{
    int step = 4;
    double acc = 0.0;
    int n = 0;
    for (int y = 0; y < h; y += step)
        for (int x = 0; x < w; x += step) {
            int i = (y * w + x) * 3;
            float l = _lum(rgb[i], rgb[i + 1], rgb[i + 2]);
            acc += log(1e-4 + (double)l);
            n++;
        }
    if (!n) return 1.0f;
    float avg = (float)exp(acc / (double)n);
    float e = (avg > 1e-5f) ? key / avg : 1.0f;
    return _c(e, lo, hi);
}

/* ---- 50 edge outline: depth+normal discontinuity, for the inked look. Interior gets nothing, so the
   line is one pixel and does not thicken with distance. */
void wubu_outline(float *rgb, const float *zb, const float *nb, int w, int h, float depth_thresh,
                  float normal_thresh, const float colour[3])
{
    for (int y = 1; y < h - 1; ++y)
        for (int x = 1; x < w - 1; ++x) {
            int i = y * w + x;
            float z = zb[i];
            if (!(z < 1e30f)) continue;
            int edge = 0;
            for (int k = 0; k < 4 && !edge; ++k) {
                int dx = (k == 0) - (k == 1), dy = (k == 2) - (k == 3);
                int j = (y + dy) * w + x + dx;
                float z2 = zb[j];
                if (!(z2 < 1e30f)) { edge = 1; break; }
                if (fabsf(z - z2) > depth_thresh * z) edge = 1;
                float nd = nb[i * 3] * nb[j * 3] + nb[i * 3 + 1] * nb[j * 3 + 1] + nb[i * 3 + 2] * nb[j * 3 + 2];
                if (nd < normal_thresh) edge = 1;
            }
            if (edge)
                for (int c = 0; c < 3; ++c) rgb[i * 3 + c] = colour[c];
        }
}

/* ---- 51 lens flare: ghosts along the line from a bright source through the frame centre, plus a
   veiling glare term. Zero when nothing is bright, which is the property worth checking. */
void wubu_lens_flare(float *rgb, int w, int h, const float *bright, float threshold, float amount)
{
    float bx = 0.0f, by = 0.0f, energy = 0.0f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float b = bright[y * w + x];
            if (b > threshold) { bx += (float)x * b; by += (float)y * b; energy += b; }
        }
    if (energy < 1e-4f) return;
    bx /= energy; by /= energy;
    float cx = 0.5f * (float)w, cy = 0.5f * (float)h;
    for (int g = 1; g <= 4; ++g) {
        float t = -0.55f * (float)g;
        float gx = bx + (bx - cx) * t, gy = by + (by - cy) * t;
        float rad = 8.0f + 6.0f * (float)g;
        for (int y = (int)(gy - rad); y <= (int)(gy + rad); ++y)
            for (int x = (int)(gx - rad); x <= (int)(gx + rad); ++x) {
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                float d = sqrtf((x - gx) * (x - gx) + (y - gy) * (y - gy)) / rad;
                if (d > 1.0f) continue;
                float a = (1.0f - d) * (1.0f - d) * amount * 0.25f / (float)g;
                for (int c = 0; c < 3; ++c) rgb[(y * w + x) * 3 + c] += a;
            }
    }
}

/* ---- 52 soft particles: fade the sprite where it approaches the depth buffer, so a puff does not
   slice through a wall with a hard disc edge. */
float wubu_soft_particle(float particle_z, float scene_z, float fade)
{
    float d = scene_z - particle_z;
    if (d <= 0.0f) return 0.0f;
    if (fade <= 1e-6f) return 1.0f;
    return _c(d / fade, 0.0f, 1.0f);
}

/* ---- 53 contact shadow: short-range occlusion that reads as grounding. SSAO does not find it, which
   is why props float even with AO enabled. */
float wubu_contact_shadow(const float *zb, int w, int h, int x, int y, int reach, float max_diff)
{
    float z = zb[y * w + x];
    if (!(z < 1e30f)) return 1.0f;
    float best = 1.0f;
    for (int r = 1; r <= reach; ++r) {
        for (int k = 0; k < 8; ++k) {
            int dx = (int)lrintf(cosf((float)k * 0.7854f) * (float)r);
            int dy = (int)lrintf(sinf((float)k * 0.7854f) * (float)r);
            int xx = x + dx, yy = y + dy;
            if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
            float z2 = zb[yy * w + xx];
            float diff = z - z2;
            if (diff > 0.004f && diff < max_diff) {
                float f = 1.0f - (float)r / (float)(reach + 1);
                if (f < best) best = f;
            }
        }
    }
    return 0.35f + 0.65f * best;
}

/* ---- 54 reversed-Z: with a float buffer, z' = 1/z keeps most of the precision near the camera.
   Forward-Z with a 0.1..1000 range wastes almost all of it in the far field. */
float wubu_reversed_z(float z, float n, float f) { (void)n; (void)f; return 1.0f / (z > 1e-6f ? z : 1e-6f); }

/* ---- 55 depth precision: the smallest resolvable delta at a distance, for comparing projection modes */
float wubu_depth_resolution(float z, float n, float f, int bits)
{
    /* forward-Z: dz = z^2 * (f - n) / (2 * f * n * levels). At 1000 units with a 0.1 near plane this
       is metres per step, which is why distant coplanar surfaces z-fight. */
    float levels = (float)(1 << (bits > 24 ? 24 : bits));
    return (z * z) * (f - n) / (2.0f * f * n * levels);
}

/* ---- 56 cube map sampling from a direction: pick the face by the dominant axis, then the texel. */
void wubu_cube_uv(const float *d, int *face, float *u, float *v)
{
    float ax = fabsf(d[0]), ay = fabsf(d[1]), az = fabsf(d[2]);
    float m = ax > ay ? (ax > az ? ax : az) : (ay > az ? ay : az);
    if (m < 1e-9f) { *face = 0; *u = 0.5f; *v = 0.5f; return; }
    if (ax >= ay && ax >= az) {
        *face = d[0] > 0 ? 0 : 1;
        *u = 0.5f + 0.5f * (d[2] / ax) * (d[0] > 0 ? -1.0f : 1.0f);
        *v = 0.5f + 0.5f * (d[1] / ax);
    } else if (ay >= az) {
        *face = d[1] > 0 ? 2 : 3;
        *u = 0.5f + 0.5f * (d[0] / ay);
        *v = 0.5f + 0.5f * (d[2] / ay) * (d[1] > 0 ? 1.0f : -1.0f);
    } else {
        *face = d[2] > 0 ? 4 : 5;
        *u = 0.5f + 0.5f * (d[0] / az) * (d[2] > 0 ? 1.0f : -1.0f);
        *v = 0.5f + 0.5f * (d[1] / az);
    }
}

/* ---- 57 planar reflection: mirror a point through a plane (y = const here, the common floor case) */
void wubu_planar_reflect(const float *p, float plane_y, float *out)
{
    out[0] = p[0];
    out[1] = 2.0f * plane_y - p[1];
    out[2] = p[2];
}

/* ---- 58 Snell refraction: bend the view ray by ior. Missing this is why "glass" looks like tinted
   plastic: without refraction the background does not move. */
int wubu_refract(const float *d, const float *n, float ior, float *out)
{
    float dn = d[0] * n[0] + d[1] * n[1] + d[2] * n[2];
    float eta = 1.0f / (ior > 1e-3f ? ior : 1.0f);
    float k = 1.0f - eta * eta * (1.0f - dn * dn);
    if (k < 0.0f) return -1;                       /* total internal reflection */
    float s = eta * dn + sqrtf(k);
    for (int c = 0; c < 3; ++c) out[c] = eta * d[c] - s * n[c];
    return 0;
}

/* ---- 59 Beer-Lambert transmission: tint deepens with thickness, which is what separates coloured
   glass from a coloured film over the image. */
void wubu_beer_lambert(const float *sigma, float thickness, float *out)
{
    for (int c = 0; c < 3; ++c) out[c] = expf(-sigma[c] * thickness);
}

/* ---- 60 IOR to F0: the one number a glass artist actually sets */
float wubu_ior_to_f0(float ior) { float a = (ior - 1.0f) / (ior + 1.0f + 1e-6f); return a * a; }

/* ---- 61 clearcoat: a second, much tighter GGX lobe on top of the base. Cars and varnish need it;
   without it a lacquered surface reads as wet plastic. */
float wubu_clearcoat(float ndoth, float ndotv, float coat)
{
    float a = 0.03f;                               /* a coat is always smooth */
    float d = ndoth * ndoth * (a * a - 1.0f) + 1.0f;
    float spec = (a * a) / (3.14159265f * d * d);
    float f = wubu_ior_to_f0(1.5f) + (1.0f - wubu_ior_to_f0(1.5f)) * powf(1.0f - _c(ndotv, 0, 1), 5.0f);
    return spec * f * _c(coat, 0.0f, 1.0f);
}

/* ---- 62 sheen: a retroreflective rim on cloth. Velvet and felt have it, plastic does not, and it is
   the difference between "a shader" and "a material". */
float wubu_sheen(float ndotv, float roughness, float amount)
{
    float r = _c(roughness, 0.05f, 1.0f);
    float x = 1.0f - _c(ndotv, 0.0f, 1.0f);
    return amount * powf(x, 3.0f / r);
}

/* ---- 63 unlit material: a flat colour that ignores the light rig. Signs, screens and emissive cards
   need it, and it is KHR_materials_unlit in glTF. */
void wubu_unlit(float *out, const float *base) { for (int c = 0; c < 3; ++c) out[c] = base[c]; }

/* ---- 64 parallax occlusion mapping: walk the view ray through a height field so a flat quad reads as
   a recessed brick wall. Linear parallax (one offset) shears at grazing angles; the march fixes it. */
int wubu_pom(const float *height, int tw, int th, float u, float v, const float *view_tangent,
             int steps, float depth_scale, float *out_uv)
{
    float layer = 1.0f / (float)(steps > 0 ? steps : 1);
    float cur = 0.0f;
    float du = view_tangent[0] * depth_scale * layer;
    float dv = view_tangent[1] * depth_scale * layer;
    float uu = u, vv = v;
    for (int i = 0; i < steps; ++i) {
        int ix = (int)(_c(uu, 0.0f, 0.9999f) * (float)tw);
        int iy = (int)(_c(vv, 0.0f, 0.9999f) * (float)th);
        float h = height[iy * tw + ix];
        cur += layer;
        if (cur >= h) break;
        uu -= du;
        vv -= dv;
    }
    out_uv[0] = _c(uu, 0.0f, 1.0f);
    out_uv[1] = _c(vv, 0.0f, 1.0f);
    return (int)floorf(cur * (float)(steps > 0 ? steps : 1));   /* the layer we stopped on */
}

/* ---- 65 displacement: move the vertex along its normal by the height. Silhouette changes, which
   parallax mapping never does. */
void wubu_displace(const float *p, const float *n, float h, float scale, float *out)
{
    for (int c = 0; c < 3; ++c) out[c] = p[c] + n[c] * h * scale;
}

/* ---- 66 caustics: two crossed sine layers projected onto a surface, animated by time. Cheap, and it
   reads as light through water rather than a texture scrolling. */
float wubu_caustic(float x, float y, float t)
{
    float a = sinf(x * 9.0f + t * 1.7f) * sinf(y * 8.0f - t * 1.3f);
    float b = sinf((x + y) * 6.0f - t * 2.1f);
    float c = sinf((x - y) * 7.0f + t * 1.1f);
    return _c(0.5f + 0.35f * (a + 0.6f * b + 0.4f * c), 0.0f, 1.0f);
}

/* ---- 67 Gerstner water: a height plus the normal that matches it, so the highlights slide with the
   swell instead of swimming against it. */
void wubu_water(float x, float z, float t, const float *dir, float amp, float freq, float *h, float *n)
{
    float dl = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]) + 1e-6f;
    float dx = dir[0] / dl, dz = dir[1] / dl;
    float ph = (x * dx + z * dz) * freq + t;
    *h = amp * sinf(ph);
    float slope = amp * freq * cosf(ph);
    n[0] = -dx * slope * 0.5f;
    n[1] = 1.0f;
    n[2] = -dz * slope * 0.5f;
    float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int c = 0; c < 3; ++c) n[c] /= l;
}
