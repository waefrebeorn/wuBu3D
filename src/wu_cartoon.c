/* wu_cartoon implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_cartoon.h"
#include <stdio.h>
#include <string.h>


/* ---------------------------------------------------------------- cartoon animation */

/* Easing. Every cartoon engine needs anticipation and settle, and a linear lerp between poses is the
   single most common reason student animation reads as stiff. Each curve is checked for the two
   properties that define it: f(0)=0, f(1)=1, plus whatever makes it distinct. */


float ease(float t, int kind)
{
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    switch (kind) {
    case EASE_IN: return t * t * t;
    case EASE_OUT: { float u = 1.0f - t; return 1.0f - u * u * u; }
    case EASE_INOUT:
        return t < 0.5f ? 4.0f * t * t * t : 1.0f - powf(-2.0f * t + 2.0f, 3.0f) * 0.5f;
    case EASE_BACK: {
        const float c1 = 1.70158f, c3 = c1 + 1.0f;
        float u = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }
    case EASE_ELASTIC: {
        const float c4 = TAU / 3.0f;
        return powf(2.0f, -10.0f * t) * sinf((t * 10.0f - 0.75f) * c4) + 1.0f;
    }
    case EASE_BOUNCE: {
        const float n1 = 7.5625f, d1 = 2.75f;
        float x = t;
        if (x < 1.0f / d1) return n1 * x * x;
        if (x < 2.0f / d1) { x -= 1.5f / d1; return n1 * x * x + 0.75f; }
        if (x < 2.5f / d1) { x -= 2.25f / d1; return n1 * x * x + 0.9375f; }
        x -= 2.625f / d1;
        return n1 * x * x + 0.984375f;
    }
    default: return t;
    }
}

/* Animation on twos, threes, or any hold: cartoons do not move every frame. Quantising the clock is
   the whole difference between "3D render" and "hand-animated", and it belongs in the engine because
   every clip, rig and effect must agree on the same pose. */
float hold_time(float t, float fps, int hold)
{
    if (hold <= 1) return t;
    float frame = t * fps;
    float q = floorf(frame / (float)hold) * (float)hold;
    return q / fps;
}

/* Squash and stretch, volume preserving: stretch along the motion axis, narrow across it by 1/sqrt.
   Volume is sx*sx*sy, so the invariant is exact rather than eyeballed. */


Squash squash_stretch(float speed, float k)
{
    float sy = 1.0f + k * fabsf(speed);
    if (sy < 0.05f) sy = 0.05f;
    Squash s;
    s.sy = sy;
    s.sx = 1.0f / sqrtf(sy);        /* sx*sx*sy == 1 */
    return s;
}

/* Follow-through: a damped spring is what makes hair, ears, tails and cloth trails arrive late.
   Overdamped reads dead, critically damped reads mechanical, so this is deliberately underdamped. */


void spring_step(Spring *s, float dt)
{
    float a = -s->stiff * (s->x - s->target) - s->damp * s->v;
    s->v += a * dt;
    s->x += s->v * dt;
}

/* two-bone IK in the plane: the limb reaches the target when it can, and points at it when it cannot
   (a cartoon limb that stretches to infinity when the target runs away is a bug, not a style). */


V2f ik2(V2f root, V2f target, float l1, float l2, int bend, V2f *elbow_out)
{
    float dx = target.x - root.x, dy = target.y - root.y;
    float d = sqrtf(dx * dx + dy * dy);
    float dmax = l1 + l2, dmin = fabsf(l1 - l2);
    if (d < 1e-6f) d = 1e-6f;
    float dcl = d < dmin ? dmin : (d > dmax ? dmax : d);
    /* law of cosines for the shoulder angle */
    float cosA = (l1 * l1 + dcl * dcl - l2 * l2) / (2.0f * l1 * dcl);
    cosA = clampf(cosA, -1.0f, 1.0f);
    float ang = atan2f(dy, dx) + (float)bend * acosf(cosA);
    V2f elbow = {root.x + l1 * cosf(ang), root.y + l1 * sinf(ang)};
    if (elbow_out) *elbow_out = elbow;
    /* the end effector is placed along the (possibly clamped) direction */
    float ux = dx / d, uy = dy / d;
    V2f end = {root.x + ux * dcl, root.y + uy * dcl};
    return end;
}

/* Line boil: hand-inked drawings wobble because no two are traced identically. Deterministic per
   (frame, seed) so a re-render reproduces the film exactly. */
uint32_t hash_u32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

V3 boil_offset(uint32_t frame, uint32_t seed, float amp)
{
    uint32_t a = hash_u32(frame * 1973u + seed), b = hash_u32(a), c = hash_u32(b);
    float fx = (float)(a & 0xffff) / 65535.0f * 2.0f - 1.0f;
    float fy = (float)(b & 0xffff) / 65535.0f * 2.0f - 1.0f;
    float fr = (float)(c & 0xffff) / 65535.0f * 2.0f - 1.0f;
    return v3(fx * amp, fy * amp, fr * amp * 0.15f);
}

