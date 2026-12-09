/* wu_anim implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_anim.h"
#include "wu_cartoon.h"   /* ease(): per-segment slow-in/out, the channel's own choice */
#include <stdio.h>
#include <string.h>


/* ---------------------------------------------------------------- animation */






float clip_sample_ch(const Channel *ch, float t)
{
    if (ch->nkeys == 0) return 0.0f;
    if (t <= ch->t[0]) return ch->v[0];
    if (t >= ch->t[ch->nkeys - 1]) return ch->v[ch->nkeys - 1];
    for (int i = 0; i < ch->nkeys - 1; ++i) {
        if (t >= ch->t[i] && t <= ch->t[i + 1]) {
            float u = (t - ch->t[i]) / (ch->t[i + 1] - ch->t[i] + 1e-9f);
            /* Per-segment easing (wu_cartoon): the channel names its kind, 0 is linear.
               This was a plain lerp for the engine's whole life, which is the single most
               common reason keyframed motion reads stiff: no slow-in, no slow-out. */
            return ch->v[i] + (ch->v[i + 1] - ch->v[i]) * ease(u, ch->ease);
        }
    }
    return ch->v[ch->nkeys - 1];
}

float clip_channel(const Clip *c, const char *name, float time)
{
    float t = time;
    if (c->loop && c->length > 0.0f) t = fmodf(time, c->length);
    for (int i = 0; i < c->nch; ++i)
        if (strcmp(c->ch[i].channel, name) == 0) return clip_sample_ch(&c->ch[i], t);
    return 0.0f;
}

/* events by ABSOLUTE time: a looping clip fires each marker once per pass with no bookkeeping */
int clip_events(const Clip *c, float t0, float t1, const char *out[MAX_EVENTS])
{
    int n = 0;
    if (c->length <= 0.0f || t1 <= t0) return 0;
    int k0 = (int)floorf(t0 / c->length), k1 = (int)floorf(t1 / c->length);
    for (int e = 0; e < c->nev; ++e)
        for (int k = k0; k <= k1; ++k) {
            float at = (float)k * c->length + c->ev_t[e];
            if (at > t0 && at <= t1 && n < MAX_EVENTS) out[n++] = c->ev_name[e];
        }
    return n;
}



void anim_init(Animator *a, const Clip *clip)
{
    memset(a, 0, sizeof(*a));
    a->clip = clip;
}

void anim_play(Animator *a, const Clip *clip, float fade)
{
    if (clip == a->clip) return;
    a->prev = a->clip;
    a->prev_time = a->time;
    a->clip = clip;
    a->time = 0.0f;
    a->blend_left = a->blend_total = fade > 0.0f ? fade : 0.0f;
}

/* returns the blended value of one channel, so the caller applies it to whatever it drives */
float anim_tick(Animator *a, const char *channel, float dt)
{
    if (!a->clip) return 0.0f;
    a->time += dt;
    float v = clip_channel(a->clip, channel, a->time);
    if (a->prev && a->blend_left > 0.0f && a->blend_total > 0.0f) {
        a->blend_left -= dt;
        if (a->blend_left < 0.0f) a->blend_left = 0.0f;
        a->prev_time += dt;
        float w = a->blend_left / a->blend_total;
        v = v * (1.0f - w) + clip_channel(a->prev, channel, a->prev_time) * w;
    } else if (a->blend_left <= 0.0f) {
        a->prev = NULL;
    }
    if (a->additive && a->add_weight > 0.0f)
        v += clip_channel(a->additive, channel, a->time) * a->add_weight;
    return v;
}

