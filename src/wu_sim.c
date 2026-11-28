/* wu_sim implementation. */
#include "wu_sim.h"

void sim_integrate(V3 *p, V3 *v, V3 accel, float dt, float drag)
{
    if (!p || !v || dt <= 0.0f) return;
    *v = vadd(*v, vmul(accel, dt));
    if (drag > 0.0f) *v = vmul(*v, 1.0f / (1.0f + drag * dt));   /* exponential-ish, never negative */
    *p = vadd(*p, vmul(*v, dt));                                  /* semi-implicit: uses the NEW v */
}

int sim_collide_plane(V3 *p, V3 *v, float plane_y, float restitution)
{
    if (!p || !v) return 0;
    if (p->y > plane_y) return 0;
    p->y = plane_y;
    if (v->y < 0.0f) v->y = -v->y * clampf(restitution, 0.0f, 1.0f);
    return 1;
}

float sim_spring(V3 *p, V3 *v, V3 anchor, float rest, float k, float damp, float dt)
{
    if (!p || !v || dt <= 0.0f || k <= 0.0f) return 0.0f;
    V3 d = vsub(anchor, *p);
    float len = vlen(d);
    V3 dir = len > 1e-6f ? vmul(d, 1.0f / len) : v3(0, 0, 0);
    /* force along the axis, proportional to the EXTENSION (len - rest), not to the length */
    V3 f = vmul(dir, k * (len - rest));
    *v = vadd(*v, vmul(f, dt));
    if (damp > 0.0f) *v = vmul(*v, 1.0f / (1.0f + damp * dt));
    *p = vadd(*p, vmul(*v, dt));
    float ext = len - rest;
    return 0.5f * k * ext * ext;
}

V3 sim_boids(V3 self, V3 self_v, const V3 *flock, const V3 *vel, int n,
             float sep_radius, float w_sep, float w_ali, float w_coh)
{
    V3 steer = v3(0, 0, 0);
    if (!flock || n < 1) return steer;
    V3 sep = v3(0, 0, 0), ali = v3(0, 0, 0), coh = v3(0, 0, 0);
    int ns = 0, nc = 0;
    float r2 = sep_radius * sep_radius;
    for (int i = 0; i < n; ++i) {
        V3 d = vsub(self, flock[i]);
        float d2 = vdot(d, d);
        if (d2 < 1e-12f) continue;
        ali = vadd(ali, vel ? vel[i] : v3(0, 0, 0));
        coh = vadd(coh, flock[i]);
        nc++;
        if (d2 < r2) {
            float dl = sqrtf(d2);
            sep = vadd(sep, vmul(d, 1.0f / (dl * dl)));   /* inverse square: crowding dominates */
            ns++;
        }
    }
    if (ns) steer = vadd(steer, vmul(vnorm(sep), w_sep));
    if (nc) {
        V3 mean_v = vmul(ali, 1.0f / (float)nc);
        V3 mean_p = vmul(coh, 1.0f / (float)nc);
        steer = vadd(steer, vmul(vnorm(vsub(mean_v, self_v)), w_ali));
        steer = vadd(steer, vmul(vnorm(vsub(mean_p, self)), w_coh));
    }
    return steer;
}
