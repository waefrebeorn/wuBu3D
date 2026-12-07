/* film_shadow — the ground meets the actor, drawn with a real blend.
 *
 * A figure with no mark on the floor floats, and it is the first thing the eye names as cheap: frame 2 s of the last
 * film read as a cut-out standing in front of a street. The reference films never show it.
 *
 * The engine has no alpha blending in shade_tri_x -- alpha there is a threshold for alpha-tested cards, so a shadow
 * drawn through it comes out as an opaque black disc. This file carries its own small rasteriser: perspective-correct
 * barycentrics, depth test against the frame's own buffer (so a shadow never paints over the actor's shoes or a prop in
 * front of it), and a mix toward the shadow colour by alpha. It does not write depth.
 *
 * The shape is a pool: three rings, 20 segments, alpha falling from strength under the feet to zero at the rim, laid
 * 2 cm above the surface the figure stands on.
 */
#include "film_shadow.h"

/* Shadow-texture triangle reject/tolerance (values unchanged). */
#define FS_NEAR_Z 0.05f
#define FS_EDGE_EPS 0.0025f
#define FSH_BYTE_MAX 255.0f /* alpha byte scale: normalise and ring alphas */
#include "wu_raster.h"

#include <stdint.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const uint8_t BLACK[3] = { 12, 10, 14 };

/* Blended, depth-tested flat triangle. Colours are mixed toward `col` by alpha (0..255). */
static void tri_blend(Frame *f, Cam *cam, V3 wa, V3 wb, V3 wc, const uint8_t col[3], int alpha)
{
    if (alpha <= 0) return;
    V3 va = cam_view(cam, wa), vb = cam_view(cam, wb), vc = cam_view(cam, wc);
    if (va.z <= FS_NEAR_Z && vb.z <= FS_NEAR_Z && vc.z <= FS_NEAR_Z) return;
    float ax, ay, bx, by, cx, cy, az, bz, cz;
    cam_project(cam, va, &ax, &ay, &az);
    cam_project(cam, vb, &bx, &by, &bz);
    cam_project(cam, vc, &cx, &cy, &cz);

    float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (fabsf(area) < 1e-7f) return;
    if (!isfinite(ax) || !isfinite(ay) || !isfinite(bx) || !isfinite(by) || !isfinite(cx) || !isfinite(cy)) return;

    int x0 = (int)floorf(fminf(ax, fminf(bx, cx))), x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int y0 = (int)floorf(fminf(ay, fminf(by, cy))), y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= f->w) x1 = f->w - 1;
    if (y1 >= f->h) y1 = f->h - 1;
    if (x1 < x0 || y1 < y0) return;

    float inv = 1.0f / area;
    float iza = 1.0f / az, izb = 1.0f / bz, izc = 1.0f / cz;
    float a = (float)alpha / FSH_BYTE_MAX;

    for (int y = y0; y <= y1; ++y) {
        float py = (float)y + 0.5f;
        float kc = cy - py, kb = by - py, ka = ay - py;
        for (int x = x0; x <= x1; ++x) {
            float px = (float)x + 0.5f;
            float w0 = ((bx - px) * kc - (cx - px) * kb) * inv;
            float w1 = ((cx - px) * ka - (ax - px) * kc) * inv;
            float w2 = ((ax - px) * kb - (bx - px) * ka) * inv;
            if (w0 < -FS_EDGE_EPS || w1 < -FS_EDGE_EPS || w2 < -FS_EDGE_EPS) continue;
            float iz = w0 * iza + w1 * izb + w2 * izc;
            if (iz <= 0.0f) continue;
            float z = 1.0f / iz;
            int i = y * f->w + x;
            /* keep the shadow behind anything already drawn closer to the lens */
            if (z > f->zb[i] + 0.002f) continue;
            uint8_t *p = &f->rgb[i * 3];
            p[0] = (uint8_t)(p[0] * (1.0f - a) + col[0] * a);
            p[1] = (uint8_t)(p[1] * (1.0f - a) + col[1] * a);
            p[2] = (uint8_t)(p[2] * (1.0f - a) + col[2] * a);
        }
    }
}

static void pool(Frame *f, Cam *cam, float x, float y, float z, float rx, float rz, float strength)
{
    enum { NSEG = 20 };
    const float ring_r[3] = { 0.30f, 0.66f, 1.00f };
    /* 1.00 WAS SOLID BLACK. The innermost ring blended to pure black at full alpha, so every contact shadow read as a
       hole punched in the pavement rather than shade under a body -- the loudest object in the wide shots. A shadow is a
       darkening of the ground, not a paint layer over it. */
    const float ring_a[3] = { 0.52f, 0.24f, 0.0f };

    for (int r = 0; r < 2; ++r) {
        float r0 = ring_r[r], r1 = ring_r[r + 1];
        int a0 = (int)(FSH_BYTE_MAX * ring_a[r] * strength);
        int a1 = (int)(FSH_BYTE_MAX * ring_a[r + 1] * strength);
        for (int i = 0; i < NSEG; ++i) {
            float t0 = (float)i / NSEG * 2.0f * (float)M_PI;
            float t1 = (float)(i + 1) / NSEG * 2.0f * (float)M_PI;
            V3 p00 = { x + cosf(t0) * r0 * rx, y, z + sinf(t0) * r0 * rz };
            V3 p10 = { x + cosf(t1) * r0 * rx, y, z + sinf(t1) * r0 * rz };
            V3 q00 = { x + cosf(t0) * r1 * rx, y, z + sinf(t0) * r1 * rz };
            V3 q10 = { x + cosf(t1) * r1 * rx, y, z + sinf(t1) * r1 * rz };
            tri_blend(f, cam, p00, p10, q00, BLACK, a0);
            tri_blend(f, cam, p10, q10, q00, BLACK, a1 > 0 ? a1 : a0 / 3);
        }
    }
}

void shadow_contact_at(Frame *f, Cam *cam, float x, float y, float z, float scale, float strength)
{
    if (getenv("WU_NO_SHADOW")) return;   /* elimination switch: is that patch the blend or the ground? */
    if (strength <= 0.0f) return;
    float rx = 0.44f * scale;
    float rz = 0.32f * scale;
    pool(f, cam, x, y + 0.02f, z, rx, rz, strength);
    /* a tighter pool: contact is darkest where the feet meet the boards */
    pool(f, cam, x, y + 0.021f, z, rx * 0.52f, rz * 0.52f, strength * 0.55f);
}

void shadow_contact(Frame *f, Cam *cam, float x, float z, float scale, float yaw, float strength)
{
    (void)yaw;
    shadow_contact_at(f, cam, x, 0.0f, z, scale, strength);
}
