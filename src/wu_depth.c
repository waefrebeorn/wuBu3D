/* wu_depth implementation. */
#include "wu_depth.h"

/* Depth bounds (values unchanged). */
#define DEPTH_MAX_BITS 24
#define DEPTH_POM_MAX  256
#define DEPTH_UV_HI    0.9999f

float depth_reversed_z(float z)
{
    return 1.0f / (z > 1e-6f ? z : 1e-6f);
}

float depth_resolution(float z, float n, float f, int bits)
{
    if (bits < 1) bits = 1;
    if (bits > DEPTH_MAX_BITS) bits = DEPTH_MAX_BITS;
    float levels = (float)(1 << bits);
    return (z * z) * (f - n) / (2.0f * f * n * levels);
}

void depth_cube_uv(V3 d, int *face, float *u, float *v)
{
    if (!face || !u || !v) return;
    float ax = fabsf(d.x), ay = fabsf(d.y), az = fabsf(d.z);
    float m = ax > ay ? (ax > az ? ax : az) : (ay > az ? ay : az);
    if (m < 1e-9f) { *face = 0; *u = 0.5f; *v = 0.5f; return; }
    if (ax >= ay && ax >= az) {
        *face = d.x > 0.0f ? 0 : 1;
        *u = 0.5f + 0.5f * (d.z / ax) * (d.x > 0.0f ? -1.0f : 1.0f);
        *v = 0.5f + 0.5f * (d.y / ax);
    } else if (ay >= az) {
        *face = d.y > 0.0f ? 2 : 3;
        *u = 0.5f + 0.5f * (d.x / ay);
        *v = 0.5f + 0.5f * (d.z / ay) * (d.y > 0.0f ? 1.0f : -1.0f);
    } else {
        *face = d.z > 0.0f ? 4 : 5;
        *u = 0.5f + 0.5f * (d.x / az) * (d.z > 0.0f ? 1.0f : -1.0f);
        *v = 0.5f + 0.5f * (d.y / az);
    }
}

V3 depth_planar_reflect(V3 p, float plane_y)
{
    return v3(p.x, 2.0f * plane_y - p.y, p.z);
}

V3 depth_displace(V3 p, V3 n, float h, float scale)
{
    return vadd(p, vmul(n, h * scale));
}

int depth_pom(const float *height, int tw, int th, float u, float v, V3 view_tangent,
              int steps, float depth_scale, float *out_u, float *out_v)
{
    if (!height || !out_u || !out_v || tw < 1 || th < 1) return 0;
    int n = steps > 0 ? (steps > DEPTH_POM_MAX ? DEPTH_POM_MAX : steps) : 1;
    float layer = 1.0f / (float)n;
    float cur = 0.0f;
    float du = view_tangent.x * depth_scale * layer;
    float dv = view_tangent.y * depth_scale * layer;
    float uu = u, vv = v;
    for (int i = 0; i < n; ++i) {
        int ix = (int)(clampf(uu, 0.0f, DEPTH_UV_HI) * (float)tw);
        int iy = (int)(clampf(vv, 0.0f, DEPTH_UV_HI) * (float)th);
        float h = height[iy * tw + ix];
        cur += layer;
        if (cur >= h) {
            *out_u = clampf(uu, 0.0f, 1.0f);
            *out_v = clampf(vv, 0.0f, 1.0f);
            return i + 1;                       /* the layer the march stopped on */
        }
        uu -= du;
        vv -= dv;
    }
    *out_u = clampf(u, 0.0f, 1.0f);
    *out_v = clampf(v, 0.0f, 1.0f);
    return 0;                                   /* walked off the end: a miss, not an error */
}
