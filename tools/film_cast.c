/* film_cast.c — see film_cast.h. */
#include "film_cast.h"

#include "../src/wu_mesh.h"
#include "../src/wu_skin.h"
#include "../src/wu_ik.h"   /* ik2: the ankle is placed, the knee is solved */
#include "../src/wu_render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct FilmCast {
    Mesh      body;        /* rest mesh, 36 quads */
    Mesh      posed;       /* same topology, vertices moved by skinning */
    Skeleton  sk;
    V3        rest[WU_RIG_JOINTS];
    V3        posed_j[WU_RIG_JOINTS];
    float     rot[WU_RIG_JOINTS];      /* per-joint yaw about y, radians (forward/back swing) */
    float     pit[WU_RIG_JOINTS];      /* per-joint pitch about x, radians (raise/lower) */
    float    *W;                       /* n_slots * bones */
    float    *mats;                    /* 16 * bones */
    float    *pos;                     /* 3 * n_slots */
    int       slots;
    V3        origin;
    float     scale;
    int       leg[2][3];   /* hip, knee, ankle — found by name, -1 when the rig has no such joint */
    int       arm[2][3];   /* upper arm, lower arm, hand — the swing needs all three (see cast_arm_joints) */
};

void cast_look_default(CastLook *l)
{
    if (!l) return;
    /* Ryan: orange curly hair, pale skin, white tee. The reference's identity is entirely hair + shirt colour. */
    static const unsigned char shirt[3] = { 232, 232, 228 };
    /* Denim, not grass green. 62/120/66 sat almost exactly on the woodland's grass albedo, so at night the trousers read as a
       bright green block against warm sand and at day as a hole in the ground. A colour that is close to a SET colour has to
       change when the set does; the character is the one thing that should look the same in every set. */
    static const unsigned char pants[3] = { 46, 56, 82 };
    static const unsigned char hair[3]  = { 226, 108, 30 };
    static const unsigned char skin[3]  = { 228, 186, 156 };
    memcpy(l->shirt, shirt, 3); memcpy(l->pants, pants, 3);
    memcpy(l->hair, hair, 3);   memcpy(l->skin, skin, 3);
    l->hair_style = 1;
    l->pattern = 0;
    l->face = 1;
}

/* Curly hair as a deterministic cluster of small boxes around the crown: a single box reads as a helmet, and the
   reference's silhouette is a lumpy mass. Offsets come from an index, not a random seed, so two builds are identical. */
static void build_hair(Mesh *m, V3 o, float u, const unsigned char hair[3])
{
    static const float off[12][3] = {
        {  0.00f, 0.20f,  0.00f }, { -0.10f, 0.19f,  0.04f }, {  0.10f, 0.19f,  0.04f },
        { -0.10f, 0.19f, -0.04f }, {  0.10f, 0.19f, -0.04f }, {  0.00f, 0.19f, -0.10f },
        { -0.14f, 0.13f,  0.00f }, {  0.14f, 0.13f,  0.00f }, {  0.00f, 0.13f,  0.14f },
        { -0.07f, 0.26f,  0.02f }, {  0.07f, 0.26f,  0.02f }, {  0.00f, 0.24f, -0.07f },
    };
    for (int i = 0; i < 12; ++i) {
        float k = (i % 3 == 0) ? 1.0f : (i % 3 == 1 ? 0.85f : 0.7f);
        V3 c = v3(o.x + off[i][0] * u, o.y + 1.52f * u + off[i][1] * u, o.z + off[i][2] * u);
        V3 h = v3(0.075f * u * k, 0.075f * u * k, 0.075f * u * k);
        mk_box(m, c, h, hair[0], hair[1], hair[2]);
    }
}

/* Eyes and mouth as small dark blocks on the head's front face. A painted decal would be a texture; at these sizes a
   pair of 2 cm blocks reads the same and costs four quads. `with_mouth` is 0 when the animator draws a mouth that
   opens: a static block under a talking mouth reads as a second, smaller mouth. */
static void build_face(Mesh *m, V3 o, float u, int with_mouth, const uint8_t *skin)
{
    const unsigned char ink[3] = { 32, 28, 30 };
    /* Cartoon faces are read at phone size, where a 2.6 cm eye is four pixels. The animated pair gets the
       larger set plus brows, because a face with no brows cannot register scepticism — which is most of the
       performance in a two-hander. */
    float ew = (with_mouth ? 0.026f : 0.033f) * u;
    float eh = (with_mouth ? 0.020f : 0.024f) * u;
    /* Whites, then a smaller pupil sitting proud of them. The first model had two black slots for eyes and a viewer's
       note was "models are bad"; a sclera plus an off-centre pupil costs two boxes a side and gives the face a gaze. */
    const unsigned char white_ink[3] = { 232, 230, 224 };
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        float ex = o.x + (float)s2 * 0.078f * u;
        mk_box(m, v3(ex, o.y + 1.57f * u, o.z + 0.172f * u), v3(ew * 0.72f, eh * 0.62f, 0.010f * u),
               white_ink[0], white_ink[1], white_ink[2]);
        mk_box(m, v3(ex + (float)s2 * 0.004f * u, o.y + 1.567f * u, o.z + 0.180f * u),
               v3(ew * 0.40f, eh * 0.46f, 0.009f * u), ink[0], ink[1], ink[2]);
    }
    /* nose: a small wedge, which is what stops a face reading as a mask */
    mk_box(m, v3(o.x, o.y + 1.512f * u, o.z + 0.180f * u), v3(0.022f * u, 0.018f * u, 0.016f * u),
           (uint8_t)(skin[0] * 82 / 100), (uint8_t)(skin[1] * 78 / 100), (uint8_t)(skin[2] * 76 / 100));
    if (!with_mouth) {
        mk_box(m, v3(o.x - 0.078f * u, o.y + 1.632f * u, o.z + 0.175f * u), v3(0.042f * u, 0.009f * u, 0.011f * u),
               ink[0], ink[1], ink[2]);
        mk_box(m, v3(o.x + 0.078f * u, o.y + 1.632f * u, o.z + 0.175f * u), v3(0.042f * u, 0.009f * u, 0.011f * u),
               ink[0], ink[1], ink[2]);
    }
    if (with_mouth)
        mk_box(m, v3(o.x, o.y + 1.45f * u, o.z + 0.175f * u), v3(0.045f * u, 0.012f * u, 0.012f * u),
               ink[0], ink[1], ink[2]);
}

static void build_body(Mesh *m, V3 o, float s, const CastLook *look)
{
    mesh_init(m);
    const float u = s;                       /* one unit = scale metres */
    /* legs, torso, arms, head: proportions measured off the reference shorts (head ~1/5 of height, limbs half torso) */
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        float lx = o.x + (float)s2 * 0.18f * u;
        mk_box(m, v3(lx, o.y + 0.44f * u, o.z), v3(0.135f * u, 0.30f * u, 0.135f * u),
               look->pants[0], look->pants[1], look->pants[2]);
        /* shin, 12% darker than the thigh: without the break the leg is one column and the walk has nothing to bend */
        mk_box(m, v3(lx, o.y + 0.19f * u, o.z), v3(0.118f * u, 0.22f * u, 0.120f * u),
               (uint8_t)(look->pants[0] * 88 / 100), (uint8_t)(look->pants[1] * 88 / 100),
               (uint8_t)(look->pants[2] * 88 / 100));
        /* shoe: a dark box with a toe that overhangs, so the foot has a front */
        mk_box(m, v3(lx, o.y + 0.055f * u, o.z + 0.045f * u), v3(0.128f * u, 0.11f * u, 0.205f * u),
               (uint8_t)(look->pants[0] * 42 / 100), (uint8_t)(look->pants[1] * 42 / 100),
               (uint8_t)(look->pants[2] * 44 / 100));
    }
    /* Teal shirt, not the sign's own red: the first render put a red torso in front of a red board and the character
       disappeared into it. Identity in these films is clothing colour against the set, and the set's hero colour is red. */
    /* Narrower torso with a REAL gap at the shoulder. At half-width 0.31 with arms at 0.44 the gap was 2 cm — under a pixel at
       these framings, so the arms merged into the torso and the character read as a fridge with legs. The arms also carry a
       distinctly darker shade: 93% was invisible at 540x960 and put the slab back, so it is 78% with a 4 cm gap. */
    mk_box(m, v3(o.x, o.y + 1.07f * u, o.z), v3(0.24f * u, 0.32f * u, 0.15f * u),
           look->shirt[0], look->shirt[1], look->shirt[2]);
    /* collar and belt: two bands that give the torso a top and a bottom. A single box has neither. */
    mk_box(m, v3(o.x, o.y + 1.372f * u, o.z + 0.004f * u), v3(0.168f * u, 0.030f * u, 0.152f * u),
           (uint8_t)(look->shirt[0] * 74 / 100), (uint8_t)(look->shirt[1] * 74 / 100),
           (uint8_t)(look->shirt[2] * 74 / 100));
    mk_box(m, v3(o.x, o.y + 0.772f * u, o.z + 0.004f * u), v3(0.243f * u, 0.040f * u, 0.152f * u),
           (uint8_t)(look->pants[0] * 55 / 100), (uint8_t)(look->pants[1] * 55 / 100),
           (uint8_t)(look->pants[2] * 58 / 100));
    if (look->pattern) {
        /* Fabric, as geometry. Four stripes of a darker shade per axis, 2 mm proud of the cloth so they win the depth
           test without a texture pipeline and without z-fighting. Plaid is both axes; the check adds a light dot at
           each crossing, which is what makes a shirt read as woven rather than painted. */
        const int p = look->pattern;
        unsigned char dr = (unsigned char)(look->shirt[0] * 62 / 100);
        unsigned char dg = (unsigned char)(look->shirt[1] * 62 / 100);
        unsigned char db = (unsigned char)(look->shirt[2] * 66 / 100);
        float tw = 0.24f * u, th = 0.32f * u, tz = 0.076f * u;   /* torso half-width, half-height, half-depth */
        float top = o.y + 1.07f * u;
        if (p == 1 || p == 3) {
            for (int i2 = 0; i2 < 4; ++i2) {
                float off = (-0.18f + i2 * 0.12f) * u;
                mk_box(m, v3(o.x + off, top, o.z + tz + 0.002f * u), v3(0.022f * u, 2 * th, 0.004f * u), dr, dg, db);
                mk_box(m, v3(o.x + tz + 0.002f * u, top, o.z + off), v3(0.004f * u, 2 * th, 0.022f * u), dr, dg, db);
            }
        }
        if (p == 2 || p == 3) {
            for (int i2 = 0; i2 < 4; ++i2) {
                float off = (-0.22f + i2 * 0.15f) * u;
                mk_box(m, v3(o.x, top + off, o.z + tz + 0.002f * u), v3(2 * tw, 0.020f * u, 0.004f * u), dr, dg, db);
            }
        }
        if (p == 4) {
            for (int ry = 0; ry < 3; ++ry)
                for (int rx = 0; rx < 3; ++rx) {
                    float px = o.x + (-0.15f + rx * 0.15f) * u, py = top + (-0.20f + ry * 0.20f) * u;
                    mk_box(m, v3(px, py, o.z + tz + 0.002f * u), v3(0.030f * u, 0.030f * u, 0.004f * u),
                           (unsigned char)(look->shirt[0] * 88 / 100 + 28),
                           (unsigned char)(look->shirt[1] * 88 / 100 + 28),
                           (unsigned char)(look->shirt[2] * 88 / 100 + 28));
                }
        }
        /* trousers get the same treatment, at half the density: a bare leg is a leg, a pinstripe is a person */
        if (p == 1 || p == 3) {
            for (int s2 = -1; s2 <= 1; s2 += 2) {
                float lx = o.x + (float)s2 * 0.18f * u;
                for (int i2 = 0; i2 < 2; ++i2) {
                    float off = (-0.045f + i2 * 0.09f) * u;
                    mk_box(m, v3(lx + off, o.y + 0.44f * u, o.z + 0.070f * u),
                           v3(0.018f * u, 0.30f * u, 0.004f * u),
                           (unsigned char)(look->pants[0] * 64 / 100),
                           (unsigned char)(look->pants[1] * 64 / 100),
                           (unsigned char)(look->pants[2] * 68 / 100));
                }
            }
        }
    }
    {
        int ar = (int)look->shirt[0] * 78 / 100, ag = (int)look->shirt[1] * 78 / 100, ab = (int)look->shirt[2] * 78 / 100;
        for (int s2 = -1; s2 <= 1; s2 += 2) {
            float ax = o.x + (float)s2 * 0.385f * u;
            /* upper arm: the slab everyone sees from the side */
            mk_box(m, v3(ax, o.y + 1.04f * u, o.z), v3(0.062f * u, 0.26f * u, 0.080f * u),
                   (uint8_t)ar, (uint8_t)ag, (uint8_t)ab);
            /* shoulder cap, overlapping the slab: a hard 90-degree corner at the top of an arm is the single thing
               that made these characters read as fridges with limbs bolted on */
            mk_box(m, v3(ax - (float)s2 * 0.012f * u, o.y + 1.30f * u, o.z), v3(0.086f * u, 0.060f * u, 0.096f * u),
                   (uint8_t)ar, (uint8_t)ag, (uint8_t)ab);
            /* forearm, a shade darker, and a HAND — the model had no hands at all and every gesture ended in a stub */
            mk_box(m, v3(ax, o.y + 0.80f * u, o.z + 0.012f * u), v3(0.068f * u, 0.20f * u, 0.078f * u),
                   (uint8_t)(ar * 92 / 100), (uint8_t)(ag * 92 / 100), (uint8_t)(ab * 92 / 100));
            mk_box(m, v3(ax, o.y + 0.655f * u, o.z + 0.020f * u), v3(0.082f * u, 0.105f * u, 0.090f * u),
                   look->skin[0], look->skin[1], look->skin[2]);
            /* thumb, on the inside of the wrist */
            mk_box(m, v3(ax - (float)s2 * 0.052f * u, o.y + 0.685f * u, o.z + 0.030f * u),
                   v3(0.026f * u, 0.048f * u, 0.032f * u), look->skin[0], look->skin[1], look->skin[2]);
        }
    }
    /* 1.52, not 1.62: the torso tops out at 1.39 (1.07 + 0.32) and a head centred at 1.62 starts at 1.44, which left a
       5 cm gap. The first render showed a floating head and it is the kind of bug only a picture finds. */
    mk_box(m, v3(o.x, o.y + 1.52f * u, o.z), v3(0.18f * u, 0.18f * u, 0.18f * u),
           look->skin[0], look->skin[1], look->skin[2]);
    if (look->hair_style == 1) build_hair(m, o, u, look->hair);
    else if (look->hair_style == 2)
        /* 1.675 / 0.055, not 1.64 / 0.07: the cap's underside reached 1.57 and covered the top half of the
           eyes, so the robot had no eyes at every framing. */
        mk_box(m, v3(o.x, o.y + 1.675f * u, o.z), v3(0.185f * u, 0.055f * u, 0.185f * u),
               look->hair[0], look->hair[1], look->hair[2]);
    if (look->face) build_face(m, o, u, look->face == 1, look->skin);
}

const char *cast_joint_name(const FilmCast *c, int i)
{
    if (!c || i < 0 || i >= c->sk.n) return NULL;
    return c->sk.name[i];
}

static int joint_named(const FilmCast *c, const char *name)
{
    for (int i = 0; i < c->sk.n && i < WU_RIG_JOINTS; ++i) if (strcmp(c->sk.name[i], name) == 0) return i;
    return -1;
}

FilmCast *cast_new(V3 origin, float scale)
{
    CastLook look;
    cast_look_default(&look);
    return cast_new_look(origin, scale, &look);
}

FilmCast *cast_new_look(V3 origin, float scale, const CastLook *look)
{
    if (!(scale > 0.0f) || !look) return NULL;
    CastLook lk = *look;
    FilmCast *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->origin = origin;
    c->scale = scale;
    build_body(&c->body, origin, scale, &lk);

    int rc = skin_autorig(&c->body, &c->sk);
    if (rc != 0 || c->sk.n < 4) { mesh_free(&c->body); free(c); return NULL; }

    c->slots = c->body.n * 4;
    c->W = calloc((size_t)c->slots * WU_RIG_JOINTS, sizeof(float));
    c->mats = calloc((size_t)16 * WU_RIG_JOINTS, sizeof(float));
    c->pos = calloc((size_t)c->slots * 3, sizeof(float));
    if (!c->W || !c->mats || !c->pos) { cast_free(c); return NULL; }

    for (int i = 0; i < c->sk.n; ++i) { c->rest[i] = c->sk.j[i].pos; c->posed_j[i] = c->sk.j[i].pos; }

    /* The limbs, by the names the autorig gives them. An index written here (9, 10, 11) is a copy of that module's
       internal order: the day the autorig gains a joint, the walk drives somebody's head. */
    for (int s2 = 0; s2 < 2; ++s2)
        for (int k = 0; k < 3; ++k) c->leg[s2][k] = -1;
    for (int s2 = 0; s2 < 2; ++s2) for (int k = 0; k < 3; ++k) c->arm[s2][k] = -1;
    {
        static const char *leg_name[2][3] = {
            { "LUpperLeg", "LLowerLeg", "LFoot" }, { "RUpperLeg", "RLowerLeg", "RFoot" } };
        static const char *arm_name[2][3] = {
            { "LUpperArm", "LLowerArm", "LHand" }, { "RUpperArm", "RLowerArm", "RHand" } };
        for (int s2 = 0; s2 < 2; ++s2) {
            for (int k = 0; k < 3; ++k) c->leg[s2][k] = joint_named(c, leg_name[s2][k]);
            for (int k = 0; k < 3; ++k) c->arm[s2][k] = joint_named(c, arm_name[s2][k]);
        }
        if (getenv("WU_DUMP_JOINTS")) {
            fprintf(stderr, "joints n=%d:", c->sk.n);
            for (int i2 = 0; i2 < c->sk.n; ++i2) fprintf(stderr, " %s", c->sk.name[i2]);
            fprintf(stderr, "\n arm_l=%d arm_r=%d spine=%d head=%d\n",
                    c->arm[0][0], c->arm[1][0], joint_named(c, "Spine"), joint_named(c, "Head"));
        }
    }

    /* vertex positions in a flat array, as the skinning API wants them */
    for (int q = 0; q < c->body.n; ++q)
        for (int k = 0; k < 4; ++k) {
            int slot = q * 4 + k;
            c->pos[slot * 3 + 0] = c->body.q[q].v[k].x;
            c->pos[slot * 3 + 1] = c->body.q[q].v[k].y;
            c->pos[slot * 3 + 2] = c->body.q[q].v[k].z;
        }

    /* one bone per joint: the segment from its parent to itself */
    V3 a[WU_RIG_JOINTS], b[WU_RIG_JOINTS];
    for (int i = 0; i < c->sk.n; ++i) {
        int p = c->sk.j[i].parent;
        a[i] = p >= 0 ? c->rest[p] : c->rest[i];
        b[i] = c->rest[i];
        if (p < 0) b[i] = v3(c->rest[i].x, c->rest[i].y + 0.25f * c->scale, c->rest[i].z);
    }
    skin_weights_by_distance(a, b, c->sk.n, c->pos, c->slots, 2.0f, c->W);
    skin_normalize(c->W, c->slots, c->sk.n);

    /* the posed mesh starts as a copy so its topology and colours are identical to the rest mesh */
    mesh_init(&c->posed);
    for (int q = 0; q < c->body.n; ++q) mesh_push(&c->posed, c->body.q[q]);
    return c;
}

void cast_free(FilmCast *c)
{
    if (!c) return;
    mesh_free(&c->body);
    mesh_free(&c->posed);
    free(c->W); free(c->mats); free(c->pos); free(c);
}

int cast_joints(const FilmCast *c) { return c ? c->sk.n : 0; }

float cast_hand_lift(const FilmCast *c)
{
    if (!c || c->sk.n < 4) return 0.0f;
    /* the lowest leaf joint in rest is a hand or a foot; report how far the pose moved the leftmost-and-topmost one */
    int best = -1;
    for (int i = 0; i < c->sk.n; ++i) {
        if (c->sk.j[i].parent < 0) continue;
        if (best < 0 || c->rest[i].y > c->rest[best].y) best = i;
    }
    if (best < 0) return 0.0f;
    float dy = c->posed_j[best].y - c->rest[best].y;
    return dy < 0 ? -dy : dy;
}

/* Forward kinematics: rotate each joint about its parent, in hierarchy order, carrying its children with it.
   Two axes per joint: yaw about y (a limb swinging forward/back) and pitch about x (a limb raising/lowering).
   One axis was not enough to animate a character that has to point at someone and then talk to the camera. */
static void solve_pose(FilmCast *c)
{
    for (int i = 0; i < c->sk.n; ++i) c->posed_j[i] = c->rest[i];
    for (int i = 0; i < c->sk.n; ++i) {
        int p = c->sk.j[i].parent;
        if (p < 0) continue;
        float ca = cosf(c->rot[i]), sa = sinf(c->rot[i]);
        float cp = cosf(c->pit[i]), sp = sinf(c->pit[i]);
        V3 d = vsub(c->rest[i], c->rest[p]);
        V3 e = v3(d.x, d.y * cp - d.z * sp, d.y * sp + d.z * cp);
        V3 rd = v3(e.x * ca - e.z * sa, e.y, e.x * sa + e.z * ca);
        c->posed_j[i] = vadd(c->posed_j[p], rd);
    }
    /* bone matrices, rest segment -> posed segment */
    for (int i = 0; i < c->sk.n; ++i) {
        int p = c->sk.j[i].parent;
        V3 ra = p >= 0 ? c->rest[p] : c->rest[i];
        V3 rb = c->rest[i];
        V3 pa = p >= 0 ? c->posed_j[p] : c->posed_j[i];
        V3 pb = c->posed_j[i];
        if (p < 0) { rb = v3(rb.x, rb.y + 0.25f * c->scale, rb.z); pb = v3(pb.x, pb.y + 0.25f * c->scale, pb.z); }
        skin_bone_matrix(ra, rb, pa, pb, c->mats + 16 * i);
    }
}

int cast_pose_idle(FilmCast *c, float t)
{
    if (!c) return 0;
    int moved = 0;
    for (int i = 0; i < c->sk.n; ++i) { c->rot[i] = 0.0f; c->pit[i] = 0.0f; }
    /* Arms swing: the joints at arm height, alternating. Names come from the autotrigger where it has them. */
    for (int i = 0; i < c->sk.n; ++i) {
        if (c->sk.j[i].parent < 0) continue;
        if (c->rest[i].y > 0.9f * c->scale && c->rest[i].y < 1.4f * c->scale &&
            fabsf(c->rest[i].x) > 0.3f * c->scale) {
            c->rot[i] = 0.25f * sinf(t * 2.2f + (c->rest[i].x > 0 ? 3.14159f : 0.0f));
            moved++;
        }
    }
    cast_apply_pose(c);
    return moved;
}

/* ---- the rig, opened for choreography -------------------------------------------------------------

   `cast_pose_idle` is one canned pose. A cartoon needs the joints themselves: a character points at
   another, leans back, nods on the stressed word, walks. Those are the caller's decisions, so the rig is
   exposed read/write and the caller owns the pose. Everything else (weights, LBS, the posed mesh) stays
   private here, which is what keeps an unposed body from ever reaching the rasteriser. */

int cast_joint_count(const FilmCast *c) { return c ? c->sk.n : 0; }

int cast_joint_rest(const FilmCast *c, int i, V3 *rest, int *parent)
{
    if (!c || i < 0 || i >= c->sk.n) return 0;
    if (rest) *rest = c->rest[i];
    if (parent) *parent = c->sk.j[i].parent;
    return 1;
}

int cast_joint_now(const FilmCast *c, int i, V3 *pos)
{
    if (!c || i < 0 || i >= c->sk.n) return 0;
    if (pos) *pos = c->posed_j[i];
    return 1;
}

void cast_pose_clear(FilmCast *c)
{
    if (!c) return;
    for (int i = 0; i < c->sk.n; ++i) { c->rot[i] = 0.0f; c->pit[i] = 0.0f; }
}

void cast_joint_rotate(FilmCast *c, int i, float yaw, float pitch)
{
    if (!c || i < 0 || i >= c->sk.n) return;
    c->rot[i] = yaw;
    c->pit[i] = pitch;
}

void cast_apply_pose(FilmCast *c)
{
    if (!c) return;
    solve_pose(c);
    float *out = calloc((size_t)c->slots * 3, sizeof(float));
    if (!out) return;
    skin_lbs(c->pos, c->W, c->slots, c->sk.n, c->mats, out);
    if (getenv("WU_DUMP_POSE")) {
        float mx = 0.0f;
        for (int q = 0; q < c->slots * 3; ++q) { float d = out[q] - c->pos[q]; if (d < 0) d = -d; if (d > mx) mx = d; }
        fprintf(stderr, "  skin delta max=%.4f  slotted=%d joints=%d\n", mx, c->slots, c->sk.n);
    }
    for (int q = 0; q < c->posed.n; ++q)
        for (int k = 0; k < 4; ++k) {
            int slot = q * 4 + k;
            c->posed.q[q].v[k] = v3(out[slot * 3], out[slot * 3 + 1], out[slot * 3 + 2]);
        }
    free(out);
}

/* Place the body in the world. The mesh is authored around the origin, so a character can stand anywhere
   and face anywhere without rebuilding it — two casts in one room is the reason this exists. */
int cast_draw_at(FilmCast *c, Frame *f, Cam *cam, V3 pos, float yaw)
{
    if (!c || !f || !cam) return 0;
    /* m4_trs, not a hand-rolled rotation: its basis is (m[2] = +s, m[8] = -s) and a hand-written
       (m[2] = -s, m[8] = +s) is the INVERSE rotation — the body turned one way and anything placed by the
       same arithmetic turned the other, which is how a mouth ends up inside the head. */
    draw_mesh_deferred(f, cam, &c->posed, m4_trs(pos, yaw, 1.0f), 0);
    return c->posed.n;
}

float cast_scale(const FilmCast *c) { return c ? c->scale : 0.0f; }

int cast_silhouette(FilmCast *c, Cam *cam, int w, int h,
                    int *top, int *bottom, long *pixels, float *frac_h)
{
    if (!c || !cam || w < 2 || h < 2) return 0;
    Frame m;
    if (!frame_alloc(&m, w, h, 1)) return 0;
    frame_clear(&m, 0, 0, 0);

    M4 id = m4_identity();
    draw_mesh_deferred(&m, cam, &c->posed, id, 0);

    /* the far sentinel frame_clear writes: anything nearer is geometry, and the only geometry in this frame is the body */
    long px = 0;
    int hi = -1, lo = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (m.zb[y * w + x] < 1e29f) {
                px++;
                if (lo < 0) lo = y;
                hi = y;
            }
        }
    }
    frame_release(&m);

    if (px == 0) return 0;
    if (top) *top = lo;
    if (bottom) *bottom = hi;
    if (pixels) *pixels = px;
    if (frac_h) *frac_h = (float)(hi - lo + 1) / (float)h;
    return 1;
}

const Mesh *cast_mesh(const FilmCast *c) { return c ? &c->posed : NULL; }

int cast_draw(FilmCast *c, Frame *f, Cam *cam)
{
    if (!c || !f || !cam) return 0;
    M4 id = m4_identity();
    draw_mesh_deferred(f, cam, &c->posed, id, 0);
    return c->posed.n;
}

/* ---- the legs, solved -----------------------------------------------------------------------------

   `ik2` solves a two-bone limb in a plane. A leg in a walk lives in the sagittal plane, and a pitch about x
   PRESERVES x exactly, so the (z, y) plane is not an approximation of the 3D problem: it is the same problem with
   the invariant coordinate factored out. The lengths used are therefore the IN-PLANE lengths, not the 3D ones —
   using the 3D length here would make the chain's projected length too long and the "solved" knee would sit
   slightly off the reachable circle, which is a skate of a few millimetres per step and invisible until it is
   measured.

   Each joint's rotation in solve_pose() is applied to its OWN rest offset, so the pitches written here are
   ABSOLUTE angles of that segment in the plane, not angles relative to the parent. That is why the knee gets the
   shin's angle and the ankle gets it again: the chain is three absolute segment angles, and the third one is what
   puts the end effector on the target. */

static float ang_zy(float dz, float dy) { return atan2f(dz, dy); }   /* angle of (dz, dy) in the plane */
static float wrap_pi(float a)
{
    while (a > PI) a -= TAU;
    while (a < -PI) a += TAU;
    return a;
}

int cast_leg_joints(const FilmCast *c, int side, int *hip, int *knee, int *ankle)
{
    if (!c || side < 0 || side > 1) return 0;
    if (c->leg[side][0] < 0 || c->leg[side][1] < 0 || c->leg[side][2] < 0) return 0;
    if (hip) *hip = c->leg[side][0];
    if (knee) *knee = c->leg[side][1];
    if (ankle) *ankle = c->leg[side][2];
    return 1;
}

int cast_arm_joints(const FilmCast *c, int side, int *upper, int *lower, int *hand)
{
    if (!c || side < 0 || side > 1) return 0;
    if (c->arm[side][0] < 0) return 0;
    if (upper) *upper = c->arm[side][0];
    if (lower) *lower = c->arm[side][1];
    if (hand)  *hand = c->arm[side][2];
    return 1;
}

float cast_leg_ik(FilmCast *c, int side, float target_z, float target_y)
{
    if (!c || side < 0 || side > 1) return -1.0f;
    int hi = c->leg[side][0], ki = c->leg[side][1], fi = c->leg[side][2];
    if (hi < 0 || ki < 0 || fi < 0) return -1.0f;

    V3 H = c->rest[hi], K = c->rest[ki], F = c->rest[fi];
    float l1 = sqrtf((K.y - H.y) * (K.y - H.y) + (K.z - H.z) * (K.z - H.z));
    float l2 = sqrtf((F.y - K.y) * (F.y - K.y) + (F.z - K.z) * (F.z - K.z));
    if (!(l1 > 1e-5f) || !(l2 > 1e-5f)) return -1.0f;

    V2f root = { H.z, H.y }, tgt = { target_z, target_y }, elbow;
    /* The knee leads FORWARD (+z). A knee that folds the other way is a bird's leg, and the sign is the whole
       difference: ik2 puts the elbow on one side of the root->target line or the other, and nothing else changes. */
    V2f end = ik2(root, tgt, l1, l2, -1, &elbow);

    float rest1 = ang_zy(K.z - H.z, K.y - H.y), rest2 = ang_zy(F.z - K.z, F.y - K.y);
    float now1  = ang_zy(elbow.x - root.x, elbow.y - root.y);
    float now2  = ang_zy(end.x - elbow.x, end.y - elbow.y);

    /* WHICH joint turns which segment. solve_pose() rotates the offset from a joint's PARENT to the joint by
       that joint's own rotation, so the thigh (hip -> knee) is oriented by the KNEE's pitch and the shin
       (knee -> ankle) by the ANKLE's. Writing the thigh's angle onto the hip turned the hip about the torso and
       left the thigh on the shin's angle: the ankle landed 26 cm from its target with a "0.00000" residual,
       because the residual is the SOLVER's, not the rig's. The first version of this function had that off by one
       level and the probe caught it by comparing the placed ankle to the target after cast_apply_pose. */
    c->rot[hi] = 0.0f; c->rot[ki] = 0.0f; c->rot[fi] = 0.0f;
    c->pit[hi] = 0.0f;                       /* the hip stays where the torso puts it */
    c->pit[ki] = wrap_pi(now1 - rest1);      /* the thigh */
    c->pit[fi] = wrap_pi(now2 - rest2);      /* the shin */

    float ex = end.x - tgt.x, ey = end.y - tgt.y;
    return sqrtf(ex * ex + ey * ey);
}

/* The authored body, translated. See the header: the film's body is in world space already, so a stride is a
   delta and the shadow pass has to be told the same delta. */
int cast_draw_shift(FilmCast *c, Frame *f, Cam *cam, V3 shift)
{
    if (!c || !f || !cam) return 0;
    draw_mesh_deferred(f, cam, &c->posed, m4_trs(shift, 0.0f, 1.0f), 0);
    return c->posed.n;
}
