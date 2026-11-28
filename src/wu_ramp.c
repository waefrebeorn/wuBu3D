/* wu_ramp — see wu_ramp.h for why the ramp is not a quantiser. */
#include "wu_ramp.h"

/* clampf was defined here as well as in wu_math.h — the same three-way compare, twice in the tree. Found the moment
   dupcheck started scanning headers: a duplicated `static inline` is invisible if you only look at translation units.
   The local copy was NOT redundant the way it looked: this file did not include wu_math.h at all, so removing it
   without adding the include produced `implicit declaration of function 'clampf'`. */
#include "wu_math.h"

void ramp_identity(ToneRamp *r)
{
    if (!r) return;
    r->n = 1;
    r->soft = 0.0f;
    r->b[0].at = 0.0f;
    r->b[0].tint[0] = 1.0f;
    r->b[0].tint[1] = 1.0f;
    r->b[0].tint[2] = 1.0f;
}

int ramp_add(ToneRamp *r, float at, float tr, float tg, float tb)
{
    if (!r || r->n >= WU_RAMP_MAX) return 0;
    if (at > 1.0f) return 0;
    if (r->n > 0) {
        float last = r->b[r->n - 1].at;
        if (!(at > last)) return 0;                 /* unordered or duplicated start: refuse, do not sort */
    }
    r->b[r->n].at = r->n == 0 ? 0.0f : at;          /* band 0 owns the dark end, always */
    r->b[r->n].tint[0] = tr;
    r->b[r->n].tint[1] = tg;
    r->b[r->n].tint[2] = tb;
    r->n++;
    return 1;
}

float ramp_wrap(float ndl, float k)
{
    if (k < 0.0f) k = 0.0f;
    return clampf((ndl + k) / (1.0f + k), 0.0f, 1.0f);
}

int ramp_band_at(const ToneRamp *r, float t)
{
    int k = 0;
    if (!r || r->n < 1) return 0;
    t = clampf(t, 0.0f, 1.0f);
    for (int i = 1; i < r->n; ++i) {
        if (t >= r->b[i].at) k = i;
        else break;
    }
    return k;
}

float ramp_edge(float t, float at, float soft, float dw)
{
    float w = (soft > 0.0f ? soft : 0.0f) + (dw > 0.0f ? dw : 0.0f);
    if (!(w > 1e-6f)) return t < at ? 0.0f : 1.0f;  /* hard step, and it is exact: no 0.5 at the threshold */
    return clampf((t - at) / w + 0.5f, 0.0f, 1.0f);
}

void ramp_shade(const ToneRamp *r, float t, float dw, const float alb[3], float out[3])
{
    float tint[3];
    if (!r || !alb || !out) return;
    if (r->n < 1) {                                 /* no ramp configured: pass the albedo through */
        out[0] = alb[0]; out[1] = alb[1]; out[2] = alb[2];
        return;
    }
    t = clampf(t, 0.0f, 1.0f);
    tint[0] = r->b[0].tint[0];
    tint[1] = r->b[0].tint[1];
    tint[2] = r->b[0].tint[2];
    /* Blend in order: each boundary can only pull the running tint toward its own band, so edges that overlap
       (soft wider than the band spacing) yield a smooth ramp rather than a band inversion. */
    for (int i = 1; i < r->n; ++i) {
        float e = ramp_edge(t, r->b[i].at, r->soft, dw);
        if (e <= 0.0f) continue;
        tint[0] += (r->b[i].tint[0] - tint[0]) * e;
        tint[1] += (r->b[i].tint[1] - tint[1]) * e;
        tint[2] += (r->b[i].tint[2] - tint[2]) * e;
        if (e >= 1.0f) {                            /* fully inside this band: later bands cannot reach back */
            /* keep accumulating anyway; a later edge at a higher `at` has e = 0 here by construction */
        }
    }
    out[0] = tint[0] * alb[0];
    out[1] = tint[1] * alb[1];
    out[2] = tint[2] * alb[2];
}
