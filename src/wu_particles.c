/* wu_particles implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_particles.h"
#include "wu_cartoon.h" /* hash_u32 for wander phases */

/* Composite constants (values unchanged). */
#define PS_CH    3
#define PS_CHMAX 255.0f
#define PS_TRAIL_MAXSEG 64   /* cap on interpolated stamps per trail segment */
#define PS_SOFT_CURVE 3.0f
/* smoothstep profile coefficient (t*t*(C - 2t)) */
#define PS_STRETCH_HALF 0.5f
#define PS_WANDER_DEFAULT_FREQ 1.0f
#define PS_WANDER_HASH_SHIFT 8
#define PS_WANDER_HASH_MULT 2654435761u
#define PS_WANDER_HASH_DIV_F 16777216.0f
#define PS_WANDER_F1 1.0f
#define PS_WANDER_F2 1.31f
#define PS_WANDER_F3 0.83f
#define PS_WANDER_P2 1.7f
#define PS_WANDER_P3 2.9f   /* streak half-length is half the travel over the stretch window */
#define PS_STRETCH_Z 0.05f     /* second projection must also clear the near plane */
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
    free(ps->hist); free(ps->hist_head); free(ps->hist_n);
    ps->hist = NULL; ps->hist_head = NULL; ps->hist_n = NULL; ps->trail = 0;
    ps->cap = ps->alive = 0;
}

void ps_trail_enable(ParticleSystem *ps, int n)
{
    if (!ps || n < 1 || ps->cap < 1) return;
    free(ps->hist); free(ps->hist_head); free(ps->hist_n);
    ps->hist = (float *)calloc((size_t)ps->cap * (size_t)n * PS_CH, sizeof(float));
    ps->hist_head = (int *)calloc((size_t)ps->cap, sizeof(int));
    ps->hist_n = (int *)calloc((size_t)ps->cap, sizeof(int));
    ps->trail = (ps->hist && ps->hist_head && ps->hist_n) ? n : 0;
}

int ps_alive(const ParticleSystem *ps) { return ps ? ps->alive : 0; }

/* Spawn one particle at speed_scale times the emitter speed range (burst uses >1). Same rand
   consumption order as the old inline spawn, so stepped paths stay byte-identical. */
static int ps_spawn_one(ParticleSystem *ps, float speed_scale)
{
    int slot = -1;
    for (int i = 0; i < ps->cap; ++i)
        if (ps->p[i].life <= 0.0f) { slot = i; break; }
    if (slot < 0) return 0;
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
    q->vel = vmul(vnorm(d), (ps->e.speed_min + wu_rand01(&ps->seed) * (ps->e.speed_max - ps->e.speed_min)) * speed_scale);
    q->age = 0.0f;
    q->life = ps->e.life_min + wu_rand01(&ps->seed) * (ps->e.life_max - ps->e.life_min);
    q->size = ps->e.size_min + wu_rand01(&ps->seed) * (ps->e.size_max - ps->e.size_min);
    if (ps->trail > 0) { ps->hist_n[slot] = 0; ps->hist_head[slot] = 0; }
    return 1;
}

int ps_burst(ParticleSystem *ps, int n, float speed_scale)
{
    if (!ps || !ps->p || n < 1) return 0;
    int spawned = 0;
    for (int i = 0; i < n; ++i) {
        if (!ps_spawn_one(ps, speed_scale > 0.0f ? speed_scale : 1.0f)) break;
        ++spawned;
    }
    int alive = 0;
    for (int i = 0; i < ps->cap; ++i) if (ps->p[i].life > 0.0f) alive++;
    ps->alive = alive;
    return spawned;
}

/* Curl turbulence: curl of a vector potential built from trilinear value noise (integer PCG-style
   lattice hash, no sin -- bit-portable), central differences at ONE shared epsilon, so the discrete
   divergence cancels term for term (Bridson 2007; Field4 curl3). A pure function of (pos, sim_t):
   spatially coherent (nearby particles swirl together, unlike per-particle wander), and identical
   trajectories for identical states. sim_t restarts at chunk starts, like the rate envelope. */
#define PS_HASH_MX 374761393u
#define PS_HASH_MY 668265263u
#define PS_HASH_MZ 1274126177u
#define PS_HASH_SHIFT1 13
#define PS_HASH_SHIFT2 16
#define PS_HASH_SHIFT3 8
#define PS_NOISE_INV_2P24 5.9604645e-8f
#define PS_CURL_EPS 0.1f
#define PS_CURL_DEFAULT_FREQ 1.0f
#define PS_CURL_OFF1 13.7f
#define PS_CURL_OFF2 27.3f
#define PS_CURL_OFF3 41.9f
#define PS_CURL_DRIFT 0.21f
#define PS_CURL_DRIFT2 1.7f
#define PS_CURL_DRIFT3 0.6f
#define PS_CURL_M1 (-1.0f)
#define PS_NOISE_THREE 3.0f

static float ps_hash3(int x, int y, int z)
{
    uint32_t h = (uint32_t)x * PS_HASH_MX + (uint32_t)y * PS_HASH_MY + (uint32_t)z * PS_HASH_MZ;
    h = (h ^ (h >> PS_HASH_SHIFT1)) * PS_HASH_MZ;
    h ^= h >> PS_HASH_SHIFT2;
    return (float)(h >> PS_HASH_SHIFT3) * PS_NOISE_INV_2P24;
}

static float ps_noise3(V3 p)
{
    float fx = floorf(p.x), fy = floorf(p.y), fz = floorf(p.z);
    int ix = (int)fx, iy = (int)fy, iz = (int)fz;
    float ux = p.x - fx, uy = p.y - fy, uz = p.z - fz;
    float sx = ux * ux * (PS_NOISE_THREE - 2.0f * ux);
    float sy = uy * uy * (PS_NOISE_THREE - 2.0f * uy);
    float sz = uz * uz * (PS_NOISE_THREE - 2.0f * uz);
    float c000 = ps_hash3(ix, iy, iz),     c100 = ps_hash3(ix + 1, iy, iz);
    float c010 = ps_hash3(ix, iy + 1, iz), c110 = ps_hash3(ix + 1, iy + 1, iz);
    float c001 = ps_hash3(ix, iy, iz + 1),     c101 = ps_hash3(ix + 1, iy, iz + 1);
    float c011 = ps_hash3(ix, iy + 1, iz + 1), c111 = ps_hash3(ix + 1, iy + 1, iz + 1);
    float x00 = c000 + (c100 - c000) * sx, x10 = c010 + (c110 - c010) * sx;
    float x01 = c001 + (c101 - c001) * sx, x11 = c011 + (c111 - c011) * sx;
    float y0 = x00 + (x10 - x00) * sy, y1 = x01 + (x11 - x01) * sy;
    return y0 + (y1 - y0) * sz;
}

static V3 ps_potential(V3 s, float t)
{
    V3 drift = v3(t * PS_CURL_DRIFT, t * PS_CURL_DRIFT * PS_CURL_DRIFT2, t * PS_CURL_DRIFT * PS_CURL_DRIFT3);
    return v3(ps_noise3(vadd(vadd(s, drift), v3(PS_CURL_OFF1, PS_CURL_OFF1, PS_CURL_OFF1))),
              ps_noise3(vadd(vadd(s, drift), v3(PS_CURL_OFF2, PS_CURL_OFF2, PS_CURL_OFF2))),
              ps_noise3(vadd(vadd(s, drift), v3(PS_CURL_OFF3, PS_CURL_OFF3, PS_CURL_OFF3))));
}

static float ps_pot_comp(V3 s, float t, int comp, int axis, float sgn)
{
    V3 q = s;
    if (axis == 0) q.x += sgn * PS_CURL_EPS; else if (axis == 1) q.y += sgn * PS_CURL_EPS; else q.z += sgn * PS_CURL_EPS;
    V3 psi = ps_potential(q, t);
    return comp == 0 ? psi.x : comp == 1 ? psi.y : psi.z;
}

static V3 ps_curl_at(V3 s, float t)
{
    /* curl = (dpsi_z/dy - dpsi_y/dz, dpsi_x/dz - dpsi_z/dx, dpsi_y/dx - dpsi_x/dy), central diffs */
    float inv = 1.0f / (2.0f * PS_CURL_EPS);
    float dzy = (ps_pot_comp(s, t, 2, 1, 1.0f) - ps_pot_comp(s, t, 2, 1, PS_CURL_M1)) * inv;
    float dyz = (ps_pot_comp(s, t, 1, 2, 1.0f) - ps_pot_comp(s, t, 1, 2, PS_CURL_M1)) * inv;
    float dxz = (ps_pot_comp(s, t, 0, 2, 1.0f) - ps_pot_comp(s, t, 0, 2, PS_CURL_M1)) * inv;
    float dzx = (ps_pot_comp(s, t, 2, 0, 1.0f) - ps_pot_comp(s, t, 2, 0, PS_CURL_M1)) * inv;
    float dyx = (ps_pot_comp(s, t, 1, 0, 1.0f) - ps_pot_comp(s, t, 1, 0, PS_CURL_M1)) * inv;
    float dxy = (ps_pot_comp(s, t, 0, 1, 1.0f) - ps_pot_comp(s, t, 0, 1, PS_CURL_M1)) * inv;
    return v3(dzy - dyz, dxz - dzx, dyx - dxy);
}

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
        if (ps->wander > 0.0f) {
            /* Closed-form sine wander (SimdVerletWind-style gust spectrum over per-particle phases):
               a pure function of (age, slot), so stepped paths stay deterministic and chunk-exact.
               Spatially coherent curl-noise gusts would need a shared sim clock, which breaks
               chunk starts (item 63 property); phases per slot are the cheap honest form here. */
            float fr = ps->wander_freq > 0.0f ? ps->wander_freq : PS_WANDER_DEFAULT_FREQ;
            float ph = (float)((hash_u32((uint32_t)i * PS_WANDER_HASH_MULT) >> PS_WANDER_HASH_SHIFT) * (PS_WANDER_DEFAULT_FREQ / PS_WANDER_HASH_DIV_F)) * TAU;
            V3 wa = v3(sinf(q->age * fr * PS_WANDER_F1 + ph),
                       sinf(q->age * fr * PS_WANDER_F2 + ph * PS_WANDER_P2),
                       sinf(q->age * fr * PS_WANDER_F3 + ph * PS_WANDER_P3));
            q->vel = vadd(q->vel, vmul(wa, ps->wander * dt));
        }
        if (ps->curl > 0.0f) {
            float cf = ps->curl_freq > 0.0f ? ps->curl_freq : PS_CURL_DEFAULT_FREQ;
            V3 wa2 = ps_curl_at(vmul(q->pos, cf), ps->sim_t);
            q->vel = vadd(q->vel, vmul(wa2, ps->curl * dt));
        }
        q->vel = vmul(q->vel, clampf(1.0f - ps->e.drag * dt, 0.0f, 1.0f));
        q->pos = vadd(q->pos, vmul(q->vel, dt));
        if (ps->floor_on && q->pos.y < ps->floor_y) {
            q->pos.y = ps->floor_y;
            if (q->vel.y < 0.0f) {
                float vin = -q->vel.y;
                q->vel.y = vin >= ps->floor_sleep ? vin * ps->floor_rest : 0.0f;
            }
            q->vel.x *= ps->floor_friction;
            q->vel.z *= ps->floor_friction;
        }
    }
    /* spawn (rate envelope over emitter time, the Niagara Spawn Rate curve form; off by default) */
    float env_mult = 1.0f;
    if (ps->env_t1 > ps->env_t0) {
        float u = clampf((ps->sim_t - ps->env_t0) / (ps->env_t1 - ps->env_t0), 0.0f, 1.0f);
        env_mult = ps->env_a + (ps->env_b - ps->env_a) * u;
        if (env_mult < 0.0f) env_mult = 0.0f;
    }
    ps->sim_t += dt;
    ps->spawn_acc += ps->e.rate * env_mult * dt;
    while (ps->spawn_acc >= 1.0f) {
        ps->spawn_acc -= 1.0f;
        if (!ps_spawn_one(ps, 1.0f)) break;        /* full: drop the spawn rather than overwrite a life */
    }
    int alive = 0;
    for (int i = 0; i < ps->cap; ++i) if (ps->p[i].life > 0.0f) alive++;
    ps->alive = alive;
    if (ps->trail > 0) {
        for (int i = 0; i < ps->cap; ++i) {
            if (ps->p[i].life <= 0.0f) continue;
            int hd = (ps->hist_head[i] + 1) % ps->trail;
            ps->hist_head[i] = hd;
            float *hp = &ps->hist[((size_t)i * ps->trail + hd) * PS_CH];
            hp[0] = ps->p[i].pos.x; hp[1] = ps->p[i].pos.y; hp[2] = ps->p[i].pos.z;
            if (ps->hist_n[i] < ps->trail) ps->hist_n[i]++;
        }
    }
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

/* One disc stamp at a world position (the splat workhorse; trails stamp history points through it too).
   The lit factor is hoisted out of the pixel loop: ps_lit reads the frame at pos, the same value for
   every pixel of this disc, so the arithmetic per pixel is unchanged. */
static int ps_stamp(Frame *f, Cam *cam, const ParticleSystem *ps, V3 pos, V3 vel, float size, const float col[4])
{
    if (col[3] <= 0.001f) return 0;
    V3 vp = cam_view(cam, pos);
    if (vp.z <= 0.05f) return 0;                       /* behind the near plane */
    float sx, sy, sz;
    cam_project(cam, vp, &sx, &sy, &sz);
    float rad_raw = size * cam->f / vp.z * 0.5f;
    /* A mote smaller than a pixel still has to carry only the light it scatters: paint it at full strength and it is
       a hard white pixel that the AA pass then smears into a plus sign — which is what the dust looked like at 4x
       zoom once the acne was gone. Coverage scales the sprite's weight, not its size. */
    float cov = rad_raw < 1.0f ? rad_raw * rad_raw : 1.0f;
    if (cov <= 0.0f) return 0;
    float rad = rad_raw < 0.5f ? 0.5f : rad_raw;
    /* Velocity stretch (opt-in, seconds of travel): the disc elongates along its SCREEN velocity, so a
       particle flying at the camera stays round and a fast cross-screen spark streaks. stretch==0 keeps
       the stamp a round disc, byte-identical to the unstretched splat. */
    float ax = rad, bx = rad, dxn = 1.0f, dyn = 0.0f, boxr = rad;
    if (ps->stretch > 0.0f) {
        V3 vp2 = cam_view(cam, vadd(pos, vel));
        if (vp2.z > PS_STRETCH_Z) {
            float sx2, sy2, sz2;
            cam_project(cam, vp2, &sx2, &sy2, &sz2);
            float svx = sx2 - sx, svy = sy2 - sy, sl2 = svx * svx + svy * svy;
            if (sl2 > 0.0f) {
                float sl = sqrtf(sl2);
                dxn = svx / sl; dyn = svy / sl;
                ax = rad + PS_STRETCH_HALF * sl * ps->stretch;
                boxr = ax;
            }
        }
    }
    int x0 = (int)(sx - boxr), x1 = (int)(sx + boxr);
    int y0 = (int)(sy - boxr), y1 = (int)(sy + boxr);
    if (x1 < 0 || y1 < 0 || x0 >= f->w || y0 >= f->h) return 0;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= f->w) x1 = f->w - 1;
    if (y1 >= f->h) y1 = f->h - 1;
    float soft = clampf(ps->soft, 0.0f, 1.0f);
    float lit = ps->light_scale > 0.0f ? ps_lit(f, pos) * ps->light_scale : 1.0f;
    if (lit > 1.0f) lit = 1.0f;
    lit *= cov;
    int painted = 0;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            float dx = (float)x + 0.5f - sx, dy = (float)y + 0.5f - sy;
            float rr = 0.0f;
            if (ax == bx) {
                if (dx * dx + dy * dy > rad * rad) continue;
                rr = sqrtf(dx * dx + dy * dy) / rad;
            } else {
                float u = dx * dxn + dy * dyn, v = -dx * dyn + dy * dxn;
                float q = (u / ax) * (u / ax) + (v / bx) * (v / bx);
                if (q > 1.0f) continue;
                rr = sqrtf(q);
            }
            int idx = y * f->w + x;
            if (sz > f->zb[idx] + 1e-3f) continue;     /* behind opaque geometry */
            float a = col[3];
            if (ps->soft_depth > 0.0f) {
                float g = (f->zb[idx] - sz) / ps->soft_depth;
                g = g < 0.0f ? 0.0f : g > 1.0f ? 1.0f : g;
                a *= g * g * (PS_SOFT_CURVE - 2.0f * g);
            }
            if (soft > 0.0f) {
                float tt = 1.0f - rr < 0.0f ? 0.0f : 1.0f - rr;
                float fall = tt * tt * (PS_SOFT_CURVE - 2.0f * tt);
                a *= 1.0f - soft + soft * fall;
            }
            for (int c = 0; c < PS_CH; ++c) {
                float src = (c == 0 ? col[0] : c == 1 ? col[1] : col[2]) * PS_CHMAX * lit;
                float dst = (float)f->rgb[idx * PS_CH + c];
                float out = ps->additive ? dst + src * a                            /* scattering adds */
                                         : dst * (1.0f - a) + src * a;              /* smoke occludes */
                f->rgb[idx * PS_CH + c] = (uint8_t)(clampf(out, 0.0f, PS_CHMAX) + 0.5f);
            }
            painted++;
        }
    return painted;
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
        /* Size over life (opt-in): linear multiplier between the birth and death ends over normalized
           age. Both ends <=0 (the memset default) means 1.0 -- constant size, the legacy splat. */
        float sb = ps->size_birth > 0.0f ? ps->size_birth : 1.0f;
        float sd = ps->size_death > 0.0f ? ps->size_death : 1.0f;
        float psz = q->size;
        if (sb != 1.0f || sd != 1.0f) {
            float u = clampf(q->age / q->life, 0.0f, 1.0f);
            psz = q->size * (sb + (sd - sb) * u);
        }
        /* Trail stamps first (oldest to newest, alpha fading along the path), live disc last on top.
           Consecutive history points are bridged with interpolated stamps at half-disc spacing --
           stamping only the recorded points strobes at speed (measured: dotted rows, not comets). */
        if (ps->trail > 0 && ps->hist_n && ps->hist_n[i] > 0) {
            int hn = ps->hist_n[i];
            for (int seg = hn; seg >= 1; --seg) {
                /* segment age seg (older end) -> seg-1 (newer end); seg==1 ends at the live position */
                V3 A, B;
                float fa = (float)(hn + 1 - seg) / (float)(hn + 1), fb = (float)(hn + 2 - seg) / (float)(hn + 1);
                {   int sa = (ps->hist_head[i] - (seg - 1) + ps->trail) % ps->trail;
                    const float *ha = &ps->hist[((size_t)i * ps->trail + sa) * PS_CH];
                    A = v3(ha[0], ha[1], ha[2]); }
                if (seg == 1) { B = q->pos; fb = 1.0f; }
                else { int sb = (ps->hist_head[i] - (seg - 2) + ps->trail) % ps->trail;
                       const float *hb = &ps->hist[((size_t)i * ps->trail + sb) * PS_CH];
                       B = v3(hb[0], hb[1], hb[2]); }
                float dist = vlen(vsub(B, A));
                int ns = (int)(dist / (psz * 0.5f)) + 1;
                if (ns > PS_TRAIL_MAXSEG) ns = PS_TRAIL_MAXSEG;
                for (int j = 0; j < ns; ++j) {
                    float u = (float)j / (float)ns;
                    float tcol[4] = { col[0], col[1], col[2], col[3] * (fa + (fb - fa) * u) };
                    painted += ps_stamp(f, cam, ps, vadd(A, vmul(vsub(B, A), u)), v3(0.0f, 0.0f, 0.0f), psz, tcol);
                }
            }
        }
        painted += ps_stamp(f, cam, ps, q->pos, q->vel, psz, col);
    }
    return painted;
}
