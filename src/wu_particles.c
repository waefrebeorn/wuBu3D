/* wu_particles implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_particles.h"

/* Composite constants (values unchanged). */
#define PS_CH    3
#define PS_CHMAX 255.0f
#include "wu_num.h"

int ps_init(ParticleSystem *ps, int cap, Emitter e, const FxStop *ramp, int nstops, uint32_t seed)
{
    if (!ps || cap < 1) return -1;
    memset(ps, 0, sizeof(*ps));
    ps->p = (Particle *)calloc((size_t)cap, sizeof(Particle));
    if (!ps->p) return -2;
    ps->cap = cap;
    ps->e = e;
    if (vlen(ps->e.dir) < 1e-6f) ps->e.dir = v3(0, 1, 0);
    ps->e.dir = vnorm(ps->e.dir);
    ps->ramp = ramp;
    ps->nstops = nstops;
    ps->seed = seed ? seed : 1u;
    return 0;
}

void ps_free(ParticleSystem *ps)
{
    if (!ps) return;
    free(ps->p);
    ps->p = NULL;
    ps->cap = ps->alive = 0;
}

int ps_alive(const ParticleSystem *ps) { return ps ? ps->alive : 0; }

int ps_step(ParticleSystem *ps, float dt)
{
    if (!ps || !ps->p || dt <= 0.0f) return 0;
    /* integrate + retire first, so a slot freed this step can be reused by this step's spawns */
    for (int i = 0; i < ps->cap; ++i) {
        Particle *q = &ps->p[i];
        if (q->life <= 0.0f) continue;
        q->age += dt;
        if (q->age >= q->life) { q->life = 0.0f; continue; }
        q->vel = vadd(q->vel, vmul(v3(0, -ps->e.gravity, 0), dt));
        q->vel = vadd(q->vel, vmul(ps->e.wind, dt));
        q->vel = vmul(q->vel, clampf(1.0f - ps->e.drag * dt, 0.0f, 1.0f));
        q->pos = vadd(q->pos, vmul(q->vel, dt));
    }
    /* spawn */
    ps->spawn_acc += ps->e.rate * dt;
    while (ps->spawn_acc >= 1.0f) {
        ps->spawn_acc -= 1.0f;
        int slot = -1;
        for (int i = 0; i < ps->cap; ++i)
            if (ps->p[i].life <= 0.0f) { slot = i; break; }
        if (slot < 0) break;                       /* full: drop the spawn rather than overwrite a life */
        Particle *q = &ps->p[slot];
        float a = wu_rand01(&ps->seed) * TAU * ps->e.spread;
        float r = sqrtf(wu_rand01(&ps->seed));
        V3 side = vnorm(vcross(ps->e.dir, v3(0, 0, 1)));
        if (vlen(side) < 1e-4f) side = v3(1, 0, 0);
        V3 updir = vcross(side, ps->e.dir);
        V3 d = vadd(vmul(side, cosf(a) * r), vmul(updir, sinf(a) * r));
        d = vadd(vmul(ps->e.dir, 1.0f - ps->e.spread * 0.5f), d);
        d = vnorm(d);
        d.y += ps->e.up_bias;
        q->pos = vadd(ps->e.origin,
                      v3((wu_rand01(&ps->seed) * 2.0f - 1.0f) * ps->e.spawn_half.x,
                         (wu_rand01(&ps->seed) * 2.0f - 1.0f) * ps->e.spawn_half.y,
                         (wu_rand01(&ps->seed) * 2.0f - 1.0f) * ps->e.spawn_half.z));
        q->vel = vmul(vnorm(d), ps->e.speed_min + wu_rand01(&ps->seed) * (ps->e.speed_max - ps->e.speed_min));
        q->age = 0.0f;
        q->life = ps->e.life_min + wu_rand01(&ps->seed) * (ps->e.life_max - ps->e.life_min);
        q->size = ps->e.size_min + wu_rand01(&ps->seed) * (ps->e.size_max - ps->e.size_min);
    }
    int alive = 0;
    for (int i = 0; i < ps->cap; ++i) if (ps->p[i].life > 0.0f) alive++;
    ps->alive = alive;
    return alive;
}

void ps_color(const ParticleSystem *ps, int i, float out[4])
{
    if (!ps || !ps->ramp || ps->nstops < 1 || i < 0 || i >= ps->cap) {
        if (out) { out[0] = out[1] = out[2] = out[3] = 0.0f; }
        return;
    }
    const Particle *q = &ps->p[i];
    float t = q->life > 1e-6f ? clampf(q->age / q->life, 0.0f, 1.0f) : 1.0f;
    if (ps->nstops == 1) {
        out[0] = ps->ramp[0].r; out[1] = ps->ramp[0].g;
        out[2] = ps->ramp[0].b; out[3] = ps->ramp[0].a;
        return;
    }
    float pos = t * (float)(ps->nstops - 1);
    int i0 = (int)pos;
    if (i0 >= ps->nstops - 1) i0 = ps->nstops - 2;
    float f = pos - (float)i0;
    const FxStop *a = &ps->ramp[i0], *b = &ps->ramp[i0 + 1];
    out[0] = a->r + (b->r - a->r) * f;
    out[1] = a->g + (b->g - a->g) * f;
    out[2] = a->b + (b->b - a->b) * f;
    out[3] = a->a + (b->a - a->a) * f;
}

/* A disc, depth tested against the frame: particles behind a wall must not bleed through it. Alpha is the
   ramp's, so a spark fades instead of vanishing between two frames. */
float ps_lit(const Frame *f, V3 p)
{
    if (!f) return 0.0f;
    float acc = 0.0f;
    for (int L = 0; L < 8; ++L) {
        if (f->lint[L] <= 0.0f) continue;        /* an unused slot, not a dim light */
        V3 d = vsub(f->lights[L], p);
        float d2 = vdot(d, d);
        /* DISTANCE, not magnitude. `lint` is pre-multiplied by the rig so that the 1/(1+d^2) falloff normalises at the
           SUBJECT, which makes it huge — using its value here clamped every mote in the room to full brightness and the
           first lit-dust render looked identical to the unlit one. What the eye needs is relative distance: a mote
           within PS_LIGHT_REF of a light is fully lit, one three times further is a fifth of that. */
        float r = d2 / (PS_LIGHT_REF * PS_LIGHT_REF);
        acc += 1.0f / (1.0f + r);
    }
    return acc > 1.0f ? 1.0f : acc;
}

int ps_splat(Frame *f, Cam *cam, const ParticleSystem *ps)
{
    if (!f || !f->rgb || !f->zb || !cam || !ps) return 0;
    int painted = 0;
    for (int i = 0; i < ps->cap; ++i) {
        const Particle *q = &ps->p[i];
        if (q->life <= 0.0f) continue;
        float col[4];
        ps_color(ps, i, col);
        if (col[3] <= 0.001f) continue;
        V3 vp = cam_view(cam, q->pos);
        if (vp.z <= 0.05f) continue;                       /* behind the near plane */
        float sx, sy, sz;
        cam_project(cam, vp, &sx, &sy, &sz);
        float rad_raw = q->size * cam->f / vp.z * 0.5f;
        /* A mote smaller than a pixel still has to carry only the light it scatters: paint it at full strength and it is
           a hard white pixel that the AA pass then smears into a plus sign — which is what the dust looked like at 4x
           zoom once the acne was gone. Coverage scales the sprite's weight, not its size. */
        float cov = rad_raw < 1.0f ? rad_raw * rad_raw : 1.0f;
        if (cov <= 0.0f) continue;
        float rad = rad_raw < 0.5f ? 0.5f : rad_raw;
        int x0 = (int)(sx - rad), x1 = (int)(sx + rad);
        int y0 = (int)(sy - rad), y1 = (int)(sy + rad);
        if (x1 < 0 || y1 < 0 || x0 >= f->w || y0 >= f->h) continue;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= f->w) x1 = f->w - 1;
        if (y1 >= f->h) y1 = f->h - 1;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                float dx = (float)x + 0.5f - sx, dy = (float)y + 0.5f - sy;
                if (dx * dx + dy * dy > rad * rad) continue;
                int idx = y * f->w + x;
                if (sz > f->zb[idx] + 1e-3f) continue;     /* behind opaque geometry */
                float lit = ps->light_scale > 0.0f ? ps_lit(f, q->pos) * ps->light_scale : 1.0f;
                if (lit > 1.0f) lit = 1.0f;
                lit *= cov;
                for (int c = 0; c < PS_CH; ++c) {
                    float src = (c == 0 ? col[0] : c == 1 ? col[1] : col[2]) * PS_CHMAX * lit;
                    float dst = (float)f->rgb[idx * PS_CH + c];
                    float out = ps->additive ? dst + src * col[3]                       /* scattering adds */
                                             : dst * (1.0f - col[3]) + src * col[3];    /* smoke occludes */
                    f->rgb[idx * PS_CH + c] = (uint8_t)(clampf(out, 0.0f, PS_CHMAX) + 0.5f);
                }
                painted++;
            }
    }
    return painted;
}
