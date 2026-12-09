/* wu_anim — module of the wu3d engine (ranges [(455, 558)] of the former single TU). */
#ifndef WU_WU_ANIM_H
#define WU_WU_ANIM_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"


#define MAX_KEYS 16
#define MAX_CH 4
#define MAX_EVENTS 8 /* clip_events output capacity: signature and fill bound */
typedef struct {
    const char *channel;        /* "y", "rot_y", "x", "scale" */
    int nkeys;
    int ease;                   /* wu_cartoon EaseKind per segment: 0 = linear (default).
                                   Easing is chosen per segment for a reason (gravity ease-in,
                                   muscle ease-out, camera ease-in-out; a planted foot must
                                   stay LINEAR through stance so it tracks the ground). */
    float t[MAX_KEYS];
    float v[MAX_KEYS];
} Channel;
typedef struct {
    const char *name;
    float length;
    int loop;
    int nch;
    Channel ch[MAX_CH];
    int nev;
    float ev_t[8];
    char ev_name[8][24];
} Clip;
typedef struct {
    const Clip *clip, *prev;
    float time, prev_time;
    float blend_left, blend_total;
    float add_weight;
    const Clip *additive;
} Animator;

float clip_sample_ch(const Channel *, float);
float clip_channel(const Clip *, const char *, float);
int clip_events(const Clip *, float , float , const char *out[MAX_EVENTS]);
void anim_init(Animator *, const Clip *);
void anim_play(Animator *, const Clip *, float);
float anim_tick(Animator *, const char *, float);

#endif /* WU_WU_ANIM_H */
