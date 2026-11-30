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


/* COMPOSITION, NOT JUST OCCLUSION.

   Visibility says whether the subject is seen; it says nothing about whether something is standing where he reads. The rail
   shot measured 0.98 visible and still had a lit green signal aspect directly behind the character's head, which reads as a
   box balanced on his hat. That is not occlusion -- he is fully visible -- it is a strong-edged object sharing his
   silhouette boundary at nearly the same depth.

   This walks the boundary of the cast mask and asks, for each pixel: is there something within 1.5 m BEHIND the actor here
   whose brightness jumps by more than 60 levels against him? Returns the fraction of boundary pixels that qualify. A clean
   frame sits near zero; a lamp behind a head is a spike. */
int cast_boundary_clutter(FilmCast *c, Cam *cam, int w, int h, V3 place, float yaw, const Frame *scene,
                          const uint8_t *scene_rgb, float *frac)
{
    if (!c || !cam || !scene || !scene_rgb || w < 4 || h < 4) return 0;
    if (getenv("WU_CAST_YAW0")) yaw = 0.0f;
    Frame m;
    if (!frame_alloc(&m, w, h, 1)) return 0;
    frame_clear(&m, 0, 0, 0);
    draw_mesh_deferred(&m, cam, &c->posed, m4_trs(place, yaw, 1.0f), 0);

    /* THE QUESTION IS NOT "WHAT TOUCHES HIS OUTLINE". An edge walk answered that and returned zero on a frame with a lit
       signal aspect reading as a box balanced on the character's hat, because the lamp was inside the screen area of his
       silhouette -- showing through the notch between head and shoulders -- not beside it. What matters is the holes:
       non-cast pixels enclosed by the body inside its own bounding box. Flood from the bbox border across everything that
       is not the body; whatever the flood cannot reach is a hole, and a hole filled with something much brighter than the
       actor is scenery wearing him as a frame. */
    int x0 = w, x1 = -1, y0 = h, y1 = -1;
    long body = 0;
    double luma_sum = 0.0;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        int i = y * w + x;
        if (m.zb[i] >= 1e29f) continue;
        body++;
        if (x < x0) x0 = x; if (x > x1) x1 = x;
        if (y < y0) y0 = y; if (y > y1) y1 = y;
        int b = i * 3;
        luma_sum += 0.299 * scene_rgb[b] + 0.587 * scene_rgb[b + 1] + 0.114 * scene_rgb[b + 2];
    }
    if (body == 0 || x1 < x0) { frame_release(&m); return 0; }
    float actor_luma = (float)(luma_sum / (double)body);

    size_t n = (size_t)w * (size_t)h;
    unsigned char *seen = (unsigned char *)calloc(n, 1);
    if (!seen) { frame_release(&m); return 0; }
    /* flood the outside of the body from the bbox border */
    int *stack = (int *)malloc(n * sizeof(int));
    if (!stack) { free(seen); frame_release(&m); return 0; }
    long sp = 0;
    for (int x = x0; x <= x1; ++x) {
        int a = y0 * w + x, b = y1 * w + x;
        if (m.zb[a] >= 1e29f && !seen[a]) { seen[a] = 1; stack[sp++] = a; }
        if (m.zb[b] >= 1e29f && !seen[b]) { seen[b] = 1; stack[sp++] = b; }
    }
    for (int y = y0; y <= y1; ++y) {
        int a = y * w + x0, b = y * w + x1;
        if (m.zb[a] >= 1e29f && !seen[a]) { seen[a] = 1; stack[sp++] = a; }
        if (m.zb[b] >= 1e29f && !seen[b]) { seen[b] = 1; stack[sp++] = b; }
    }
    while (sp > 0) {
        int i = stack[--sp];
        int x = i % w, y = i / w;
        const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; ++k) {
            int nx = x + dx[k], ny = y + dy[k];
            if (nx < x0 || nx > x1 || ny < y0 || ny > y1) continue;
            int j = ny * w + nx;
            if (seen[j] || m.zb[j] < 1e29f) continue;
            seen[j] = 1;
            stack[sp++] = j;
        }
    }
    /* BRIGHT THINGS TOUCHING THE OUTLINE FROM BEHIND. The crop of rail frame 1340 settles the geometry: the lit green aspect
       is not enclosed by the silhouette at all, it sits just above the character's hair with the purple wall behind, which is
       why every hole-based test returned zero while the frame plainly reads as a lamp balanced on his hat. So the test is
       adjacency plus brightness: a boundary pixel whose OUTSIDE neighbour is much brighter than the actor and near enough to
       be an object rather than sky. With the colour buffer fixed (actor luma 100-107, not the constant 37 of the six earlier
       attempts) this can finally separate a lit lamp from a dusk wall.

       IT DOES NOT. A 32-frame fleet sweep (tools/clutter_sweep.sh) puts the median at 8-11% of the outline with a maximum of
       32%, and the lamp frame that motivated the whole thing measures 1.1% -- an order of magnitude BELOW a typical frame.
       The measure responds to bright sky and neon beside the subject, not to objects behind him, and the single validated
       pair was luck rather than calibration. Left in as a diagnostic; nothing gates on it. */
    long edge = 0, bright_edge = 0;
    float top_sl[6] = { 0 }, top_dz[6] = { 0 };
    int top_x[6] = { 0 }, top_y[6] = { 0 }, top_n = 0;
    {
        const int off[4][2] = { { -2, 0 }, { 2, 0 }, { 0, -2 }, { 0, 2 } };
        for (int y = 1; y < h - 1; ++y) for (int x = 1; x < w - 1; ++x) {
            int i = y * w + x;
            if (m.zb[i] >= 1e29f) continue;
            float cz = m.zb[i];
            for (int k = 0; k < 4; ++k) {
                int nx = x + off[k][0], ny = y + off[k][1];
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                int j = ny * w + nx;
                if (m.zb[j] < 1e29f) continue;                 /* neighbour is body: not an outline pixel */
                edge++;
                float sz = scene->zb[j];
                if (sz < cz - 0.3f || sz > cz + 5.0f) break;    /* in front (occlusion) or far sky */
                int b = j * 3;
                float sl = 0.299f * scene_rgb[b] + 0.587f * scene_rgb[b + 1] + 0.114f * scene_rgb[b + 2];
                if (sl > actor_luma + 45.0f) bright_edge++;
                /* the six brightest things standing behind the outline, kept so a number can be argued with a
                   pixel instead of a hedge. Contrast is what a viewer sees; the position names where to look. */
                if (top_n < 6 || sl > top_sl[5]) {
                    int q = (top_n < 6) ? top_n++ : 5;
                    while (q > 0 && top_sl[q - 1] < sl) {
                        top_sl[q] = top_sl[q - 1]; top_dz[q] = top_dz[q - 1];
                        top_x[q] = top_x[q - 1]; top_y[q] = top_y[q - 1];
                        --q;
                    }
                    top_sl[q] = sl; top_dz[q] = sz - cz; top_x[q] = nx; top_y[q] = ny;
                }
                break;
            }
        }
    }

    /* holes: inside the bbox, not body, not reachable from the border */
    long hole = 0, hot = 0;
    for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
        int i = y * w + x;
        if (m.zb[i] < 1e29f || seen[i]) continue;
        hole++;
        int b = i * 3;
        float sl = 0.299f * scene_rgb[b] + 0.587f * scene_rgb[b + 1] + 0.114f * scene_rgb[b + 2];
        if (sl > actor_luma + 45.0f) hot++;
    }
    free(stack);
    free(seen);
    frame_release(&m);
    if (getenv("WU_CLUTTER_DEBUG"))
        printf("clutter-dbg: body %ld, bbox %d..%d x %d..%d, holes %ld hot %ld, outline %ld bright %ld, actor luma %.0f\n",
               body, x0, x1, y0, y1, hole, hot, edge, bright_edge, (double)actor_luma);
    if (getenv("WU_CLUTTER_TOP"))
        for (int q = 0; q < top_n; ++q)
            printf("clutter-top: (%d,%d) scene luma %.0f vs actor %.0f (contrast %+.0f) depth %+.2f m\n",
                   top_x[q], top_y[q], (double)top_sl[q], (double)actor_luma,
                   (double)(top_sl[q] - actor_luma), (double)top_dz[q]);
    /* NO OUTLINE IS NOT NO CLUTTER, and it is not a zero either. The hole measure returns nothing on a body that
       touches the frame edge -- rail shot 14 is one -- and the old `if (hole == 0) return 0;` made the probe fall
       silent on exactly the frame it was written for: a lit signal aspect above the head read as clean because
       nothing was printed. The outline is the primary measure now and it is reported whenever the mask drew a body. */
    if (body == 0 || edge == 0) return 0;
    if (frac) *frac = (float)bright_edge / (float)edge;
    return 1;
}

/* HOW MUCH OF THE SUBJECT IS ACTUALLY SEEN.

   Two pixel heuristics failed before this: counting "ground strips wrote 0" called a legible frame world-less, and modal
   colour share flagged films that plainly render. Both were guessing at what the engine already knows exactly. The depth
   buffer is that knowledge: rasterise the cast alone to get its depth at every pixel it covers, then compare against the
   scene's own depth at those same pixels. Where the scene is nearer, something is in front of the actor.

   occ_px is the honest answer to "is the subject occluded", and vis_px/covered is the fraction of the subject a viewer can
   see. A shot at 0.35 visibility is a shot with a wall across it. */
int cast_visibility(FilmCast *c, Cam *cam, int w, int h, V3 place, float yaw, const Frame *scene,
                    long *vis_px, long *occ_px, long *occ_below, long *fit_px, float *frac_h)
{
    if (!c || !cam || !scene || w < 2 || h < 2) return 0;
    /* THE MASK IS THE BODY THE LENS DREW, and until item 29 it was not: every probe here rasterised the cast at yaw 0
       while the film draws it at sh->ayaw / sh->byaw. On a shot with a turned character the measured silhouette was a
       body standing in a different direction -- not visible in any render, and the number it produced gated all four
       films. The yaw is now an argument. WU_CAST_YAW0=1 restores the old datum as a control: if the numbers do not move
       when the pose does, the yaw is not in the measurement. */
    if (getenv("WU_CAST_YAW0")) yaw = 0.0f;
    Frame m;
    if (!frame_alloc(&m, w, h, 1)) return 0;
    frame_clear(&m, 0, 0, 0);
    draw_mesh_deferred(&m, cam, &c->posed, m4_trs(place, yaw, 1.0f), 0);

    long seen = 0, hidden = 0, fit = 0;
    long seen_lo = 0, hidden_lo = 0;   /* split at the frame's midline: a ground plane in front shows up in the LOWER half */
    int lo = -1, hi = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            float cz = m.zb[i];
            if (cz >= 1e29f) continue;
            if (lo < 0) lo = y;
            hi = y;
            /* TEN CENTIMETRES, not a millimetre. The probe answered the question immediately: every "hidden" pixel on the
               clean street shot has a depth gap of 0.005-0.047 m, because cast_visibility runs AFTER the actor is drawn --
               so the scene depth at his own pixels IS him, off by a few millimetres from a different draw path. The 0.61
               was measuring the cast against itself. A real occluder (a wall, a tree, the stand) stands hundreds of
               millimetres or metres in front, so 0.10 m separates "self" from "something else" with room on both sides. */
            /* MASK FIT. The scene's depth at a mask pixel is the ground truth for where the body is, because the body
               has been drawn. A mask pixel whose own depth is within 10 cm of the scene is a pixel of the body; one that
               is metres away is a phantom -- the silhouette of a pose the lens does not contain. */
            if (scene->zb[i] < 1e29f && scene->zb[i] > cz - 0.10f && scene->zb[i] < cz + 0.10f) fit++;
            if (scene->zb[i] < cz - 0.10f) {
                hidden++;
                if (y >= h / 2) hidden_lo++;
                if (getenv("WU_VIS_PROBE")) {
                    /* worst offender, in depth terms: one pixel, named, with both numbers. The point of a probe is to be
                       decisive -- after two guesses at what "hidden above the midline" meant, this prints the pixel and the
                       two depths so the answer is read rather than reasoned about. */
                    float dz = cz - scene->zb[i];
                    static float worst = -1.0f;
                    if (dz > worst) {
                        worst = dz;
                        printf("vis-probe: pixel (%d,%d) cast z %.3f scene z %.3f (gap %.3f) of frame %dx%d\n",
                               x, y, (double)cz, (double)scene->zb[i], (double)dz, w, h);
                    }
                }
            }
            else { seen++; if (y >= h / 2) seen_lo++; }
        }
    }
    frame_release(&m);
    if (getenv("WU_VIS_FIT"))
        fprintf(stderr, "mask-fit: %ld of %ld mask px agree with the drawn body (%.2f), yaw %.3f\n",
                fit, seen + hidden, (double)((double)fit / (double)(seen + hidden)), (double)yaw);
    if (seen + hidden == 0) return 0;
    if (vis_px) *vis_px = seen;
    if (occ_px) *occ_px = hidden;
    if (occ_below) *occ_below = hidden_lo;
    if (fit_px) *fit_px = fit;
    if (frac_h) *frac_h = (float)(hi - lo + 1) / (float)h;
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

