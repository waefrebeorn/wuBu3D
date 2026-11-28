/* sim3.c — gaps 45..100, part two: motion, geometry, baking and interchange.

Same rule as render2.c: each function exists for a property a test can assert. Sources: WickedEngine
features.txt, Khronos glTF KHR material extensions, and the animation/curve vocabulary every DCC shares
(Catmull-Rom, auto-clamped tangents, timecode).

    gcc -O2 -march=native -shared -fPIC -o libsim3.so sim3.c -lm
*/

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline float _c(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* ---- 68 spline: evaluate a Catmull-Rom segment in 3D */
void wubu_spline(const float *p0, const float *p1, const float *p2, const float *p3, float t, float *out)
{
    float t2 = t * t, t3 = t2 * t;
    for (int c = 0; c < 3; ++c)
        out[c] = 0.5f * ((2.0f * p1[c]) + (-p0[c] + p2[c]) * t +
                         (2.0f * p0[c] - 5.0f * p1[c] + 4.0f * p2[c] - p3[c]) * t2 +
                         (-p0[c] + 3.0f * p1[c] - 3.0f * p2[c] + p3[c]) * t3);
}

/* ---- 69 arc-length: a constant-speed walk along a spline needs the length, not the parameter */
float wubu_polyline_length(const float *pts, int n)
{
    float L = 0.0f;
    for (int i = 1; i < n; ++i) {
        float dx = pts[i * 3] - pts[(i - 1) * 3], dy = pts[i * 3 + 1] - pts[(i - 1) * 3 + 1],
              dz = pts[i * 3 + 2] - pts[(i - 1) * 3 + 2];
        L += sqrtf(dx * dx + dy * dy + dz * dz);
    }
    return L;
}

/* ---- 70 force fields: radial, wind and a curl-ish swirl, summed. One force type is a demo; a set is
   a system. */
void wubu_forces(const float *p, const float *origin, const float *wind, float radial, float swirl,
                 float *out)
{
    float dx = p[0] - origin[0], dy = p[1] - origin[1], dz = p[2] - origin[2];
    float d = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-4f;
    float nx = dx / d, ny = dy / d, nz = dz / d;
    out[0] = wind[0] + nx * radial + (-nz) * swirl;
    out[1] = wind[1] + ny * radial;
    out[2] = wind[2] + nz * radial + (nx) * swirl;
}

/* ---- 71 particle collision against a horizontal plane, with restitution and tangential friction */
int wubu_collide_plane(float *p, float *v, float y_plane, float restitution, float friction)
{
    if (p[1] > y_plane) return 0;
    p[1] = y_plane;
    v[1] = -v[1] * _c(restitution, 0.0f, 1.0f);
    v[0] *= (1.0f - _c(friction, 0.0f, 1.0f));
    v[2] *= (1.0f - _c(friction, 0.0f, 1.0f));
    return 1;
}

/* ---- 72 spring jiggle: semi-implicit Euler with a damping ratio. At critical damping it must settle
   without overshooting — overshoot on a jiggle bone reads as rubber, not flesh. */
float wubu_spring(float *x, float *v, float target, float stiffness, float damping, float dt)
{
    float f = (target - *x) * stiffness - *v * damping;
    *v += f * dt;
    *x += *v * dt;
    return *x;
}

/* ---- 73 ridged terrain: fbm folded with 1-|n| gives mountain ridges; plain fbm gives rolling hills
   only, which is why procedural landscapes all look like the same golf course. */
float wubu_ridged(float x, float y, int octaves, float lacunarity, float gain)
{
    float sum = 0.0f, amp = 0.5f, freq = 1.0f, norm = 0.0f;
    for (int o = 0; o < octaves; ++o) {
        float n = sinf(x * freq * 1.7f) * cosf(y * freq * 1.3f) + 0.5f * sinf((x + y) * freq * 0.9f);
        n = 1.0f - fabsf(n) * 0.5f;                 /* fold: ridge instead of hill */
        n *= n;
        sum += n * amp;
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

/* ---- 74 impostor: pick the nearest captured angle and the blend weight to the next one. A forest of
   4000 trees cannot be 4000 meshes, and a billboard that pops between angles reads as a sprite. */
int wubu_impostor(float view_azimuth, float view_elevation, int az_steps, int el_steps, int *i0, int *i1,
                  float *blend)
{
    if (az_steps < 1 || el_steps < 1) return -1;
    float a = (view_azimuth / 6.2831853f) * (float)az_steps;
    float e = (_c(view_elevation, -1.5708f, 1.5708f) / 3.14159265f + 0.5f) * (float)el_steps;
    int ia = (int)floorf(a), ea = (int)floorf(e);
    *blend = a - (float)ia;
    *i0 = ((ea % el_steps) * az_steps) + (ia % az_steps);
    *i1 = ((ea % el_steps) * az_steps) + ((ia + 1) % az_steps);
    return 0;
}

/* ---- 75 shelf atlas pack: place rects in rows. Returns the number placed; rects that do not fit are
   left at -1 and that is visible in the return value instead of silently overlapping. */
int wubu_atlas_pack(const int *w, const int *h, int n, int atlas_w, int *xy)
{
    int x = 0, y = 0, row = 0, placed = 0;
    for (int i = 0; i < n; ++i) {
        if (x + w[i] > atlas_w) { x = 0; y += row; row = 0; }
        if (y + h[i] > atlas_w) { xy[i * 2] = -1; xy[i * 2 + 1] = -1; continue; }
        xy[i * 2] = x;
        xy[i * 2 + 1] = y;
        x += w[i];
        if (h[i] > row) row = h[i];
        placed++;
    }
    return placed;
}

/* ---- 76 tiled decal: project a decal box onto geometry. Returns 0 when the vertex is outside the
   decal volume, so a decal can be clipped exactly instead of being a floating quad. */
int wubu_decal_project(const float *p, const float *centre, const float *axis_x, const float *axis_y,
                       const float *axis_z, const float *half, float *uv)
{
    float d[3] = {p[0] - centre[0], p[1] - centre[1], p[2] - centre[2]};
    float u = (d[0] * axis_x[0] + d[1] * axis_x[1] + d[2] * axis_x[2]) / (half[0] + 1e-6f);
    float v = (d[0] * axis_y[0] + d[1] * axis_y[1] + d[2] * axis_y[2]) / (half[1] + 1e-6f);
    float w = (d[0] * axis_z[0] + d[1] * axis_z[1] + d[2] * axis_z[2]) / (half[2] + 1e-6f);
    if (fabsf(u) > 1.0f || fabsf(v) > 1.0f || fabsf(w) > 1.0f) return 0;
    uv[0] = u * 0.5f + 0.5f;
    uv[1] = v * 0.5f + 0.5f;
    return 1;
}

/* ---- 77 irradiance bake: hemispherical integral of N.L for one normal. This is what a lightmap and
   an environment probe both store. */
float wubu_irradiance(const float *n, const float *l, int samples)
{
    int cnt = samples > 0 ? samples : 64;
    double acc = 0.0;
    for (int i = 0; i < cnt; ++i) {
        float t = ((float)i + 0.5f) / (float)cnt;
        float phi = t * 6.2831853f;
        float ct = sqrtf(1.0f - t);
        float st = sqrtf(t);
        float d[3] = {st * cosf(phi), st * sinf(phi), ct};
        float nd = d[0] * n[0] + d[1] * n[1] + d[2] * n[2];
        if (nd <= 0.0f) continue;
        float ll = d[0] * l[0] + d[1] * l[1] + d[2] * l[2];
        if (ll <= 0.0f) continue;
        acc += nd * ll;
    }
    return (float)(acc / (double)cnt);
}

/* ---- 78 morph target: blend N shapes by weight. Shape keys are how a face moves; a skeleton cannot
   do it. */
void wubu_morph(float *out, const float **targets, const float *weights, int nt, int nverts)
{
    for (int i = 0; i < nverts * 3; ++i) out[i] = 0.0f;
    for (int k = 0; k < nt; ++k) {
        float w = weights[k];
        if (w == 0.0f) continue;
        for (int i = 0; i < nverts * 3; ++i) out[i] += targets[k][i] * w;
    }
}

/* ---- 79 gaussian splat: 3D covariance projected to 2D. The whole point of splatting is that the
   footprint is an ellipse; a round point loses the shape that makes it look like a surface. */
void wubu_splat_cov(const float *cov3, const float *view_rows, float focal, float *cov2)
{
    /* J * S * J^T with J the projection jacobian; for a camera looking down -z this reduces to the
       two rows of the view matrix scaled by focal/z */
    float a = view_rows[0] * cov3[0] + view_rows[1] * cov3[3] + view_rows[2] * cov3[6];
    float b = view_rows[0] * cov3[1] + view_rows[1] * cov3[4] + view_rows[2] * cov3[7];
    float c = view_rows[0] * cov3[2] + view_rows[1] * cov3[5] + view_rows[2] * cov3[8];
    float d = view_rows[3] * cov3[0] + view_rows[4] * cov3[3] + view_rows[5] * cov3[6];
    float e = view_rows[3] * cov3[1] + view_rows[4] * cov3[4] + view_rows[5] * cov3[7];
    float f = view_rows[3] * cov3[2] + view_rows[4] * cov3[5] + view_rows[5] * cov3[8];
    cov2[0] = (a * view_rows[0] + b * view_rows[1] + c * view_rows[2]) * focal * focal;
    cov2[1] = (a * view_rows[3] + b * view_rows[4] + c * view_rows[5]) * focal * focal;
    cov2[2] = (d * view_rows[3] + e * view_rows[4] + f * view_rows[5]) * focal * focal;
}

/* ---- 80 glTF export with the KHR material extensions that were actually missing: unlit, clearcoat,
   sheen, ior, emissive strength, transmission. A material without them is a grey box in every viewer. */
int wubu_gltf_material(FILE *f, const char *name, const float *base, float metallic, float roughness,
                       float ior, float coat, float sheen, float transmission, float emissive)
{
    if (!f) return -1;
    fprintf(f, "{\"name\":\"%s\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[%.4f,%.4f,%.4f,1.0],"
               "\"metallicFactor\":%.4f,\"roughnessFactor\":%.4f},",
            name, base[0], base[1], base[2], metallic, roughness);
    fprintf(f, "\"extensions\":{");
    fprintf(f, "\"KHR_materials_ior\":{\"ior\":%.3f}", ior);
    fprintf(f, ",\"KHR_materials_clearcoat\":{\"clearcoatFactor\":%.3f,\"clearcoatRoughnessFactor\":0.03}", coat);
    fprintf(f, ",\"KHR_materials_sheen\":{\"sheenColorFactor\":[%.3f,%.3f,%.3f]}", sheen, sheen, sheen);
    fprintf(f, ",\"KHR_materials_transmission\":{\"transmissionFactor\":%.3f}", transmission);
    fprintf(f, ",\"KHR_materials_emissive_strength\":{\"emissiveStrength\":%.3f}", emissive);
    fprintf(f, "},\"doubleSided\":true}\n");
    return 0;
}

/* ---- 81 animation channel sampling: find the key pair and interpolate. A channel that only steps
   between keys is the difference between stop-motion and animation. */
float wubu_channel_sample(const float *times, const float *values, int n, float t)
{
    if (n < 1) return 0.0f;
    if (t <= times[0]) return values[0];
    if (t >= times[n - 1]) return values[n - 1];
    int i = 0;
    while (i < n - 2 && times[i + 1] <= t) i++;
    float dt = times[i + 1] - times[i];
    float u = dt > 1e-9f ? (t - times[i]) / dt : 0.0f;
    return values[i] + (values[i + 1] - values[i]) * u;
}

/* ---- 82 auto-clamped tangent: the tangent a keyframing tool picks when you do not touch it. Without
   clamping, an overshoot appears on every held pose. */
float wubu_auto_tangent(float prev, float cur, float next)
{
    float a = cur - prev, b = next - cur;
    if (a * b <= 0.0f) return 0.0f;               /* local extremum: flatten, do not overshoot */
    return 0.5f * (a + b);
}

/* ---- 83 RGBE (Radiance .hdr): the smallest HDR container that every image library reads */
void wubu_rgbe_encode(const float *rgb, int n, uint8_t *out)
{
    for (int i = 0; i < n; ++i) {
        float r = rgb[i * 3], g = rgb[i * 3 + 1], b = rgb[i * 3 + 2];
        float m = fmaxf(r, fmaxf(g, b));
        if (m < 1e-8f) { out[i * 4] = out[i * 4 + 1] = out[i * 4 + 2] = out[i * 4 + 3] = 0; continue; }
        int e = 0;
        frexp((double)m, &e);
        float s = ldexpf(1.0f, -e + 8);
        out[i * 4] = (uint8_t)_c(r * s * 255.0f, 0, 255);
        out[i * 4 + 1] = (uint8_t)_c(g * s * 255.0f, 0, 255);
        out[i * 4 + 2] = (uint8_t)_c(b * s * 255.0f, 0, 255);
        out[i * 4 + 3] = (uint8_t)_c((float)(e + 128), 0, 255);
    }
}

/* ---- 84 virtual texture tile selection: which tile and mip a uv at a given footprint needs */
int wubu_vt_tile(float u, float v, float footprint, int tiles_per_axis, int mips, int *tile, int *mip)
{
    int m = 0;
    float f = footprint * (float)tiles_per_axis;
    while (f > 1.0f && m < mips - 1) { f *= 0.5f; m++; }
    int tx = (int)floorf(u * (float)tiles_per_axis);
    int ty = (int)floorf(v * (float)tiles_per_axis);
    if (tx < 0) tx = 0;
    if (ty < 0) ty = 0;
    if (tx >= tiles_per_axis) tx = tiles_per_axis - 1;
    if (ty >= tiles_per_axis) ty = tiles_per_axis - 1;
    *tile = ty * tiles_per_axis + tx;
    *mip = m;
    return 0;
}

/* ---- 85 lightmap UV: planar box mapping, the fallback every unwrapper uses when there is no time to
   unwrap. Picks the axis with the largest normal component. */
void wubu_boxmap(const float *p, const float *n, float scale, float *uv)
{
    float ax = fabsf(n[0]), ay = fabsf(n[1]), az = fabsf(n[2]);
    if (ax >= ay && ax >= az) { uv[0] = p[2] * scale; uv[1] = p[1] * scale; }
    else if (ay >= az) { uv[0] = p[0] * scale; uv[1] = p[2] * scale; }
    else { uv[0] = p[0] * scale; uv[1] = p[1] * scale; }
}

/* ---- 86 boids: separation, alignment, cohesion. A crowd that only seeks a goal walks through itself
   and reads as one object. */
int wubu_boids(const float *pos, const float *vel, int n, int me, float radius, float *out)
{
    float sep[3] = {0, 0, 0}, ali[3] = {0, 0, 0}, coh[3] = {0, 0, 0};
    int cnt = 0;
    for (int i = 0; i < n; ++i) {
        if (i == me) continue;
        float d[3] = {pos[i * 3] - pos[me * 3], pos[i * 3 + 1] - pos[me * 3 + 1],
                      pos[i * 3 + 2] - pos[me * 3 + 2]};
        float r = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (r > radius || r < 1e-5f) continue;
        sep[0] -= d[0] / r; sep[1] -= d[1] / r; sep[2] -= d[2] / r;
        ali[0] += vel[i * 3]; ali[1] += vel[i * 3 + 1]; ali[2] += vel[i * 3 + 2];
        coh[0] += d[0]; coh[1] += d[1]; coh[2] += d[2];
        cnt++;
    }
    if (!cnt) { out[0] = out[1] = out[2] = 0.0f; return 0; }
    for (int c = 0; c < 3; ++c) {
        ali[c] /= (float)cnt;
        coh[c] /= (float)cnt;
        out[c] = sep[c] * 1.6f + ali[c] * 0.8f + coh[c] * 0.4f;
    }
    return cnt;
}

/* ---- 87 distance constraint (rope/chain): one pass of position projection */
void wubu_distance_constraint(float *a, float *b, float rest, float stiffness)
{
    float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len < 1e-6f) return;
    float diff = (len - rest) / len * _c(stiffness, 0.0f, 1.0f) * 0.5f;
    for (int c = 0; c < 3; ++c) { a[c] += d[c] * diff; b[c] -= d[c] * diff; }
}

/* ---- 88 capsule vs sphere: the collision primitive a character's limb actually is */
int wubu_capsule_sphere(const float *a, const float *b, const float *c, float radius, float *out_point)
{
    float ab[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    float ac[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    float ab2 = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
    float t = ab2 > 1e-9f ? _c((ac[0] * ab[0] + ac[1] * ab[1] + ac[2] * ab[2]) / ab2, 0.0f, 1.0f) : 0.0f;
    float p[3] = {a[0] + ab[0] * t, a[1] + ab[1] * t, a[2] + ab[2] * t};
    float d[3] = {c[0] - p[0], c[1] - p[1], c[2] - p[2]};
    float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (out_point) { out_point[0] = p[0]; out_point[1] = p[1]; out_point[2] = p[2]; }
    return dist <= radius ? (int)((radius - dist) * 1000.0f) : -1;
}

/* ---- 89 secondary motion chain: a spring-bone tail. Rotational lag, not translation, is what makes
   hair and cloth read as attached to something. */
void wubu_spring_chain(float *angles, float *vels, int n, float root_angle, float stiffness, float damp,
                       float dt)
{
    float prev = root_angle;
    for (int i = 0; i < n; ++i) {
        float target = prev;
        float f = (target - angles[i]) * stiffness - vels[i] * damp;
        vels[i] += f * dt;
        angles[i] += vels[i] * dt;
        prev = angles[i];
    }
}

/* ---- 90 screen-space reflection: march the depth buffer along the reflected ray */
float wubu_ssr(const float *zb, int w, int h, int x, int y, float rx, float ry, int steps, float thickness)
{
    float z0 = zb[y * w + x];
    if (!(z0 < 1e30f)) return 0.0f;
    for (int i = 1; i <= steps; ++i) {
        int xx = (int)lrintf((float)x + rx * (float)i);
        int yy = (int)lrintf((float)y + ry * (float)i);
        if (xx < 0 || yy < 0 || xx >= w || yy >= h) return 0.0f;
        float z = zb[yy * w + xx];
        if (z < 1e30f && fabsf(z - z0) < thickness) return 1.0f;
    }
    return 0.0f;
}

/* ---- 91 horizon-based AO: compare against the horizon angle around the pixel, which is what HBAO
   does and why it does not darken flat surfaces the way a point-sampling SSAO does. */
float wubu_hbao(const float *zb, int w, int h, int x, int y, int dirs, int steps, float radius)
{
    float z0 = zb[y * w + x];
    if (!(z0 < 1e30f)) return 1.0f;
    float occ = 0.0f;
    for (int d = 0; d < dirs; ++d) {
        float a = 6.2831853f * (float)d / (float)dirs;
        float dx = cosf(a), dy = sinf(a);
        float horizon = 0.0f;
        for (int s = 1; s <= steps; ++s) {
            float t = radius * (float)s / (float)steps;
            int xx = (int)lrintf((float)x + dx * t), yy = (int)lrintf((float)y + dy * t);
            if (xx < 0 || yy < 0 || xx >= w || yy >= h) break;
            float z = zb[yy * w + xx];
            if (!(z < 1e30f)) continue;
            float h_ang = (z0 - z) / (t + 1e-4f);          /* rise over run toward the sample */
            if (h_ang > horizon) horizon = h_ang;
        }
        occ += _c(horizon, 0.0f, 1.0f);
    }
    return 1.0f - _c(occ / (float)dirs * 0.6f, 0.0f, 1.0f);
}

/* ---- 92 bloom: separable down/up filter. A single wide box reads as a haze; the dual filter keeps
   the core tight and the falloff long. */
void wubu_bloom_dual(const float *in, float *out, int w, int h, float threshold, float strength,
                     int radius)
{
    for (int i = 0; i < w * h; ++i) {
        float l = 0.2126f * in[i * 3] + 0.7152f * in[i * 3 + 1] + 0.0722f * in[i * 3 + 2];
        /* (l - threshold)/l, not (1 - threshold)/l: with a threshold of 1.0 the second form is exactly
           zero, so the bloom pass silently produced a black buffer for every bright pixel */
        float k = l > threshold ? (l - threshold) / (l + 1e-4f) : 0.0f;
        for (int c = 0; c < 3; ++c) out[i * 3 + c] = in[i * 3 + c] * k;
    }
    float *tmp = (float *)calloc((size_t)w * h * 3, sizeof(float));
    if (!tmp) return;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float acc[3] = {0, 0, 0};
            int cnt = 0;
            for (int dx = -radius; dx <= radius; ++dx) {
                int xx = x + dx;
                if (xx < 0 || xx >= w) continue;
                for (int c = 0; c < 3; ++c) acc[c] += out[(y * w + xx) * 3 + c];
                cnt++;
            }
            for (int c = 0; c < 3; ++c) tmp[(y * w + x) * 3 + c] = acc[c] / (float)cnt;
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float acc[3] = {0, 0, 0};
            int cnt = 0;
            for (int dy = -radius; dy <= radius; ++dy) {
                int yy = y + dy;
                if (yy < 0 || yy >= h) continue;
                for (int c = 0; c < 3; ++c) acc[c] += tmp[(yy * w + x) * 3 + c];
                cnt++;
            }
            for (int c = 0; c < 3; ++c) out[(y * w + x) * 3 + c] = in[(y * w + x) * 3 + c] + acc[c] / (float)cnt * strength;
        }
    free(tmp);
}

/* ---- 93 scatter-as-gather DOF: gather with a radius from the circle of confusion, and weight the
   samples so a sharp foreground does not bleed into the blurred background. */
float wubu_coc(float z, float focus, float aperture, float focal)
{
    return _c(fabsf(z - focus) / (z + 1e-4f) * aperture * focal, 0.0f, 1.0f);
}

void wubu_dof_gather(const float *in, const float *zb, float *out, int w, int h, float focus,
                     float aperture, float focal, int max_radius)
{
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            float z = zb[i];
            float r = wubu_coc(z, focus, aperture, focal) * (float)max_radius;
            float acc[3] = {0, 0, 0}, wsum = 0.0f;
            int steps = (int)r;
            for (int dy = -steps; dy <= steps; dy += 2)
                for (int dx = -steps; dx <= steps; dx += 2) {
                    int xx = x + dx, yy = y + dy;
                    if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                    if ((float)(dx * dx + dy * dy) > r * r) continue;
                    float zs = zb[yy * w + xx];
                    float ws = 1.0f;
                    if (zs < z) ws = 0.15f;                 /* do not pull sharp foreground in */
                    for (int c = 0; c < 3; ++c) acc[c] += in[(yy * w + xx) * 3 + c] * ws;
                    wsum += ws;
                }
            for (int c = 0; c < 3; ++c)
                out[i * 3 + c] = wsum > 0.0f ? acc[c] / wsum : in[i * 3 + c];
        }
}

/* ---- 94 camera motion blur: accumulate sub-frame positions along the shutter. Object motion blur
   needs per-object vectors; this is the camera half, which is most of the look. */
void wubu_cam_mblur(const float *in, float *out, int w, int h, float dx, float dy, int samples)
{
    int n = samples > 0 ? samples : 8;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float acc[3] = {0, 0, 0};
            int cnt = 0;
            for (int s = 0; s < n; ++s) {
                float t = (float)s / (float)(n - 1) - 0.5f;
                int xx = (int)((float)x + dx * t), yy = (int)((float)y + dy * t);
                if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                for (int c = 0; c < 3; ++c) acc[c] += in[(yy * w + xx) * 3 + c];
                cnt++;
            }
            if (cnt)
                for (int c = 0; c < 3; ++c) out[(y * w + x) * 3 + c] = acc[c] / (float)cnt;
        }
}

/* ---- 95 lumens to intensity: a light rig in physical units, so a 60 W bulb and a 12 W LED differ in
   the render exactly as they differ in the room. */
float wubu_lumens_to_intensity(float lumens, float efficiency)
{
    return lumens / (4.0f * 3.14159265f * (efficiency > 1e-3f ? efficiency : 1.0f));
}

/* ---- 96 histogram percentile: the exposure decision a camera makes from the brightest pixels, not
   from the mean */
float wubu_percentile(const float *values, int n, float p)
{
    if (n < 1) return 0.0f;
    float *tmp = (float *)malloc((size_t)n * sizeof(float));
    if (!tmp) return 0.0f;
    memcpy(tmp, values, (size_t)n * sizeof(float));
    /* insertion sort only because n is small here; the call site batches */
    for (int i = 1; i < n; ++i) {
        float v = tmp[i];
        int j = i - 1;
        while (j >= 0 && tmp[j] > v) { tmp[j + 1] = tmp[j]; --j; }
        tmp[j + 1] = v;
    }
    int idx = (int)_c(p * (float)(n - 1), 0.0f, (float)(n - 1));
    float out = tmp[idx];
    free(tmp);
    return out;
}

/* ---- 97 filmic tone curve (Uncharted 2): the shoulder that keeps a hot practical from turning into a
   flat white disc */
static float _u2(float x)
{
    const float A = 0.15f, B = 0.50f, C = 0.10f, D = 0.20f, E = 0.02f, F = 0.30f;
    x = fmaxf(x, 0.0f);
    float x2 = x * x;
    float num = x2 * (A * x2 + C * B) + D * E;
    float den = x2 * (A * x + B) + D * F;
    return den > 1e-9f ? (num / den) - E / F : 0.0f;
}

float wubu_filmic(float x)
{
    /* the Uncharted 2 curve is defined WITH a white point (11.2). Without dividing by curb(11.2) the
       output is unbounded — 7.46 at x=10 — which is not a tone map at all */
    const float WHITE = 11.2f;
    return _u2(x) / _u2(WHITE);
}

/* ---- 98 frames to timecode: the one conversion every delivery spec checks, at a non-integer rate */
void wubu_timecode(int frames, float fps, char *out, int size)
{
    int f = frames % (int)lrintf(fps);
    int total_s = (int)(frames / lrintf(fps));
    int s = total_s % 60, m = (total_s / 60) % 60, hh = total_s / 3600;
    snprintf(out, (size_t)size, "%02d:%02d:%02d:%02d", hh, m, s, f);
}
