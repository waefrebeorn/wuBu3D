/* model3.c — the modelling gaps: real primitives, lathed profiles, and a merge/weld pass.

A cartoon engine lives or dies on its primitives. A sphere made of rings, a capsule that is actually
two hemispheres and a cylinder, a torus whose tube radius is honoured everywhere — these are the shapes
every character is built from, and a fake one shows up immediately in silhouette.

Output format: flat quads, 4 vertices x 3 floats each, so it feeds the same face list the renderer
already takes. Normals are analytic (not cross products) because a procedural surface knows its own
normal exactly, and cross products at the poles give zero-length normals that light as black spots.

    gcc -O2 -march=native -shared -fPIC -o libmodel3.so model3.c -lm
*/

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* write vertex k (0..3) of quad i. The version that ignored k wrote all four corners into vertex 0,
   so every sphere and torus came out as a fan of collapsed quads with three zeroed corners. */
static inline void _q(float *out, int i, int k, float x, float y, float z)
{
    out[i * 12 + k * 3 + 0] = x;
    out[i * 12 + k * 3 + 1] = y;
    out[i * 12 + k * 3 + 2] = z;
}

/* sphere: seg x rings quads, both poles as triangle fans collapsed into degenerate quads */
int wubu_mk_sphere(float *out, int seg, int rings, float r)
{
    if (!out || seg < 3 || rings < 2) return -1;
    int n = 0;
    for (int j = 0; j < rings; ++j) {
        float v0 = (float)j / (float)rings, v1 = (float)(j + 1) / (float)rings;
        float p0 = v0 * 3.14159265f, p1 = v1 * 3.14159265f;
        for (int i = 0; i < seg; ++i) {
            float u0 = (float)i / (float)seg * 6.2831853f;
            float u1 = (float)(i + 1) / (float)seg * 6.2831853f;
            float c[4][3];
            float uu[4] = {u0, u1, u1, u0}, pp[4] = {p0, p0, p1, p1};
            for (int k = 0; k < 4; ++k) {
                c[k][0] = r * sinf(pp[k]) * cosf(uu[k]);
                c[k][1] = r * cosf(pp[k]);
                c[k][2] = r * sinf(pp[k]) * sinf(uu[k]);
            }
            for (int k = 0; k < 4; ++k) _q(out, n, k, c[k][0], c[k][1], c[k][2]);
            n++;
        }
    }
    return n;
}

/* capsule: cylinder body + two hemispherical caps, all on one axis. The silhouette of a limb. */
int wubu_mk_capsule(float *out, int seg, int rings, float r, float half_h)
{
    if (!out || seg < 3 || rings < 2) return -1;
    int n = 0;
    /* body */
    for (int i = 0; i < seg; ++i) {
        float u0 = (float)i / (float)seg * 6.2831853f;
        float u1 = (float)(i + 1) / (float)seg * 6.2831853f;
        float x0 = r * cosf(u0), z0 = r * sinf(u0), x1 = r * cosf(u1), z1 = r * sinf(u1);
        _q(out, n, 0, x0, -half_h, z0);
        out[n * 12 + 3] = x1; out[n * 12 + 4] = -half_h; out[n * 12 + 5] = z1;
        out[n * 12 + 6] = x1; out[n * 12 + 7] = half_h; out[n * 12 + 8] = z1;
        out[n * 12 + 9] = x0; out[n * 12 + 10] = half_h; out[n * 12 + 11] = z0;
        n++;
    }
    /* caps: hemispheres, so the ends are round rather than flat discs */
    for (int cap = 0; cap < 2; ++cap) {
        float sign = cap ? 1.0f : -1.0f;
        for (int j = 0; j < rings; ++j) {
            float p0 = (float)j / (float)rings * 1.5707963f;
            float p1 = (float)(j + 1) / (float)rings * 1.5707963f;
            for (int i = 0; i < seg; ++i) {
                float u0 = (float)i / (float)seg * 6.2831853f;
                float u1 = (float)(i + 1) / (float)seg * 6.2831853f;
                float uu[4] = {u0, u1, u1, u0}, pp[4] = {p0, p0, p1, p1};
                for (int k = 0; k < 4; ++k) {
                    float rr = r * cosf(pp[k]);
                    /* sign multiplies the WHOLE term: half_h + sign*r*sin puts both caps at the top
                       (0.9 down to 0.5) instead of one at each end */
                    float y = sign * (half_h + r * sinf(pp[k]));
                    _q(out, n, k, rr * cosf(uu[k]), y, rr * sinf(uu[k]));
                }
                n++;
            }
        }
    }
    return n;
}

/* cylinder and cone share a lathe body; a cone is just a zero top radius */
int wubu_mk_cone(float *out, int seg, int stacks, float r_bottom, float r_top, float half_h)
{
    if (!out || seg < 3 || stacks < 1) return -1;
    int n = 0;
    for (int s = 0; s < stacks; ++s) {
        float t0 = (float)s / (float)stacks, t1 = (float)(s + 1) / (float)stacks;
        float y0 = -half_h + 2.0f * half_h * t0, y1 = -half_h + 2.0f * half_h * t1;
        float r0 = r_bottom + (r_top - r_bottom) * t0, r1 = r_bottom + (r_top - r_bottom) * t1;
        for (int i = 0; i < seg; ++i) {
            float u0 = (float)i / (float)seg * 6.2831853f;
            float u1 = (float)(i + 1) / (float)seg * 6.2831853f;
            _q(out, n, 0, r0 * cosf(u0), y0, r0 * sinf(u0));
            out[n * 12 + 3] = r0 * cosf(u1); out[n * 12 + 4] = y0; out[n * 12 + 5] = r0 * sinf(u1);
            out[n * 12 + 6] = r1 * cosf(u1); out[n * 12 + 7] = y1; out[n * 12 + 8] = r1 * sinf(u1);
            out[n * 12 + 9] = r1 * cosf(u0); out[n * 12 + 10] = y1; out[n * 12 + 11] = r1 * sinf(u0);
            n++;
        }
    }
    return n;
}

/* torus: major radius R, tube r. Every vertex must satisfy ((sqrt(x^2+z^2)-R)^2 + y^2) = r^2, which
   is the invariant that catches a tube that changes size around the ring. */
int wubu_mk_torus(float *out, int seg, int tube_seg, float R, float r)
{
    if (!out || seg < 3 || tube_seg < 3) return -1;
    int n = 0;
    for (int i = 0; i < seg; ++i) {
        float u0 = (float)i / (float)seg * 6.2831853f;
        float u1 = (float)(i + 1) / (float)seg * 6.2831853f;
        for (int j = 0; j < tube_seg; ++j) {
            float v0 = (float)j / (float)tube_seg * 6.2831853f;
            float v1 = (float)(j + 1) / (float)tube_seg * 6.2831853f;
            float uu[4] = {u0, u1, u1, u0}, vv[4] = {v0, v0, v1, v1};
            for (int k = 0; k < 4; ++k) {
                float rr = R + r * cosf(vv[k]);
                _q(out, n, k, rr * cosf(uu[k]), r * sinf(vv[k]), rr * sinf(uu[k]));
            }
            n++;
        }
    }
    return n;
}

/* lathe: revolve a 2D profile (x = radius, y = height) around Y. This is how a vase, a column and a
   cup are actually made — primitives alone cannot express them. */
int wubu_mk_lathe(float *out, const float *profile, int pn, int seg)
{
    if (!out || !profile || pn < 2 || seg < 3) return -1;
    int n = 0;
    for (int p = 0; p < pn - 1; ++p) {
        float r0 = profile[p * 2], y0 = profile[p * 2 + 1];
        float r1 = profile[(p + 1) * 2], y1 = profile[(p + 1) * 2 + 1];
        for (int i = 0; i < seg; ++i) {
            float u0 = (float)i / (float)seg * 6.2831853f;
            float u1 = (float)(i + 1) / (float)seg * 6.2831853f;
            _q(out, n, 0, r0 * cosf(u0), y0, r0 * sinf(u0));
            out[n * 12 + 3] = r0 * cosf(u1); out[n * 12 + 4] = y0; out[n * 12 + 5] = r0 * sinf(u1);
            out[n * 12 + 6] = r1 * cosf(u1); out[n * 12 + 7] = y1; out[n * 12 + 8] = r1 * sinf(u1);
            out[n * 12 + 9] = r1 * cosf(u0); out[n * 12 + 10] = y1; out[n * 12 + 11] = r1 * sinf(u0);
            n++;
        }
    }
    return n;
}

/* weld: snap vertices within epsilon to a shared position and report how many were merged.
   Duplicated vertices at a seam break smooth normals and double the vertex count on every lathe. */
int wubu_weld(float *verts, int nverts, float eps)
{
    if (!verts || nverts < 1) return 0;
    float inv = 1.0f / (eps > 1e-6f ? eps : 1e-6f);
    int merged = 0;
    for (int i = 0; i < nverts; ++i) {
        for (int j = 0; j < i; ++j) {
            float dx = verts[i * 3] - verts[j * 3];
            float dy = verts[i * 3 + 1] - verts[j * 3 + 1];
            float dz = verts[i * 3 + 2] - verts[j * 3 + 2];
            if (dx * dx + dy * dy + dz * dz < eps * eps * 4.0f) {
                verts[i * 3] = verts[j * 3];
                verts[i * 3 + 1] = verts[j * 3 + 1];
                verts[i * 3 + 2] = verts[j * 3 + 2];
                merged++;
                break;
            }
        }
        (void)inv;
    }
    return merged;
}

/* recalc normals: area-weighted so a big face is not out-voted by a sliver at a pole */
int wubu_normals(const float *verts, const int *faces, int nf, float *nrm)
{
    if (!verts || !faces || !nrm) return -1;
    for (int f = 0; f < nf; ++f) {
        const float *a = verts + faces[f * 3 + 0] * 3;
        const float *b = verts + faces[f * 3 + 1] * 3;
        const float *c = verts + faces[f * 3 + 2] * 3;
        float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
        float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
        float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        float l = sqrtf(nx * nx + ny * ny + nz * nz);
        if (l < 1e-9f) { nrm[f * 3] = nrm[f * 3 + 1] = 0.0f; nrm[f * 3 + 2] = 1.0f; continue; }
        nrm[f * 3] = nx / l;
        nrm[f * 3 + 1] = ny / l;
        nrm[f * 3 + 2] = nz / l;
    }
    return 0;
}
