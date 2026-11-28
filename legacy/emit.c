/* emit.c — emitters and colour ramps, the census row with the most products behind it (56).

A particle system that only moves points is a physics demo. What makes fire read as fire is that the
COLOUR changes over each particle's life: white-hot at birth, yellow, then orange, then a dark red
edge, fading out. What makes smoke read as smoke is the opposite — grey, darkening as it cools,
spreading. Neither is a texture; both are a ramp sampled by a per-particle age.

Interface is deliberately one call per frame:

    wubu_emit_frame(ps, &count, max, dt, cfg, ramp, nstops, rgba_out)

    ps        max * 9 floats: x,y,z, vx,vy,vz, age, life, size
    cfg       rate, life_min, life_max, speed_min, speed_max, spread, size_min, size_max,
              gravity, drag, wind_x, wind_y, wind_z, up_bias, origin_x, origin_y, origin_z
    ramp      nstops * 4 floats: r, g, b, a in 0..1, sampled across age/life

Sizes shrink or grow across life (size_end in cfg), which is the difference between a spark that
shrinks to nothing and an ember that just stops existing.
*/

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#define PSTRIDE 9
#define CFG_N 21

static inline uint32_t _rng(uint32_t *s)
{
    *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5;
    return *s;
}

static inline float _f01(uint32_t *s) { return (float)(_rng(s) & 0xFFFFFF) / 16777215.0f; }

/* 5-stop ramp with linear segments: enough for fire and smoke, and it stays readable in code */
void wubu_ramp(const float *stops, int n, float t, float out[4])
{
    if (!stops || n < 1) { out[0] = out[1] = out[2] = 1.0f; out[3] = 1.0f; return; }
    if (n == 1 || t <= 0.0f) {
        for (int c = 0; c < 4; ++c) out[c] = stops[c];
        return;
    }
    if (t >= 1.0f) {
        for (int c = 0; c < 4; ++c) out[c] = stops[(n - 1) * 4 + c];
        return;
    }
    float x = t * (float)(n - 1);
    int i = (int)x;
    if (i > n - 2) i = n - 2;
    float f = x - (float)i;
    for (int c = 0; c < 4; ++c) {
        float a = stops[i * 4 + c], b = stops[(i + 1) * 4 + c];
        out[c] = a + (b - a) * f;
    }
}

int wubu_emit_frame(float *ps, int *count, int max, float dt, const float *cfg,
                    const float *ramp, int nstops, float *rgba, uint32_t *seed)
{
    if (!ps || !count || !cfg || max < 1) return -1;
    uint32_t s = seed ? *seed : 0x9E3779B9u;
    int n = *count;
    if (n > max) n = max;

    float rate = cfg[0];
    float life_min = cfg[1], life_max = cfg[2];
    float sp_min = cfg[3], sp_max = cfg[4];
    float spread = cfg[5];
    float sz_min = cfg[6], sz_max = cfg[7];
    float grav = cfg[8], drag = cfg[9];
    float wx = cfg[10], wy = cfg[11], wz = cfg[12];
    float up = cfg[13];
    float ox = cfg[14], oy = cfg[15], oz = cfg[16];
    float size_end = cfg[17];          /* multiplier applied at end of life */
    float turbulence = cfg[18];
    float burst = cfg[19];             /* extra particles this frame */
    float twinkle = cfg[20];

    /* spawn: a fractional accumulator, or the rate changes whenever fps does */
    float want = rate * dt + burst;
    int spawn = (int)want;
    if (_f01(&s) < (want - (float)spawn)) spawn++;
    for (int k = 0; k < spawn && n < max; ++k) {
        float *q = ps + (size_t)n * PSTRIDE;
        float th = _f01(&s) * 6.2831853f;
        float ph = (_f01(&s) - 0.5f) * spread;
        float sp = sp_min + (sp_max - sp_min) * _f01(&s);
        q[0] = ox + (_f01(&s) - 0.5f) * 0.05f;
        q[1] = oy + (_f01(&s) - 0.5f) * 0.05f;
        q[2] = oz + (_f01(&s) - 0.5f) * 0.05f;
        q[3] = cosf(th) * cosf(ph) * sp;
        q[4] = sinf(ph) * sp + up * sp;
        q[5] = sinf(th) * cosf(ph) * sp;
        q[6] = 0.0f;
        q[7] = life_min + (life_max - life_min) * _f01(&s);
        q[8] = sz_min + (sz_max - sz_min) * _f01(&s);
        n++;
    }

    /* integrate and compact; a dead particle is overwritten by the last live one, which keeps the
       array dense so the splat pass never walks holes */
    int live = 0;
    for (int i = 0; i < n; ++i) {
        float *q = ps + (size_t)i * PSTRIDE;
        q[6] += dt;
        if (q[6] >= q[7]) continue;
        float t = q[6] / (q[7] > 1e-4f ? q[7] : 1e-4f);
        q[4] -= grav * dt;
        float d = 1.0f - drag * dt;
        if (d < 0.0f) d = 0.0f;
        q[3] *= d; q[4] *= d; q[5] *= d;
        if (turbulence > 0.0f) {
            float swirl = turbulence * dt;
            q[3] += sinf(q[6] * 7.0f + (float)i) * swirl;
            q[5] += cosf(q[6] * 5.0f + (float)i * 0.7f) * swirl;
        }
        q[3] += wx * dt;
        q[4] += wy * dt;
        q[5] += wz * dt;
        q[0] += q[3] * dt;
        q[1] += q[4] * dt;
        q[2] += q[5] * dt;

        /* size stays the BASE size: scaling it here compounds every frame (by frame 100 a fire has
           multiplied by 1.8 a hundred times or, for a shrinking preset, collapsed to zero). The
           displayed size is base * (1 + (size_end - 1) * t), computed by whoever draws it. */

        if (rgba && ramp) {
            float col[4];
            wubu_ramp(ramp, nstops, t, col);
            if (twinkle > 0.0f) {
                float f = 1.0f - twinkle + twinkle * (0.5f + 0.5f * sinf(q[6] * 23.0f + (float)i * 3.1f));
                col[0] *= f; col[1] *= f; col[2] *= f;
            }
            float *o = rgba + (size_t)live * 4;
            o[0] = col[0] * col[3];
            o[1] = col[1] * col[3];
            o[2] = col[2] * col[3];
            o[3] = col[3];
        }
        if (live != i) {
            float *dst = ps + (size_t)live * PSTRIDE;
            for (int c = 0; c < PSTRIDE; ++c) dst[c] = q[c];
            if (rgba) {
                float *sr = rgba + (size_t)i * 4, *dr = rgba + (size_t)live * 4;
                dr[0] = sr[0]; dr[1] = sr[1]; dr[2] = sr[2]; dr[3] = sr[3];
            }
        }
        live++;
    }
    *count = live;
    if (seed) *seed = s;
    return live;
}
