/* wu_camera implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_camera.h"
#include <stdio.h>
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

V3 cam_view(Cam *c, V3 p)
{
    V3 d = vsub(p, c->eye);
    return v3(vdot(d, c->right), vdot(d, c->up), vdot(d, c->fwd));
}

void cam_project(Cam *c, V3 v, float *sx, float *sy, float *z)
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

