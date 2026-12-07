/* film_dog — see film_dog.h. */
#include "film_dog.h"
#include "../src/wu_render.h"   /* draw_mesh_deferred */

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Dog build constants, named once (values unchanged): the paw inset from the leg ends,
   the nose/eye dark, the shared hip-pivot height, and the leg count. */
#define DOG_PAW_INSET  0.022f /* paw centre inset from each leg end */
#define DOG_DARK_R     38     /* nose + eyes */
#define DOG_DARK_G     32
#define DOG_DARK_B     34
#define DOG_PIVOT_Y    0.38f  /* hip pivot height (all four legs) */
#define DOG_LEGS       4

static uint8_t stepv(uint8_t c, int pct)
{
    int v = (int)c * pct / 100;
    return (uint8_t)(v > 255 ? 255 : v);
}

Dog *dog_new(const uint8_t coat[3])
{
    Dog *d = (Dog *)calloc(1, sizeof(Dog));
    if (!d) return NULL;
    uint8_t coat92[3] = { stepv(coat[0], 92), stepv(coat[1], 92), stepv(coat[2], 92) };
    uint8_t coat72[3] = { stepv(coat[0], 72), stepv(coat[1], 72), stepv(coat[2], 72) };
    uint8_t light[3]  = { stepv(coat[0], 112), stepv(coat[1], 112), stepv(coat[2], 112) };
    mesh_init(&d->body);
    mesh_init(&d->head);
    mesh_init(&d->leg);
    mesh_init(&d->tail);
    /* BODY: one compact torso mass, a paler chest front, a neck stub the head pivots over. */
    mk_rbox(&d->body, v3(0, 0.40f, 0), v3(DOG_BODY_HALF_W, DOG_BODY_HALF_H, DOG_BODY_HALF_L),
            0.035f, 8, coat[0], coat[1], coat[2]);
    mk_rbox(&d->body, v3(0, 0.365f, 0.195f), v3(0.085f, 0.090f, 0.060f),
            0.025f, 6, light[0], light[1], light[2]);
    mk_rbox(&d->body, v3(0, 0.445f, 0.215f), v3(0.070f, 0.070f, 0.050f),
            0.022f, 6, coat[0], coat[1], coat[2]);
    /* HEAD about the neck pivot: skull, lighter snout, dark nose and eyes, floppy ears at the sides,
       and the tongue under the snout — visible when the head pitches down to lick, tucked otherwise. */
    mk_rbox(&d->head, v3(0, 0.045f, 0.085f), v3(0.085f, 0.080f, 0.090f),
            0.028f, 8, coat[0], coat[1], coat[2]);
    mk_rbox(&d->head, v3(0, -0.005f, 0.185f), v3(0.052f, 0.046f, 0.058f),
            0.018f, 6, light[0], light[1], light[2]);
    mk_rbox(&d->head, v3(0, 0.012f, 0.248f), v3(0.024f, 0.017f, 0.014f),
            0.006f, 4, DOG_DARK_R, DOG_DARK_G, DOG_DARK_B);
    for (int s = -1; s <= 1; s += 2) {
        mk_rbox(&d->head, v3((float)s * 0.040f, 0.055f, 0.172f), v3(0.012f, 0.016f, 0.008f),
                0.003f, 3, DOG_DARK_R, DOG_DARK_G, DOG_DARK_B);
        mk_rbox(&d->head, v3((float)s * 0.092f, 0.0f, 0.055f), v3(0.020f, 0.080f, 0.050f),
                0.008f, 5, coat72[0], coat72[1], coat72[2]);
    }
    mk_rbox(&d->head, v3(0, -0.052f, 0.215f), v3(0.021f, 0.0075f, 0.034f),
            0.003f, 3, 214, 110, 118);
    /* LEG about its pivot: peg leg, paler paw at the ground end. Paw underside is exactly DOG_LEG_LEN
       below the pivot, which is what dog_paw_y measures. */
    mk_rbox(&d->leg, v3(0, -(DOG_LEG_LEN * 0.5f) + DOG_PAW_INSET, 0), v3(0.033f, (DOG_LEG_LEN - 2.0f * DOG_PAW_INSET) * 0.5f, 0.037f),
            0.010f, 5, coat92[0], coat92[1], coat92[2]);
    mk_rbox(&d->leg, v3(0, -DOG_LEG_LEN + DOG_PAW_INSET, 0.018f), v3(0.035f, 0.022f, 0.052f),
            0.008f, 4, light[0], light[1], light[2]);
    /* TAIL about its rear pivot, authored hanging -Y; the draw rotates it up. */
    mk_rbox(&d->tail, v3(0, -0.065f, 0), v3(0.023f, 0.065f, 0.023f),
            0.009f, 5, coat92[0], coat92[1], coat92[2]);
    mk_rbox(&d->tail, v3(0, -0.138f, 0), v3(0.020f, 0.020f, 0.020f),
            0.007f, 4, light[0], light[1], light[2]);
    return d;
}

void dog_free(Dog *d)
{
    if (!d) return;
    mesh_free(&d->body);
    mesh_free(&d->head);
    mesh_free(&d->leg);
    mesh_free(&d->tail);
    free(d);
}

/* leg pivots: 0 LF, 1 RF, 2 LH, 3 RH (x = -0.072 is the dog's left, as the cast's -x is its left) */
static const V3 LEG_PIVOT[DOG_LEGS] = {
    { -0.072f, DOG_PIVOT_Y,  0.165f }, { 0.072f, DOG_PIVOT_Y,  0.165f },
    { -0.075f, DOG_PIVOT_Y, -0.175f }, { 0.075f, DOG_PIVOT_Y, -0.175f },
};

static float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

static float leg_swing(const DogPose *p, int leg)
{
    float walk_amp = 0.45f * p->speed * (1.0f - clamp01(p->carry)) * (1.0f - clamp01(p->lying));
    float trot = (leg == 0 || leg == 3) ? 0.0f : 3.14159265f;   /* diagonal pairs */
    float walk = walk_amp * sinf(p->phase + trot);
    float dangle = clamp01(p->carry) * 0.14f * sinf(p->phase * 0.7f + (float)leg * 1.7f);
    float fold = clamp01(p->lying) * -1.30f;                    /* paws forward flat: the sphinx lie */
    return walk + dangle + fold;
}

static M4 body_matrix(V3 pos, float yaw_degrees, const DogPose *p)
{
    float bob = p->speed > 0.001f ? 0.010f * sinf(2.0f * p->phase) * (1.0f - clamp01(p->lying)) : 0.0f;
    M4 b = m4_mul(m4_trs(pos, yaw_degrees * 0.017453292f, 1.0f),
                  m4_trs(v3(0, bob - 0.20f * clamp01(p->lying), 0), 0.0f, 1.0f));
    if (p->carry > 0.001f) b = m4_mul(b, m4_rotx(-0.10f * clamp01(p->carry)));
    return b;
}

static M4 leg_matrix(M4 bodyM, const DogPose *p, int leg)
{
    return m4_mul(bodyM, m4_mul(m4_trs(LEG_PIVOT[leg], 0.0f, 1.0f), m4_rotx(leg_swing(p, leg))));
}

float dog_paw_y(const DogPose *p, int leg)
{
    M4 lm = leg_matrix(body_matrix(v3(0, 0, 0), 0.0f, p), p, leg);
    return m4_point(lm, v3(0, -DOG_LEG_LEN, 0.018f)).y;
}

void dog_draw(Frame *fr, Cam *cam, const Dog *d, V3 pos, float yaw_degrees, const DogPose *pose)
{
    M4 bodyM = body_matrix(pos, yaw_degrees, pose);
    /* the chest breathes about the ground origin; only the torso mesh takes the scale */
    M4 chestM = bodyM;
    if (pose->breathe > 0.001f) {
        float br = 1.0f + 0.02f * pose->breathe * (0.5f + 0.5f * sinf(pose->phase * 0.8f));
        M4 sc = m4_identity();
        sc.m[5] = br;
        chestM = m4_mul(bodyM, sc);
    }
    draw_mesh_deferred(fr, cam, (Mesh *)&d->body, chestM, 0);
    /* head on its neck pivot, dropped toward the paws when lying */
    V3 neck = v3(0, DOG_NECK_Y - 0.13f * clamp01(pose->lying), DOG_NECK_Z + 0.035f * clamp01(pose->lying));
    M4 headM = m4_mul(bodyM, m4_mul(m4_trs(neck, 0.0f, 1.0f),
                       m4_mul(m4_trs(v3(0, 0, 0), pose->head_yaw, 1.0f), m4_rotx(pose->head_pitch))));
    draw_mesh_deferred(fr, cam, (Mesh *)&d->head, headM, 0);
    for (int leg = 0; leg < DOG_LEGS; ++leg)
        draw_mesh_deferred(fr, cam, (Mesh *)&d->leg, leg_matrix(bodyM, pose, leg), 0);
    /* tail up at rest, drooping flat when lying, wagging inside the caller's envelope */
    float wag_sway = pose->wag * sinf(pose->phase * 9.0f) * 0.65f;
    float lift = 2.30f - 0.95f * clamp01(pose->lying);
    M4 tailM = m4_mul(bodyM, m4_mul(m4_trs(v3(0, 0.470f, -0.235f), 0.0f, 1.0f),
                       m4_mul(m4_trs(v3(0, 0, 0), wag_sway, 1.0f), m4_rotx(lift))));
    draw_mesh_deferred(fr, cam, (Mesh *)&d->tail, tailM, 0);
}
