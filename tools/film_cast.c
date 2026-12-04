/* film_cast.c — see film_cast.h. */
#include "film_cast.h"
#include "film_cast_body.h"   /* the figure: geometry is in its own TU, the rig is here */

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
    V3        rest[WU_SKIN_JOINTS];
    V3        posed_j[WU_SKIN_JOINTS];
    float     rot[WU_SKIN_JOINTS];      /* per-joint yaw about y, radians (forward/back swing) */
    float     pit[WU_SKIN_JOINTS];      /* per-joint pitch about x, radians (raise/lower) */
    float    *W;                       /* n_slots * bones */
    float    *mats;                    /* 16 * bones */
    float    *pos;                     /* 3 * n_slots */
    int       slots;
    V3        origin;
    float     scale;
    int       leg[2][4];   /* hip, knee, ankle, and the SOLE this module adds at the ankle — see cast_new */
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
    cast_build_body(&c->body, origin, scale, &lk);

    int rc = skin_autorig(&c->body, &c->sk);
    if (rc != 0 || c->sk.n < 4) { mesh_free(&c->body); free(c); return NULL; }

    c->slots = c->body.n * 4;
    c->W = calloc((size_t)c->slots * WU_SKIN_JOINTS, sizeof(float));
    c->mats = calloc((size_t)16 * WU_SKIN_JOINTS, sizeof(float));
    c->pos = calloc((size_t)c->slots * 3, sizeof(float));
    if (!c->W || !c->mats || !c->pos) { cast_free(c); return NULL; }

    for (int i = 0; i < c->sk.n; ++i) { c->rest[i] = c->sk.j[i].pos; c->posed_j[i] = c->sk.j[i].pos; }

    /* The limbs, by the names the autorig gives them. An index written here (9, 10, 11) is a copy of that module's
       internal order: the day the autorig gains a joint, the walk drives somebody's head. */
    for (int s2 = 0; s2 < 2; ++s2)
        for (int k = 0; k < 4; ++k) c->leg[s2][k] = -1;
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

    /* A FOOT NEEDS A BONE WHOSE HEAD IS THE ANKLE. `solve_pose` maps each joint's REST SEGMENT onto its posed segment, so
       a vertex weighted to the ankle bone (knee -> ankle) rotates about the KNEE. For the shirt that is invisible; for the
       shoe it is a 0.4 m lever, and a 25 degree shin tilt swings the sole ~17 cm off the leg. Measured on thegreen with the
       planted-foot gait on and off: gait off, both shoes on their ankles; gait on, ankles bare and one shoe lying on the
       ground, while the IK residual read 0.000 on both feet. The fix is the joint a real foot rig has and this one did not:
       a zero-length bone AT the ankle. An unrotated child segment maps to itself, so weights on it translate with the ankle
       and never rotate about the knee. */
    for (int s2 = 0; s2 < 2; ++s2) {
        int fi = c->leg[s2][2];
        if (fi < 0) continue;
        int n = c->sk.n;
        if (n >= WU_SKIN_JOINTS) { if (getenv("WU_SOLE_DEBUG")) fprintf(stderr, "sole: rig full at %d joints\n", n); break; }
        c->sk.j[n].parent = fi;
        snprintf(c->sk.name[n], sizeof c->sk.name[n], "%sSole", s2 ? "R" : "L");
        c->rest[n] = v3(c->rest[fi].x, c->rest[fi].y - 0.015f * c->scale, c->rest[fi].z + 0.02f * c->scale);
        c->posed_j[n] = c->rest[n];
        c->rot[n] = 0.0f;
        c->pit[n] = 0.0f;
        c->leg[s2][3] = n;
        c->sk.n = n + 1;
        if (getenv("WU_SOLE_DEBUG"))
            fprintf(stderr, "sole %d at ankle %d: rest y %.3f z %.3f\n", n, fi, (double)c->rest[n].y, (double)c->rest[n].z);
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
    V3 a[WU_SKIN_JOINTS], b[WU_SKIN_JOINTS];
    for (int i = 0; i < c->sk.n; ++i) {
        int p = c->sk.j[i].parent;
        a[i] = p >= 0 ? c->rest[p] : c->rest[i];
        b[i] = c->rest[i];
        if (p < 0) b[i] = v3(c->rest[i].x, c->rest[i].y + 0.25f * c->scale, c->rest[i].z);
    }
    skin_weights_by_distance(a, b, c->sk.n, c->pos, c->slots, 2.0f, c->W);
    skin_normalize(c->W, c->slots, c->sk.n);

    /* THE SHOE IS RIGIDLY PART OF THE FOOT. Distance weighting splits the sneaker between the foot bone and whatever else
       is near, and a shoe that half-follows the ankle slides out from under the leg when the hip swings -- the same class
       of artefact riggers avoid by binding accessories rigidly (one bone, weight 1) instead of letting the falloff decide.
       Measured earlier: with the leg swung, the shoe hung detached below the foot. Every vertex in the bottom 10% of the
       body is now 100% foot, left or right by x. */
    {
        int jl = joint_named(c, "LFoot"), jr = joint_named(c, "RFoot");
        if (jl < 0) jl = joint_named(c, "LeftFoot");
        if (jr < 0) jr = joint_named(c, "RightFoot");
        /* the shoe binds to the SOLE when the rig has one, so it lowers with the ankle instead of orbiting the knee */
        if (c->leg[0][3] >= 0) jl = c->leg[0][3];
        if (c->leg[1][3] >= 0) jr = c->leg[1][3];
        if (jl >= 0 && jr >= 0) {
            int nv = c->body.n * 4, nb = c->sk.n;
            float miny = 1e9f;
            for (int v = 0; v < nv; ++v) if (c->pos[v * 3 + 1] < miny) miny = c->pos[v * 3 + 1];
            float thr = miny + 0.10f * c->scale;
            int bound = 0;
            for (int v = 0; v < nv; ++v) {
                if (c->pos[v * 3 + 1] > thr) continue;
                for (int b = 0; b < nb; ++b) c->W[(size_t)v * nb + b] = 0.0f;
                c->W[(size_t)v * nb + (c->pos[v * 3 + 0] < 0.0f ? jl : jr)] = 1.0f;
                ++bound;
            }
            c->slots = c->slots;
            if (getenv("WU_FOOT_DEBUG")) fprintf(stderr, "shoe rigid-bind: %d of %d vertices, foot joints %d/%d\n", bound, nv, jl, jr);
        } else if (getenv("WU_FOOT_DEBUG")) {
            fprintf(stderr, "shoe rigid-bind: no foot joint (L=%d R=%d)\n", jl, jr);
        }
    }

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

/* THE SECOND BODY, HELD STILL. A two-hander does not need a clip system: one person talks, the other listens, and
   listening is a pose that does not move. Names rather than indices, because the rig's order comes from the autorig and
   changes with the mesh; a pose that grabbed joint 12 would be a pose that grabs a different body part after any edit.

   The shoulder is rotated about its own axis to bring the arms in, the elbow is bent to bring the hands together, and the
   spine/head carry the lean. Angles are in radians and were set by eye against a single frame per pose, not by mirroring
   a motion-capture solve -- these are gesture silhouettes for a 720-wide frame, and the reference lane reads them as
   shapes, not as anatomy. */
int cast_pose_still(FilmCast *c, int id)
{
    if (!c) return 0;
    cast_pose_idle(c, 0.0f);            /* arms down, head straight: the base every posed frame starts from */
    int moved = 0;
    for (int i = 0; i < c->sk.n; ++i) {
        const char *n = cast_joint_name(c, i);
        if (!n) continue;
        /* WHICH SIDE COMES FROM THE RIG, NOT THE NAME. The first draft asked whether the joint name contained an "l",
           which is true of "shoulder" and of "elbow" -- every arm joint came back left and both arms rotated the same
           way, which reads as a man hugging one invisible object. The rest position's x is what actually says right. */
        const float sgn = (c->rest[i].x > 0.0f) ? 1.0f : -1.0f;
        /* upper arm: swing it in toward the ribs. "upperarm"/"shoulder"/"arm" all appear in autotrig names. */
        const int is_upper = strstr(n, "upperarm") || strstr(n, "upper_arm") || strstr(n, "shoulder");
        const int is_fore  = strstr(n, "forearm") || strstr(n, "fore_arm") || strstr(n, "elbow");
        const int is_head  = strstr(n, "head") && !strstr(n, "fore");
        const int is_spine = strstr(n, "spine") || strstr(n, "chest");
        if (is_upper) {
            if (id == 1)      { cast_joint_rotate(c, i, sgn * -0.95f, 0.30f); moved++; }   /* arms crossed */
            else if (id == 2) { cast_joint_rotate(c, i, sgn * -0.10f, 0.05f); moved++; }   /* hands in pockets */
            else if (id == 4) { cast_joint_rotate(c, i, sgn * -0.55f, 0.55f); moved++; }   /* phone up */
        } else if (is_fore) {
            if (id == 1)      { cast_joint_rotate(c, i, sgn * -1.15f, 0.0f); moved++; }
            else if (id == 4) { cast_joint_rotate(c, i, sgn * -1.45f, 0.0f); moved++; }
        } else if (is_head && id != 2) {
            if (id == 3) { cast_joint_rotate(c, i, 0.85f, 0.0f); moved++; }                /* turned away */
            else if (id == 4) { cast_joint_rotate(c, i, 0.0f, 0.35f); moved++; }            /* looking down at it */
        } else if (is_spine && id == 3) {
            cast_joint_rotate(c, i, 0.55f, 0.0f); moved++;
        }
    }
    cast_apply_pose(c);
    return moved;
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

/* WHAT THE JOINT IS DOING NOW, so a caller can add to a pose instead of replacing it -- the head-look needs the pose's own
   head turn, not to throw it away. */
int cast_joint_rotation(const FilmCast *c, int i, float *yaw, float *pitch)
{
    if (!c || i < 0 || i >= c->sk.n) return 0;
    if (yaw) *yaw = c->rot[i];
    if (pitch) *pitch = c->pit[i];
    return 1;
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

int cast_silhouette(FilmCast *c, Cam *cam, int w, int h, V3 place,
                    int *top, int *bottom, int *cx, long *pixels, float *frac_h)
{
    if (!c || !cam || w < 2 || h < 2) return 0;
    Frame m;
    if (!frame_alloc(&m, w, h, 1)) return 0;
    frame_clear(&m, 0, 0, 0);

    /* the SAME transform the draw uses, so a staged subject is measured where it is drawn */
    draw_mesh_deferred(&m, cam, &c->posed, m4_trs(place, 0.0f, 1.0f), 0);

    /* the far sentinel frame_clear writes: anything nearer is geometry, and the only geometry in this frame is the body */
    long px = 0;
    int hi = -1, lo = -1, lx = -1, rx = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (m.zb[y * w + x] < 1e29f) {
                px++;
                if (lo < 0) lo = y;
                hi = y;
                if (lx < 0 || x < lx) lx = x;
                if (x > rx) rx = x;
            }
        }
    }
    frame_release(&m);

    if (px == 0) return 0;
    if (top) *top = lo;
    if (bottom) *bottom = hi;
    if (cx) *cx = (lx + rx) / 2;      /* bbox centre: a raised arm must not drag the centre off the subject */
    if (pixels) *pixels = px;
    if (frac_h) *frac_h = (float)(hi - lo + 1) / (float)h;
    return 1;
}


/* HOW MUCH OF THE SUBJECT IS ACTUALLY SEEN.

   Two pixel heuristics failed before this: counting "ground strips wrote 0" called a legible frame world-less, and modal
   colour share flagged films that plainly render. Both were guessing at what the engine already knows exactly. The depth
   buffer is that knowledge: rasterise the cast alone to get its depth at every pixel it covers, then compare against the
   scene's own depth at those same pixels. Where the scene is nearer, something is in front of the actor.

   occ_px is the honest answer to "is the subject occluded", and vis_px/covered is the fraction of the subject a viewer can
   see. A shot at 0.35 visibility is a shot with a wall across it. */
int cast_mask_depth(FilmCast *c, Cam *cam, int w, int h, V3 place, float yaw, Frame *m)
{
    if (!c || !cam || !m || w < 2 || h < 2) return 0;
    /* THE MASK IS THE BODY THE LENS DREW, and until item 29 it was not: every probe here rasterised the cast at yaw 0
       while the film draws it at sh->ayaw / sh->byaw. On a shot with a turned character the measured silhouette was a
       body standing in a different direction -- not visible in any render, and the number it produced gated all four
       films. The yaw is now an argument. WU_CAST_YAW0=1 restores the old datum as a control: if the numbers do not move
       when the pose does, the yaw is not in the measurement. */
    if (getenv("WU_CAST_YAW0")) yaw = 0.0f;
    frame_clear(m, 0, 0, 0);
    draw_mesh_deferred(m, cam, &c->posed, m4_trs(place, yaw, 1.0f), 0);
    return 1;
}

int cast_mask_fit(const Frame *mask, const Frame *other, const Frame *scene, int w, int h, CastMask *out)
{
    if (!mask || !scene || !out || w < 2 || h < 2) return 0;
    /* THE RULE IS THE ENGINE'S (src/wu_mask.c) and this is the film's door to it: one loop owns the pixel rules, so
       the unit suite can test the arithmetic the films are graded by. WU_OVL_FLAT is read here rather than in the
       core so the control is a property of this build, not of a function that would then have to be called
       differently in a test. */
    const int flat = getenv("WU_OVL_FLAT") != NULL;
    if (!wu_mask_attribute(mask->zb, other ? other->zb : NULL, scene->zb, w, h, flat, out)) return 0;
    if (getenv("WU_VIS_PROBE") && out->probe_x >= 0)
        /* worst offender, in depth terms: one pixel, named, with both numbers. The point of a probe is to be decisive
           -- after two guesses at what "hidden above the midline" meant, this prints the pixel and the two depths so
           the answer is read rather than reasoned about. */
        printf("vis-probe: pixel (%d,%d) cast z %.3f scene z %.3f (gap %.3f) of frame %dx%d\n",
               out->probe_x, out->probe_y, (double)mask->zb[out->probe_y * w + out->probe_x],
               (double)scene->zb[out->probe_y * w + out->probe_x], (double)out->probe_gap, w, h);
    return 1;
}

/* HOW MUCH OF THE SUBJECT IS ACTUALLY SEEN.

   Two pixel heuristics failed before this: counting "ground strips wrote 0" called a legible frame world-less, and modal
   colour share flagged films that plainly render. Both were guessing at what the engine already knows exactly. The depth
   buffer is that knowledge: rasterise the cast alone to get its depth at every pixel it covers, then compare against the
   scene's own depth at those same pixels. Where the scene is nearer, something is in front of the actor.

   occ_px is the honest answer to "is the subject occluded", and vis_px/covered is the fraction of the subject a viewer can
   see. A shot at 0.35 visibility is a shot with a wall across it.

   This is cast_mask_fit with no second body, so there is ONE set of pixel rules -- a caller inside a film that has two
   bodies calls cast_mask_depth twice and cast_mask_fit with both, and the two answers cannot drift apart. */
int cast_visibility(FilmCast *c, Cam *cam, int w, int h, V3 place, float yaw, const Frame *scene,
                    long *vis_px, long *occ_px, long *occ_below, long *fit_px, float *frac_h)
{
    if (!c || !cam || !scene || w < 2 || h < 2) return 0;
    Frame m;
    if (!frame_alloc(&m, w, h, 1)) return 0;
    cast_mask_depth(c, cam, w, h, place, yaw, &m);
    CastMask r;
    int ok = cast_mask_fit(&m, NULL, scene, w, h, &r);
    frame_release(&m);
    if (!ok) return 0;
    if (getenv("WU_VIS_FIT"))
        /* THE DENOMINATOR IS `seen`, the one the veto divides by. It used to be seen+hidden, so a body 93% occluded
           printed "mask fit 0.07" on the same line as a verdict reading "mask fit 1.00", and a reader could not tell an
           occluded body from a phantom without knowing which loop had produced which number. */
        fprintf(stderr, "mask-fit: %ld of %ld unoccluded px agree with the drawn body (%.2f), hidden %ld, yaw %.3f\n",
                r.fit, r.seen, (double)(r.seen > 0 ? (float)r.fit / (float)r.seen : 0.0f), r.hidden, (double)yaw);
    if (vis_px) *vis_px = r.seen;
    if (occ_px) *occ_px = r.hidden;
    if (occ_below) *occ_below = r.below;
    if (fit_px) *fit_px = r.fit;
    if (frac_h) *frac_h = r.fh;
    return 1;
}

const Mesh *cast_mesh(const FilmCast *c) { return c ? &c->posed : NULL; }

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

