/* wu_camera implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_camera.h"

/* Frustum-plane layout (values unchanged). */
#define CAM_DIM 4           /* 4x4 view-projection matrix dimension */
#define CAM_PLANE_STRIDE 4  /* floats per frustum plane (a, b, c, d) */
#include <string.h>


/* ---------------------------------------------------------------- camera + raster */



Cam cam_make(V3 eye, V3 target, float fov_deg, int w, int h)
{
    Cam c;
    c.eye = eye;
    c.fwd = vnorm(vsub(target, eye));
    /* f x up, never up x f. But when fwd is PARALLEL to the world up — a camera pointed straight down
       or straight up — that cross product is the zero vector, its normalise falls back to (0,1,0), and
       the basis silently collapses: every point projected to the same pixel column. Fall back to a
       different reference axis instead of to a constant. */
    V3 ref = v3(0, 1, 0);
    V3 r = vcross(c.fwd, ref);
    if (vlen(r) < 1e-4f) {
        ref = v3(0, 0, 1);
        r = vcross(c.fwd, ref);
    }
    c.right = vnorm(r);
    c.up = vnorm(vcross(c.right, c.fwd));
    c.f = (float)h * 0.5f / tanf(fov_deg * PI / 180.0f * 0.5f);
    c.cx = (float)w * 0.5f;
    c.cy = (float)h * 0.5f;
    c.w = w; c.h = h;
    return c;
}

V3 cam_view(const Cam *c, V3 p)
{
    V3 d = vsub(p, c->eye);
    return v3(vdot(d, c->right), vdot(d, c->up), vdot(d, c->fwd));
}

void cam_project(const Cam *c, V3 v, float *sx, float *sy, float *z)
{
    *z = v.z;
    float iz = 1.0f / (v.z > 1e-4f ? v.z : 1e-4f);
    *sx = c->cx + v.x * c->f * iz;
    *sy = c->cy - v.y * c->f * iz;
}

int clip_near_poly(Cam *cam, V3 quad[4], V3 out[8])
{
    V3 view[4];
    for (int i = 0; i < 4; ++i) view[i] = cam_view(cam, quad[i]);
    int n = 0;
    for (int i = 0; i < 4; ++i) {
        V3 a = view[i], b = view[(i + 1) % 4];
        int ina = a.z > 0.05f, inb = b.z > 0.05f;
        if (ina) out[n++] = a;
        if (ina != inb) {
            float t = (0.05f - a.z) / (b.z - a.z);
            out[n++] = vadd(a, vmul(vsub(b, a), t));
        }
    }
    /* back to world: these are handed to the projector again */
    for (int i = 0; i < n; ++i) {
        V3 v = out[i];
        out[i] = vadd(cam->eye, vadd(vmul(cam->right, v.x), vadd(vmul(cam->up, v.y), vmul(cam->fwd, v.z))));
    }
    return n;
}


int cam_frustum_planes(M4 vp, float out[24])
{
    if (!out) return -1;
    float r[CAM_DIM][CAM_DIM];
    for (int i = 0; i < CAM_DIM; ++i) {
        r[0][i] = vp.m[i];
        r[1][i] = vp.m[4 + i];
        r[2][i] = vp.m[8 + i];
        r[3][i] = vp.m[12 + i];
    }
    for (int i = 0; i < CAM_DIM; ++i) {
        out[0 * CAM_PLANE_STRIDE + i] = r[3][i] + r[0][i];      /* left   */
        out[1 * CAM_PLANE_STRIDE + i] = r[3][i] - r[0][i];      /* right  */
        out[2 * CAM_PLANE_STRIDE + i] = r[3][i] + r[1][i];      /* bottom */
        out[3 * CAM_PLANE_STRIDE + i] = r[3][i] - r[1][i];      /* top    */
        out[4 * CAM_PLANE_STRIDE + i] = r[3][i] + r[2][i];      /* near   */
        out[5 * CAM_PLANE_STRIDE + i] = r[3][i] - r[2][i];      /* far    */
    }
    for (int p = 0; p < 6; ++p) {
        float l = sqrtf(out[p * CAM_PLANE_STRIDE] * out[p * CAM_PLANE_STRIDE] + out[p * CAM_PLANE_STRIDE + 1] * out[p * CAM_PLANE_STRIDE + 1] +
                        out[p * CAM_PLANE_STRIDE + 2] * out[p * CAM_PLANE_STRIDE + 2]);
        if (l > 1e-9f) for (int i = 0; i < CAM_DIM; ++i) out[p * CAM_PLANE_STRIDE + i] /= l;
    }
    return 0;
}

int cam_frustum_aabb(const float planes[24], V3 lo, V3 hi)
{
    if (!planes) return 1;                        /* no planes: never cull, never lose geometry */
    for (int p = 0; p < 6; ++p) {
        const float *pl = planes + p * CAM_PLANE_STRIDE;
        float px = pl[0] > 0.0f ? hi.x : lo.x;    /* the corner furthest along the plane normal */
        float py = pl[1] > 0.0f ? hi.y : lo.y;
        float pz = pl[2] > 0.0f ? hi.z : lo.z;
        if (pl[0] * px + pl[1] * py + pl[2] * pz + pl[3] < 0.0f) return 0;
    }
    return 1;
}

void cam_roll_apply(Cam *c, float deg)
{
    if (!c || deg == 0.0f) return;
    float a = deg * 0.017453292f;
    float ca = cosf(a), sa = sinf(a);
    V3 nr = vadd(vmul(c->right, ca), vmul(c->up, sa));
    V3 nu = vadd(vmul(c->right, -sa), vmul(c->up, ca));
    c->right = nr;
    c->up = nu;
}

float cam_roll_degrees(float authored)
{
    const char *e = getenv("WU_ROLL_TEST");
    return e ? (float)atof(e) : authored;
}
