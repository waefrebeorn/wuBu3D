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
    l->mood = 0;
    l->face = 1;
}

/* Curly hair as a deterministic cluster of small boxes around the crown: a single box reads as a helmet, and the
   reference's silhouette is a lumpy mass. Offsets come from an index, not a random seed, so two builds are identical. */
static void build_hair(Mesh *m, V3 o, float u, const unsigned char hair[3])
{
    /* Sits ON the head build_body makes: top face at 4 studs + 2 head halves = 1.96, hair mass centred just under it.
       The old hard-coded 1.52 was the head centre of a model that no longer exists, so the hair rendered as an orange
       block THROUGH the middle of the face — the "nose" the close-up showed was a hair cube. */
    const float st = 0.34f * u, hw = 0.352f * u, hh = 0.30f * u;
    const float top = o.y + 4 * st + 2 * hh - 0.01f * u;
    static const float off[12][3] = {
        {  0.00f, -0.02f,  0.00f }, { -0.10f, -0.03f,  0.04f }, {  0.10f, -0.03f,  0.04f },
        { -0.10f, -0.03f, -0.04f }, {  0.10f, -0.03f, -0.04f }, {  0.00f, -0.03f, -0.10f },
        { -0.15f, -0.09f,  0.00f }, {  0.15f, -0.09f,  0.00f }, {  0.00f, -0.09f,  0.15f },
        { -0.07f,  0.04f,  0.02f }, {  0.07f,  0.04f,  0.02f }, {  0.00f,  0.02f, -0.07f },
    };
    for (int i = 0; i < 12; ++i) {
        float k = (i % 3 == 0) ? 1.0f : (i % 3 == 1 ? 0.86f : 0.72f);
        V3 c = v3(o.x + off[i][0] * hw * 1.2f, top + off[i][1] * u, o.z + off[i][2] * hw * 1.2f);
        V3 hb = v3(0.20f * hw * k, 0.075f * hh * k, 0.20f * hw * k);
        mk_box(m, c, hb, hair[0], hair[1], hair[2]);
    }
}

/* Eyes and mouth as small dark blocks on the head's front face. A painted decal would be a texture; at these sizes a
   pair of 2 cm blocks reads the same and costs four quads. `with_mouth` is 0 when the animator draws a mouth that
   opens: a static block under a talking mouth reads as a second, smaller mouth. */
static void build_face(Mesh *m, V3 o, float u, int with_mouth, const uint8_t *skin, int mood)
{
    /* Anchored to the head build_body actually makes: 2 studs wide, 1.8 tall, 1 deep. */
    const float st = 0.34f * u, hw = 0.352f * u, hh = 0.30f * u, hdp = 0.178f * u;
    const float cy = o.y + 4 * st + hh - 0.01f * u;
    const float fz = o.z + hdp;
    const unsigned char ink[3] = { 30, 26, 28 };
    const unsigned char white_ink[3] = { 238, 234, 228 };
    /* MOOD. In the references the whole performance is brows and mouth: a sad brow is up at the inner end, an angry one
       down at the inner end, and the mouth is a three-piece curve rather than a slot. Those two changes are what turn
       a mannequin into a character you can read at phone size. */
    float brow_in  = mood == 1 ? 0.20f : mood == 2 ? -0.16f : mood == 3 ? 0.14f : 0.0f;
    float brow_out = mood == 1 ? -0.06f : mood == 2 ? 0.06f : mood == 3 ? -0.02f : 0.0f;
    float mouth_bend = mood == 1 ? -0.045f : mood == 3 ? -0.030f : mood == 2 ? 0.020f : 0.0f;
    float lid = mood == 1 ? 0.42f : mood == 3 ? 0.30f : mood == 2 ? 0.22f : 0.0f;   /* heavy upper lid */
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        float ex = o.x + (float)s2 * 0.36f * hw;
        float ey = cy + 0.16f * hh;
        mk_box(m, v3(ex, ey, fz + 0.004f * u), v3(0.17f * hw, 0.16f * hh, 0.006f * u),
               white_ink[0], white_ink[1], white_ink[2]);
        mk_box(m, v3(ex + (float)s2 * 0.02f * hw, ey - 0.015f * hh, fz + 0.009f * u),
               v3(0.09f * hw, 0.12f * hh, 0.006f * u), ink[0], ink[1], ink[2]);
        if (lid > 0.0f)
            mk_box(m, v3(ex, ey + 0.16f * hh * (1.0f - lid), fz + 0.012f * u),
                   v3(0.175f * hw, 0.16f * hh * lid, 0.006f * u), skin[0], skin[1], skin[2]);
        /* brow: two boxes per side so the inner and outer ends can sit at different heights */
        float by = ey + 0.30f * hh;
        /* the two halves must OVERLAP — butted together they read as two dashes with a gap, not one angled brow */
        mk_box(m, v3(ex - (float)s2 * 0.055f * hw, by + brow_in * hh, fz + 0.007f * u),
               v3(0.105f * hw, 0.040f * hh, 0.006f * u), ink[0], ink[1], ink[2]);
        mk_box(m, v3(ex + (float)s2 * 0.075f * hw, by + brow_out * hh, fz + 0.006f * u),
               v3(0.085f * hw, 0.040f * hh, 0.006f * u), ink[0], ink[1], ink[2]);
    }
    mk_box(m, v3(o.x, cy - 0.04f * hh, fz + 0.012f * u), v3(0.07f * hw, 0.07f * hh, 0.018f * u),
           (uint8_t)(skin[0] * 84 / 100), (uint8_t)(skin[1] * 80 / 100), (uint8_t)(skin[2] * 78 / 100));
    if (with_mouth) {
        /* three-piece mouth: corners at the centre height, the middle offset by the mood */
        float my = cy - 0.44f * hh;
        /* corners ride HIGHER than the middle by `bend`, and the middle is the tall piece: three boxes that touch
           read as a curve, three that do not read as a row of ticks */
        mk_box(m, v3(o.x - 0.10f * hw, my + mouth_bend + 0.020f * hh, fz + 0.006f * u),
               v3(0.075f * hw, 0.030f * hh, 0.006f * u), ink[0], ink[1], ink[2]);
        mk_box(m, v3(o.x, my - mouth_bend, fz + 0.007f * u),
               v3(0.075f * hw, 0.060f * hh, 0.006f * u), ink[0], ink[1], ink[2]);
        mk_box(m, v3(o.x + 0.10f * hw, my + mouth_bend + 0.020f * hh, fz + 0.006f * u),
               v3(0.075f * hw, 0.030f * hh, 0.006f * u), ink[0], ink[1], ink[2]);
    }
}


/* A torso with a CHECKED CLOTH FRONT. The pack of skins in the references wear plaid, tweed and quilting, and a flat
   tint is the single biggest reason our characters read as toys. This pushes five faces as plain quads and the front as
   a small grid of abutting quads in two shades — abutting, not overlaid, so there is no coplanar pair to fight and no
   1-pixel seam to draw. `mix` is 0 for a plain shirt. */
static void mk_torso(Mesh *m, V3 c, V3 half, const unsigned char *col, int mix)
{
    const uint8_t r = col[0], g = col[1], b = col[2];
    const uint8_t dr = (uint8_t)(r * 74 / 100), dg = (uint8_t)(g * 74 / 100), db = (uint8_t)(b * 78 / 100);
    V3 p000 = v3(c.x - half.x, c.y - half.y, c.z - half.z), p111 = v3(c.x + half.x, c.y + half.y, c.z + half.z);
    /* back, left, right, top, bottom */
    mesh_push(m, quad_make(v3(p000.x, p000.y, p000.z), v3(p111.x, p000.y, p000.z),
                           v3(p111.x, p111.y, p000.z), v3(p000.x, p111.y, p000.z), v3(0, 0, -1), r, g, b));
    mesh_push(m, quad_make(v3(p000.x, p000.y, p000.z), v3(p000.x, p000.y, p111.z),
                           v3(p000.x, p111.y, p111.z), v3(p000.x, p111.y, p000.z), v3(-1, 0, 0), r, g, b));
    mesh_push(m, quad_make(v3(p111.x, p000.y, p000.z), v3(p111.x, p111.y, p000.z),
                           v3(p111.x, p111.y, p111.z), v3(p111.x, p000.y, p111.z), v3(1, 0, 0), r, g, b));
    mesh_push(m, quad_make(v3(p000.x, p111.y, p000.z), v3(p000.x, p111.y, p111.z),
                           v3(p111.x, p111.y, p111.z), v3(p111.x, p111.y, p000.z), v3(0, 1, 0), r, g, b));
    mesh_push(m, quad_make(v3(p000.x, p000.y, p000.z), v3(p111.x, p000.y, p000.z),
                           v3(p111.x, p000.y, p111.z), v3(p000.x, p000.y, p111.z), v3(0, -1, 0), r, g, b));
    /* front, in a grid */
    const int NX = mix ? 6 : 1, NY = mix ? 5 : 1;
    for (int iy = 0; iy < NY; ++iy)
        for (int ix = 0; ix < NX; ++ix) {
            float x0 = c.x - half.x + 2.0f * half.x * (float)ix / (float)NX;
            float x1 = c.x - half.x + 2.0f * half.x * (float)(ix + 1) / (float)NX;
            float y0 = c.y - half.y + 2.0f * half.y * (float)iy / (float)NY;
            float y1 = c.y - half.y + 2.0f * half.y * (float)(iy + 1) / (float)NY;
            int dark = mix ? (((ix + iy) & 1) == 0) : 0;
            mesh_push(m, quad_make(v3(x0, y0, p111.z), v3(x1, y0, p111.z), v3(x1, y1, p111.z), v3(x0, y1, p111.z),
                                   v3(0, 0, 1), dark ? dr : r, dark ? dg : g, dark ? db : b));
        }
}

/* CANONICAL BLOCKY PROPORTIONS, from the platform these shorts are imitating rather than from taste.
 *
 * Roblox's own character specification gives the classic rig as: torso 2 x 2 x 1 studs, each arm 1 x 2 x 1, each leg
 * 1 x 2 x 1, head 1-2 studs, with the limbs sitting FLUSH — arms against the torso's sides, legs side by side under it
 * with zero thigh gap. The platform's own style notes are explicit that blocky arms end in "solid chamfered 1x2x1
 * rectangular block tips… zero human fingers", and that the legs have "no separate protruding sneakers".
 *
 * Everything that went wrong in this model came from ignoring that: a forearm + hand + shoulder-cap assembly on each
 * arm, shoes hung off each leg, a 4 cm shoulder gap. Each extra box is a seam, and at 540x960 a 1 cm box edge is a
 * one-pixel bright line — which is what the user saw as "weird lines over everything".
 *
 * One box per limb. Flush. That is the whole model.
 * Stud = 0.34 of a unit, so the figure is 5 studs / 1.70 units tall.
 */
static void build_body(Mesh *m, V3 o, float s, const CastLook *look)
{
    mesh_init(m);
    const float u = s;
    const float st = 0.34f * u;           /* one stud */
    const float hy = 1.02f * u;           /* torso / arm centre height: 2 studs up */
    const float hd = 0.17f * u;           /* half a stud: limb half-width and torso half-depth */

    /* legs: flush side by side, inner faces touching at x = 0 — zero thigh gap, exactly as the spec has it */
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        float lx = o.x + (float)s2 * hd;
        /* 3% apart, so the centre seam reads without drawing a line: two identical flush boxes merge into one column */
        int k = s2 < 0 ? 100 : 96;
        /* 1 cm taller than the leg it replaces: the leg top face and the torso bottom face were COPLANAR and the
           same width, so they z-fought along the whole hip line and read as a bar drawn across the character.
           Interpenetrate rather than abut. */
        mk_box(m, v3(lx, o.y + st + 0.01f * u, o.z), v3(hd, st + 0.01f * u, hd),
               (uint8_t)(look->pants[0] * k / 100), (uint8_t)(look->pants[1] * k / 100),
               (uint8_t)(look->pants[2] * k / 100));
    }
    /* torso: 2 wide, 2 tall, 1 deep */
    /* exactly two studs wide, so the arms ABUT it rather than overlapping its top corner: an 8 mm overlap of
       two coplanar top faces is a z-fight, and a torso wider than the arms exposes its own top face as a
       bright strip either side of the head. */
    mk_torso(m, v3(o.x, o.y + hy, o.z), v3(2 * hd, st, hd + 0.006f * u), look->shirt, look->pattern ? 1 : 0);
    /* arms: one box each, flush against the torso sides — bare skin below a short sleeve. Flush sleeves in the shirt's
       own colour merged into the torso at this light: a 1.36 m teal slab with no arms on it. Skin arms separate
       themselves at any distance and match how these characters are drawn in the references. */
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        float ax = o.x + (float)s2 * 3.0f * hd;      /* torso edge at 2*hd, arm centre one half-stud further */
        /* NO sleeve overlay. A box 0.1% larger than the arm, stacked on the arm, is two coplanar side faces and a
           coplanar seam — it rendered as a bright line along the shoulder and a white sliver down the arm. The arm is
           one box in the shirt colour with the hand end darker, which gives a sleeve without any second surface. */
        /* same height as the torso, abutting it: abutting coplanar faces side by side do not fight, overlapping ones
           do. The head overhangs both by 4 mm and hides the seam. */
        mk_box(m, v3(ax, o.y + hy, o.z), v3(hd, st, hd),
               (uint8_t)(look->shirt[0] * 96 / 100), (uint8_t)(look->shirt[1] * 96 / 100),
               (uint8_t)(look->shirt[2] * 96 / 100));
    }
    /* head: 2 studs wide, 1.8 tall, 1 deep — the platform's blocky head is as wide as the torso, and a 1-stud head on
       a 4-stud shoulder span reads as a slab with a pea on it. */
    const float hw = 0.352f * u, hh = 0.30f * u, hdp = 0.178f * u;
    /* 1 cm low, so the head's bottom face intersects the torso instead of sitting coplanar with its top face */
    const float hcy = o.y + 4 * st + hh - 0.01f * u;
    mk_box(m, v3(o.x, hcy, o.z), v3(hw, hh, hdp),
           look->skin[0], look->skin[1], look->skin[2]);
    if (look->hair_style == 1) build_hair(m, o, u, look->hair);
    else if (look->hair_style == 2)
        mk_box(m, v3(o.x, hcy + hh * 0.80f, o.z), v3(hw * 1.02f, 0.24f * hh, hdp * 1.04f),
               look->hair[0], look->hair[1], look->hair[2]);
    if (look->face) build_face(m, o, u, look->face == 1, look->skin, look->mood);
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
