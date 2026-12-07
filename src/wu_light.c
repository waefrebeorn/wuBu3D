/* wu_light — see wu_light.h. */
#include "wu_light.h"
#define LIGHT_AMBIENT_FLOOR 0.09f /* per-channel ambient floor (see rig_lit_value) */
#include "wu_frame.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    V3 pos;
    float inten;
    V3 col;
} Light;

struct WuRig {
    int cap, n;
    Light *l;
};

WuRig *rig_new(int cap)
{
    if (cap < 1) return NULL;
    WuRig *r = calloc(1, sizeof(*r));
    if (!r) return NULL;
    r->l = calloc((size_t)cap, sizeof(Light));
    if (!r->l) { free(r); return NULL; }
    r->cap = cap;
    return r;
}

void rig_free(WuRig *r)
{
    if (!r) return;
    free(r->l);
    free(r);
}

int rig_add(WuRig *r, V3 pos, float intensity, V3 colour)
{
    if (!r || r->n >= r->cap) return -1;
    if (!(intensity > 0.0f)) return -1;
    r->l[r->n].pos = pos;
    r->l[r->n].inten = intensity;
    r->l[r->n].col = colour;
    return r->n++;
}

int rig_count(const WuRig *r) { return r ? r->n : 0; }

int rig_apply(const WuRig *r, Frame *f)
{
    if (!r || !f) return 0;
    int n = r->n < RIG_MAX ? r->n : RIG_MAX;
    for (int i = 0; i < RIG_MAX; ++i) {
        if (i < n) {
            f->lights[i] = r->l[i].pos;
            f->lint[i] = r->l[i].inten;
            f->lcol[i] = r->l[i].col;
        } else {
            /* clear the rest: a frame reused between shots would otherwise keep the previous shot's rig, and a light
               nobody set is exactly how the first hand-written rig came out black */
            f->lint[i] = 0.0f;
            f->lcol[i] = v3(1.0f, 1.0f, 1.0f);
        }
    }
    return n;
}

/* the shader's model, once, so that "what does this rig light to" does not need a frame */
float rig_lit_value(const WuRig *r, V3 at, V3 nrm)
{
    if (!r) return 0.0f;
    /* THE AMBIENT WAS 0.22 PER CHANNEL, AND IT IS WHAT CLIPPED THE HEAD. Probed at (160,540) on the left side face:
       albedo 228,186,156 with geometric normal -0.94,0.00,0.34 arrived at rgb 255,239,183 - red pinned, the rest carried to
       cream, which is the white band down the side of every skull in the film. The arithmetic: the key's direction
       (-0.62,0.66,0.72) dots that normal at 0.828, so the face takes 0.828 of the key, and 0.22 of ambient on top of it is
       1.05 of irradiance against an albedo whose red channel is already 0.89. A floor light is a CONSTANT, and a constant
       added to a face that is already near full is a clip waiting for the one orientation that adds up. 0.09 keeps a
       dark side dark and leaves the key responsible for the value. */
    float sr = LIGHT_AMBIENT_FLOOR, sg = LIGHT_AMBIENT_FLOOR, sb = LIGHT_AMBIENT_FLOOR;
    for (int i = 0; i < r->n; ++i) {
        V3 d = vsub(r->l[i].pos, at);
        float d2 = vdot(d, d);
        float dist = sqrtf(d2);
        float ndl = vdot(nrm, d) / (dist + 1e-6f);
        if (ndl <= 0.0f) continue;
        float k = ndl * r->l[i].inten / (1.0f + d2);
        sr += k * r->l[i].col.x;
        sg += k * r->l[i].col.y;
        sb += k * r->l[i].col.z;
    }
    return (sr + sg + sb) * (1.0f / 3.0f);     /* the mean channel: what a grey surface reads */
}

void rig_three_point(WuRig *r, V3 subject, float dist, float strength,
                     V3 key_col, V3 fill_col, V3 rim_col)
{
    if (!r || !(dist > 0.0f)) return;
    r->n = 0;                                  /* a preset replaces the rig; adding to it would double every light */
    /* unit directions in camera space: key up-left-front, fill right-low-front, rim behind-above */
    const V3 kd = vnorm(v3(-0.62f, 0.66f, 0.72f));
    const V3 fd = vnorm(v3(0.85f, 0.22f, 0.48f));
    const V3 rd = vnorm(v3(0.15f, 0.55f, -0.92f));
    /* pre-multiply the (1 + d²) falloff, so `strength` means the same thing at 2 m and at 20 m */
    float scale = 1.0f + dist * dist;
    /* and divide by the cosine at the subject, so a light that grazes the subject is not silently dimmer than one
       that faces it — `strength` is the value on a surface FACING the key */
    float kcos = vdot(kd, v3(0.0f, 0.0f, 1.0f)) > 0.2f ? vdot(kd, v3(0.0f, 0.0f, 1.0f)) : 0.2f;
    rig_add(r, vadd(subject, vmul(kd, dist)), strength * scale / kcos, key_col);
    rig_add(r, vadd(subject, vmul(fd, dist)), strength * scale / 3.0f / kcos, fill_col);
    /* rim at 0.6× the key, not 1.5×. A 1.5× rim is a PORTRAIT setting: it is placed above and behind the subject, so
       it also happens to be above every horizontal surface, and a floor lit by a 1.5× light 14 m away came out near
       white in the first render. The rim's job is to separate the subject from the background, and it does that at less
       than key strength. */
    rig_add(r, vadd(subject, vmul(rd, dist)), strength * scale * 0.6f / kcos, rim_col);
}
