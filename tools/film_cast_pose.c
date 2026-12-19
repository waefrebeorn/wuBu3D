/* film_cast_pose -- the pose/gesture/joint-rotation cluster, moved out of film_cast.c by the size gate
   (film_cast.c was 736 lines; rig construction stays there, posing lives here). Declarations are in
   film_cast.h alongside the rest of the cast API; cast_build_body is untouched by this move, so the
   split_gate cross-TU claims (one entry point, called once) are unaffected. */
#include "film_cast.h"
#include "film_cast_priv.h"
#define CASTP_CH 3 /* XYZ stride in the posed-vertex write */

static void solve_pose(FilmCast *c);   /* defined at the end of this file; cast_apply_pose above it is the only caller */
#include "film_cast_body.h"   /* the figure: geometry is in its own TU, the rig is here */
#include "../src/wu_mesh.h"
#include "../src/wu_skin.h"
#include "../src/wu_ik.h"   /* ik2: the ankle is placed, the knee is solved */
#include "../src/wu_render.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Pose constants (values unchanged). */
#define CAST_IDLE_RATE 1.6f /* idle sway rate shared by head and spine */
#define NECK_COLLAR_FRAC 0.35f /* collar line up the neck bone (stretch ramp base) */

/* Which side a joint is on, from its rest x (not its name). */
static float cast_side_sgn(const FilmCast *c, int i) { return c->rest[i].x > 0.0f ? 1.0f : -1.0f; }

int cast_gesture(FilmCast *c, float t, float amp)
{
    if (!c || amp <= 0.0f) return 0;
    int moved = 0;
    for (int i = 0; i < c->sk.n; ++i) {
        const char *n = cast_joint_name(c, i);
        if (!n) continue;
        const float sgn = cast_side_sgn(c, i);
        if (strstr(n, "upperarm") || strstr(n, "upper_arm") || strstr(n, "shoulder")) {
            c->pit[i] += amp * 0.26f * (0.5f + 0.5f * sinf(t * 5.1f + (sgn > 0 ? 1.1f : 0.0f)));
            c->rot[i] += amp * 0.06f * sgn;
            moved++;
        } else if (strstr(n, "head") && !strstr(n, "fore")) {
            c->rot[i] += amp * 0.20f * sinf(t * CAST_IDLE_RATE);
            moved++;
        } else if (strstr(n, "spine") || strstr(n, "chest")) {
            c->rot[i] += amp * 0.05f * sinf(t * CAST_IDLE_RATE + 0.7f);
            moved++;
        }
    }
    if (moved) cast_apply_pose(c);
    return moved;
}

int cast_pose_at(FilmCast *c, int id, float t);

int cast_pose_still(FilmCast *c, int id)
{
    /* A HELD POSE IS A FROZEN FRAME OF AN IDLE, AND THAT IS WHY NOBODY MOVES. The second actor was posed once at t=0 and
       drawn that way for the whole shot, so across a twenty-six second film he stood perfectly still while the camera
       panned around him. Same pose, evaluated at the film clock. */
    return cast_pose_at(c, id, 0.0f);
}

int cast_pose_at(FilmCast *c, int id, float t)
{
    if (!c) return 0;
    cast_pose_idle(c, t);            /* arms down, head straight: the base every posed frame starts from */
    int moved = 0;
    for (int i = 0; i < c->sk.n; ++i) {
        const char *n = cast_joint_name(c, i);
        if (!n) continue;
        /* WHICH SIDE COMES FROM THE RIG, NOT THE NAME. The first draft asked whether the joint name contained an "l",
           which is true of "shoulder" and of "elbow" -- every arm joint came back left and both arms rotated the same
           way, which reads as a man hugging one invisible object. The rest position's x is what actually says right. */
        const float sgn = cast_side_sgn(c, i);
        /* upper arm: swing it in toward the ribs. "upperarm"/"shoulder"/"arm" all appear in autotrig names. */
        const int is_upper = strstr(n, "upperarm") || strstr(n, "upper_arm") || strstr(n, "shoulder");
        const int is_fore  = strstr(n, "forearm") || strstr(n, "fore_arm") || strstr(n, "elbow");
        const int is_head  = strstr(n, "head") && !strstr(n, "fore");
        const int is_spine = strstr(n, "spine") || strstr(n, "chest");
        /* AN ARM SWINGS FORWARD ABOUT X, NOT SIDEWAYS ABOUT Y. `rot` turns a joint about the vertical and `pit` about the
           lateral axis; every arm pose here was authored into `rot`, so "arms crossed" swung both arms OUT to the sides
           at 54 degrees and the arm -- a 1x2x1 box seen flat -- read as a wedge fanning off the shoulder. That is the
           "their bodies stretch" the eye catches: nothing deforms, the limb simply points somewhere a person's arm does
           not go. Forced to zero, the same arm hangs straight down as a clean box. So the big angle goes into `pit` and
           `rot` keeps only the small tuck toward the ribs. Sign found by looking: +pit brings the arm forward. */
        if (is_upper) {
            if (id == 1)      { cast_joint_rotate(c, i, sgn * -0.12f, 0.95f); moved++; }   /* arms crossed, brought forward */
            else if (id == 2) { cast_joint_rotate(c, i, sgn * -0.10f, 0.05f); moved++; }   /* hands in pockets */
            else if (id == 4) { cast_joint_rotate(c, i, sgn * -0.12f, 0.55f); moved++; }   /* phone up */
        } else if (is_fore) {
            if (id == 1)      { cast_joint_rotate(c, i, 0.0f, 1.15f); moved++; }
            else if (id == 4) { cast_joint_rotate(c, i, 0.0f, 1.45f); moved++; }
        } else if (is_head && id != 2) {
            /* ZERO, NOT 0.85. "Turned away" was authored as a head-only turn of 49 degrees back when the body faced the
               lens, so the head was the only thing that could turn. Now the shot's own yaw turns the whole figure, and this
               angle stacked on top of it: the face went 49 degrees past the shoulders and, because the head joint is not the
               neck, the skull swung off the collar and floated above it -- invisible front-on at yaw 0, obvious in profile.
               Forcing the pose to idle put the head back on the shoulders, which is how this was found. */
            if (id == 3) { cast_joint_rotate(c, i, 0.0f, 0.0f); moved++; }                /* turned away: the body yaw does it */
            else if (id == 4) { cast_joint_rotate(c, i, 0.0f, 0.35f); moved++; }            /* looking down at it */
        } else if (is_spine && id == 3) {
            /* THE BODY ALREADY TURNS, AND THE SPINE MUST NOT TURN IT AGAIN. A shot places this actor at a yaw (the
               document's `b.yaw`), so the whole figure -- legs, torso, head -- is already facing where the shot wants.
               Rotating the spine on top of that leaves the legs at the shot's yaw and the torso 31 degrees off them: the
               torso becomes a parallelogram hanging off a body facing elsewhere, which is what reads as "his body
               stretches". Measured by eye on six consecutive frames of twobit, where the grey man's chest was a wide
               slab turned away from legs that faced the lens. The pose supplies the CHARACTER of the turn -- a head
               brought round, a shoulder dropped -- and nothing else. */
            cast_joint_rotate(c, i, 0.0f, 0.0f);
        }
    }
    cast_apply_pose(c);
    return moved;
}

/* Asymmetric breathing (researched: inhale quicker than exhale, with a hold and a pause -- a symmetric sine
   reads mechanical, and two actors breathing in SIN is worse: synchronised motion catches the eye faster than
   subtle motion). Cycle 3.4 s (about 18 breaths/min, relaxed-alert). Phase is per-cast and DETERMINISTIC --
   derived from the cast's own scale and rest centroid, never from a pointer or the clock, so two renders of one
   binary in two processes breathe identically (det_gate) while A and B never breathe in unison. */
float cast_breath_phase(const FilmCast *c)
{
    if (!c || !c->sk.n) return 0.0f;
    float mn = c->rest[0].x, mx = c->rest[0].x;
    for (int i = 1; i < c->sk.n; ++i) { if (c->rest[i].x < mn) mn = c->rest[i].x; if (c->rest[i].x > mx) mx = c->rest[i].x; }
    float ph = c->scale * 7.31f + (mn + mx) * 0.5f * 0.37f;
    return ph - floorf(ph);
}

float cast_breath01(const FilmCast *c, float t)
{
    float p = t / 3.4f + cast_breath_phase(c);
    p -= floorf(p);
    float s;
    if (p < 0.22f) { float u = p / 0.22f; s = u * u * (3.0f - 2.0f * u); }                        /* inhale, quick */
    else if (p < 0.35f) s = 1.0f;                                                                 /* hold */
    else if (p < 0.70f) { float u = (p - 0.35f) / 0.35f; s = 1.0f - u * u * (3.0f - 2.0f * u); }   /* exhale, slow */
    else s = 0.0f;                                                                                /* pause */
    return s;
}

int cast_pose_idle(FilmCast *c, float t)
{
    if (!c) return 0;
    int moved = 0;
    for (int i = 0; i < c->sk.n; ++i) { c->rot[i] = 0.0f; c->pit[i] = 0.0f; }
    /* Arms swing: the joints at arm height, alternating. Names come from the autotrigger where it has them. */
    float ph = cast_breath_phase(c);
    for (int i = 0; i < c->sk.n; ++i) {
        if (c->sk.j[i].parent < 0) continue;
        if (c->rest[i].y > 0.9f * c->scale && c->rest[i].y < 1.4f * c->scale &&
            fabsf(c->rest[i].x) > 0.3f * c->scale) {
            c->rot[i] = 0.25f * sinf((t + ph * 2.86f) * 2.2f + (c->rest[i].x > 0 ? 3.14159f : 0.0f));
            moved++;
        }
    }
    /* Breathing rides the high joints (neck/head): a few degrees of pitch on the asymmetric breath curve,
       additive on top of whatever the pose does with the head -- never replacing the pose's own head angle. */
    {
        float br = (cast_breath01(c, t) - 0.38f) * 0.05f;
        for (int i = 0; i < c->sk.n; ++i)
            if (c->rest[i].y > 1.5f * c->scale) c->pit[i] += br;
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

int cast_joint_centroid(const FilmCast *c, int i, V3 *out)
{
    if (!c || !out || i < 0 || i >= c->sk.n) return 0;
    double sx = 0.0, sy = 0.0, sz = 0.0, sw = 0.0;
    for (int q = 0; q < c->posed.n; ++q)
        for (int k = 0; k < 4; ++k) {
            int slot = q * 4 + k;
            float w = c->W[(size_t)slot * (size_t)c->sk.n + (size_t)i];
            if (w <= 0.001f) continue;
            V3 p = (*mesh_at(&c->posed, q)).v[k];
            sx += (double)p.x * w; sy += (double)p.y * w; sz += (double)p.z * w; sw += w;
        }
    if (sw <= 0.0) return 0;
    *out = v3((float)(sx / sw), (float)(sy / sw), (float)(sz / sw));
    return 1;
}

void cast_pose_clear(FilmCast *c)
{
    if (!c) return;
    for (int i = 0; i < c->sk.n; ++i) { c->rot[i] = 0.0f; c->pit[i] = 0.0f; }
    c->squash_y = 1.0f;   /* a fresh pose has no velocity, therefore no squash */
    c->squash_xz = 1.0f;
}

void cast_set_squash(FilmCast *c, float sy, float sxz)
{
    if (!c) return;
    c->squash_y = sy > 0.05f ? sy : 0.05f;
    c->squash_xz = sxz > 0.05f ? sxz : 0.05f;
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

void cast_values(const FilmCast *c, float *yaw, float *pitch)
{
    if (!c) return;
    for (int i = 0; i < c->sk.n; ++i) {
        if (yaw) yaw[i] = c->rot[i];
        if (pitch) pitch[i] = c->pit[i];
    }
}

void cast_set_values(FilmCast *c, const float *yaw, const float *pitch)
{
    if (!c) return;
    for (int i = 0; i < c->sk.n; ++i) {
        if (yaw) c->rot[i] = yaw[i];
        if (pitch) c->pit[i] = pitch[i];
    }
}

void cast_apply_pose(FilmCast *c)
{
    if (!c) return;
    /* DIAGNOSTIC, NOT A POSE: zero every arm joint's rotation before the matrices are solved, so a render shows whether
       the splay comes from the pose or from the model's rest orientation. Arms that still fan out at zero are authored
       that way; arms that drop to the sides were being splayed by the animation. */
    if (getenv("WU_ARMS_ZERO"))
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < 3; ++k) {
                const int j = c->arm[s][k];
                if (j >= 0) { c->rot[j] = 0.0f; c->pit[j] = 0.0f; }
            }
    solve_pose(c);
    /* persistent posed scratch (allocated once in cast_new): skin_lbs writes
       every slot, and squash/neck read+write the same buffer */
    float *out = c->outbuf;
    if (!out) { out = (float *)calloc((size_t)c->slots * CASTP_CH, sizeof(float)); if (!out) return; c->outbuf = out; }
    /* Skinning: LBS by default (byte-identical history); WU_SKIN_DQS=1 selects
       dual-quaternion skinning (wu_skin, gated in the suite) — same signature,
       keeps a twisted joint rigid where LBS candy-wraps. Opt-in because DQS
       re-blesses every film's silhouette; the linkage exists so the choice is
       a flag, not a code edit. */
    {
        static int use_dqs = -1;
        if (use_dqs < 0) { const char *e = getenv("WU_SKIN_DQS"); use_dqs = (e && e[0] == '1') ? 1 : 0; }
        if (use_dqs) skin_dqs(c->pos, c->W, c->slots, c->sk.n, c->mats, out);
        else         skin_lbs(c->pos, c->W, c->slots, c->sk.n, c->mats, out);
    }
    /* PER-JOINT DQS HYBRID (WU_SKIN_DQS_JOINTS=hip,shoulder,...): production patch problem joints
       per-joint instead of blanket-switching (LBS default, DQS where the candy wrap shows). Both
       blends run and each vertex lerps toward DQS by the share of its weight held by the named
       joints — Maya's per-vertex blend between the two methods. Off unless the env names joints.
       Joint names are re-mapped per cast: indices differ between skeletons, only the names cache. */
    {
        static char jnames[32][64]; static int njn = -1;
        if (njn < 0) {
            njn = 0;
            const char *hl = getenv("WU_SKIN_DQS_JOINTS");
            if (hl && hl[0]) {
                char tmp[512]; snprintf(tmp, sizeof tmp, "%s", hl);
                for (char *tok = strtok(tmp, ","); tok && njn < 32; tok = strtok(NULL, ",")) {
                    while (*tok == ' ') tok++;
                    char *e2 = tok + strlen(tok); while (e2 > tok && e2[-1] == ' ') *--e2 = 0;
                    snprintf(jnames[njn], sizeof jnames[0], "%s", tok); njn++;
                }
            }
        }
        if (njn > 0) {
            int jidx[32]; int nj = 0;
            for (int q = 0; q < njn && nj < 32; ++q)
                for (int i = 0; i < c->sk.n && nj < 32; ++i)
                    if (!strcmp(c->sk.name[i], jnames[q])) { jidx[nj++] = i; break; }
            if (nj > 0) {
                float *dqb = (float *)malloc((size_t)c->slots * CASTP_CH * sizeof(float));
                if (dqb) {
                    skin_dqs(c->pos, c->W, c->slots, c->sk.n, c->mats, dqb);
                    for (int s2 = 0; s2 < c->slots; ++s2) {
                        float t = 0.0f;
                        for (int q = 0; q < nj; ++q) t += c->W[(size_t)s2 * c->sk.n + jidx[q]];
                        if (t > 1.0f) t = 1.0f;
                        if (t <= 0.0f) continue;
                        float *v = &out[s2 * CASTP_CH];
                        float *d = &dqb[s2 * CASTP_CH];
                        for (int k2 = 0; k2 < CASTP_CH; ++k2) v[k2] = v[k2] * (1.0f - t) + d[k2] * t;
                    }
                    free(dqb);
                }
            }
        }
    }
    /* SQUASH & STRETCH (secondary motion): volume-preserving post-skin scale
       about the ground pivot at the cast origin — y by sy, x/z by sxz, with
       sy*sxz*sxz == 1 from wu_cartoon's squash_stretch. The pivot is where
       weight rests (the feet at origin height barely move; the head rides
       the full amount). Set by the gait; 1/1 = untouched. */
    if (c->squash_y != 1.0f || c->squash_xz != 1.0f) {
        for (int s2 = 0; s2 < c->slots; ++s2) {
            float *v = &out[s2 * CASTP_CH];
            v[0] = c->origin.x + (v[0] - c->origin.x) * c->squash_xz;
            v[1] = c->origin.y + (v[1] - c->origin.y) * c->squash_y;
            v[2] = c->origin.z + (v[2] - c->origin.z) * c->squash_xz;
        }
    }
    /* NECK STRETCH (GAPS BD): skin_bone_matrix is rigid (rotation+translation,
       segment lengths normalised away), so a longer neck bone in FK cannot move
       skin. Post-skin vertical offset instead: verts at/above the collar ramp
       from 0 at the collar to the full extra at the head joint's rest height --
       the neck column stretches, head+hair ride on top. Env WU_NECK_TEST = factor. */
    {
        static float neck_stretch = 0.0f;
        if (neck_stretch == 0.0f) { const char *ne = getenv("WU_NECK_TEST"); neck_stretch = ne ? (float)atof(ne) : 1.0f; if (!(neck_stretch > 0.0f)) neck_stretch = 1.0f; }
        if (neck_stretch != 1.0f) {
            int hj = -1, pj = -1;
            for (int i2 = 0; i2 < c->sk.n; ++i2) {
                const char *nm = cast_joint_name(c, i2);
                if (nm && strcmp(nm, "Head") == 0) { hj = i2; pj = c->sk.j[i2].parent; }
            }
            if (hj >= 0 && pj >= 0) {
                const float collar_y = c->rest[pj].y + (c->rest[hj].y - c->rest[pj].y) * NECK_COLLAR_FRAC;
                const float span = c->rest[hj].y - collar_y;
                const float extra = (neck_stretch - 1.0f) * vlen(vsub(c->rest[hj], c->rest[pj]));
                if (span > 0.0f && extra > 0.0f)
                    for (int s2 = 0; s2 < c->slots; ++s2) {
                        const float ry = c->pos[s2 * CASTP_CH + 1];
                        float u2 = (ry - collar_y) / span;
                        if (u2 <= 0.0f) continue;
                        if (u2 > 1.0f) u2 = 1.0f;
                        out[s2 * CASTP_CH + 1] += extra * u2;
                    }
            }
        }
    }
    if (getenv("WU_DUMP_POSE")) {
        float mx = 0.0f;
        for (int q = 0; q < c->slots * CASTP_CH; ++q) { float d = out[q] - c->pos[q]; if (d < 0) d = -d; if (d > mx) mx = d; }
        fprintf(stderr, "  skin delta max=%.4f  slotted=%d joints=%d\n", mx, c->slots, c->sk.n);
    }
    for (int q = 0; q < c->posed.n; ++q)
        for (int k = 0; k < 4; ++k) {
            int slot = q * 4 + k;
            (*mesh_at(&c->posed, q)).v[k] = v3(out[slot * CASTP_CH], out[slot * CASTP_CH + 1], out[slot * CASTP_CH + 2]);
        }
    /* outbuf is cast-owned and reused: no free */
}

/* Place the body in the world. The mesh is authored around the origin, so a character can stand anywhere
   and face anywhere without rebuilding it — two casts in one room is the reason this exists. */

/* solve_pose: moved here with the pose cluster (cast_apply_pose is its only caller). It was static in
   film_cast.c. Restored verbatim from the pre-move copy after the first move attempt dropped it between files. */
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
