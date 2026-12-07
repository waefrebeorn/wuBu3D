/* toon_grasp — digit segments, SDF colliders and the contact-curl solver. See toon_grasp.h. */
#include "toon_grasp.h"

/* Digit geometry (values unchanged): radius/depth shared by the solve and segment meshes,
   segment corner radius, and the thumb's yaw+length factor. */
#define GRASP_FINGER_R 0.0135f
#define GRASP_SEG_R    0.004f
#define GRASP_THUMB_F  0.85f
#define GRASP_INF 1e30f
#include "../src/wu_render.h"   /* draw_mesh_deferred */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ colliders */

float grasp_sdf(const GraspCollider *col, V3 p)
{
    V3 q = vsub(p, col->c);
    switch (col->kind) {
    case GRASP_SPHERE: {
        float d = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z);
        return d - col->r1;
    }
    case GRASP_BOX: {
        float cs = cosf(-col->yaw), sn = sinf(-col->yaw);
        float lx = q.x * cs - q.z * sn, lz = q.x * sn + q.z * cs;
        V3 aq = v3(fabsf(lx) - col->half.x, fabsf(q.y) - col->half.y, fabsf(lz) - col->half.z);
        float ox = aq.x > 0.0f ? aq.x : 0.0f, oy = aq.y > 0.0f ? aq.y : 0.0f, oz = aq.z > 0.0f ? aq.z : 0.0f;
        float outside = sqrtf(ox * ox + oy * oy + oz * oz);
        float m = aq.x > aq.y ? aq.x : aq.y;
        if (aq.z > m) m = aq.z;
        return outside + (m < 0.0f ? m : 0.0f);
    }
    case GRASP_CONE: {
        /* Revolved profile triangle (0,0)-(r1,0)-(0,r2) in (radial, y); signed distance to that profile,
           sign from the cone interior test. Exact on the slant and base, the standard approximation a
           grasp solver needs (clearance tolerance is 1.5 mm). */
        float rho = sqrtf(q.x * q.x + q.z * q.z);
        float r = col->r1, h = col->r2;
        /* distance to the three edges */
        float d2 = GRASP_INF;
        /* base edge (0,0)-(r,0) */
        { float e = fabsf(q.y); if (q.y >= 0.0f) { float t = rho < 0.0f ? 0.0f : (rho > r ? r : rho); float dd = sqrtf((rho-t)*(rho-t) + q.y*q.y); if (dd < d2) d2 = dd; } else { float dd = sqrtf((rho > r ? rho-r : 0.0f)*(rho > r ? rho-r : 0.0f) + q.y*q.y); if (dd < d2) d2 = dd; } (void)e; }
        /* slant edge (r,0)-(0,h) */
        {
            float vx = -r, vy = h;
            float wx = rho - r, wy = q.y;
            float t = (wx * vx + wy * vy) / (vx * vx + vy * vy);
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            float ex = wx - vx * t, ey = wy - vy * t;
            float dd = sqrtf(ex * ex + ey * ey);
            if (dd < d2) d2 = dd;
        }
        /* axis edge is interior-facing: distance to it counts only above the apex */
        if (q.y > h) { float dd = sqrtf(rho * rho + (q.y - h) * (q.y - h)); if (dd < d2) d2 = dd; }
        int inside = (q.y >= 0.0f && q.y <= h && rho <= r * (1.0f - q.y / h));
        return inside ? -d2 : d2;
    }
    case GRASP_TORUS: {
        float rho = sqrtf(q.x * q.x + q.z * q.z) - col->r1;
        return sqrtf(rho * rho + q.y * q.y) - col->r2;
    }
    }
    return GRASP_INF;
}

static GraspCollider g_cols[32];
static int g_ncols;

void grasp_clear(void) { g_ncols = 0; }

void grasp_add(const GraspCollider *col)
{
    if (!col || g_ncols >= (int)(sizeof g_cols / sizeof g_cols[0])) return;
    g_cols[g_ncols++] = *col;
}

int grasp_count(void) { return g_ncols; }
const GraspCollider *grasp_colliders(void) { return g_cols; }

/* ------------------------------------------------------------------ digit FK */

static void finger_mats(M4 handM, V3 knuckle, float thumb_yaw, float len_scale, float s, float curl,
                        M4 *seg1, M4 *seg2)
{
    M4 root = m4_mul(handM, m4_trs(knuckle, 0.0f, 1.0f));
    if (thumb_yaw != 0.0f) root = m4_mul(root, m4_trs(v3(0, 0, 0), thumb_yaw, 1.0f));
    M4 sc = m4_identity();
    sc.m[5] = len_scale;
    *seg1 = m4_mul(m4_mul(root, m4_rotx(curl)), sc);
    M4 at_joint = m4_mul(root, m4_mul(m4_rotx(curl),
                 m4_mul(m4_trs(v3(0, -GRASP_LEN1 * s * len_scale, 0), 0.0f, 1.0f),
                        m4_rotx(curl * GRASP_JOINT2_RATIO))));
    *seg2 = m4_mul(at_joint, sc);
}

/* clearance of one digit at curl: min SDF minus finger radius over sampled segment points */
static float digit_clearance(const GraspCollider *cols, int ncols, M4 handM, V3 knuckle, float thumb_yaw,
                             float len_scale, float s, float radius, float curl)
{
    M4 s1, s2;
    finger_mats(handM, knuckle, thumb_yaw, len_scale, s, curl, &s1, &s2);
    float best = GRASP_INF;
    static const float fr[3] = { 0.35f, 0.7f, 1.0f };
    for (int i = 0; i < 3; ++i) {
        V3 p1 = m4_point(s1, v3(0, -GRASP_LEN1 * s * fr[i], 0));
        V3 p2 = m4_point(s2, v3(0, -GRASP_LEN2 * s * fr[i], 0));
        for (int k = 0; k < ncols; ++k) {
            float d1 = grasp_sdf(&cols[k], p1) - radius;
            float d2 = grasp_sdf(&cols[k], p2) - radius;
            if (d1 < best) best = d1;
            if (d2 < best) best = d2;
        }
    }
    return best;
}

static float hand_scale(M4 handM)
{
    float s = sqrtf(handM.m[0] * handM.m[0] + handM.m[4] * handM.m[4] + handM.m[8] * handM.m[8]);
    return s > 0.01f ? s : 1.0f;
}

float grasp_solve_curl(const GraspCollider *cols, int ncols, M4 handM, V3 knuckle, float thumb_yaw,
                       float len_scale, float radius)
{
    if (!cols || ncols <= 0) return 0.0f;
    /* segment lengths enter through the draw matrices; the solve needs the same scale the hand draws at */
    float s = hand_scale(handM);
    const float maxc = GRASP_MAX_CURL;
    float cl0 = digit_clearance(cols, ncols, handM, knuckle, thumb_yaw, len_scale, s, radius, 0.0f);
    if (cl0 > 0.05f) return 0.0f;   /* nothing within reach: the hand stays open */
    float clq = digit_clearance(cols, ncols, handM, knuckle, thumb_yaw, len_scale, s, radius, maxc * 0.3f);
    const float eps = -0.0015f;     /* 1.5 mm of allowed kiss; deeper is penetration */
    /* Grid first, then bisect the bracket: clearance is NOT monotonic in curl (a finger curling around a
       torus tube leaves the far side feasible again), so a plain bisection for the largest feasible curl
       can jump the infeasible band and report a fist in the air. The grid finds the FIRST boundary; the
       bisection only refines inside one bracket where monotonicity holds locally. */
    enum { GRID = 24 };
    if (clq < cl0) {
        /* curling INTO the surface: wrap until first contact */
        if (cl0 < eps) return 0.0f; /* already inside it straight: staging fault, do not wind up */
        float prev_c = 0.0f, min_cl = cl0;
        for (int i = 1; i <= GRID; ++i) {
            float c = maxc * (float)i / (float)GRID;
            float cl = digit_clearance(cols, ncols, handM, knuckle, thumb_yaw, len_scale, s, radius, c);
            if (cl < min_cl) min_cl = cl;
            if (cl < eps) {
                float lo = prev_c, hi = c;
                for (int it = 0; it < 14; ++it) {
                    float mid = 0.5f * (lo + hi);
                    float cm = digit_clearance(cols, ncols, handM, knuckle, thumb_yaw, len_scale, s, radius, mid);
                    if (cm >= eps) lo = mid; else hi = mid;
                }
                return lo;
            }
            prev_c = c;
        }
        return min_cl <= 0.004f ? maxc : 0.0f;  /* grazed at full curl, or never touched it: open */
    }
    /* resting ON the surface: curl only enough to stop penetrating it */
    if (cl0 >= eps) return 0.0f;
    float prev_c = 0.0f;
    for (int i = 1; i <= GRID; ++i) {
        float c = maxc * (float)i / (float)GRID;
        float cl = digit_clearance(cols, ncols, handM, knuckle, thumb_yaw, len_scale, s, radius, c);
        if (cl >= eps) {
            float lo = prev_c, hi = c;
            for (int it = 0; it < 14; ++it) {
                float mid = 0.5f * (lo + hi);
                float cm = digit_clearance(cols, ncols, handM, knuckle, thumb_yaw, len_scale, s, radius, mid);
                if (cm >= eps) hi = mid; else lo = mid;
            }
            return hi;
        }
        prev_c = c;
    }
    return 0.0f;
}

float grasp_solve_curl_pose(const GraspCollider *cols, int ncols, M4 handM, V3 knuckle, float thumb_yaw,
                            float len_scale, float radius, float amount)
{
    /* the autograsp blend: pose intent toward amount*GRASP_POSE_CURL, stopped by the measured surface.
       amount<=0 is the contact solver unchanged (every existing film). The final clearance check is the
       guarantee: whatever branch arithmetic produced, a penetrating candidate falls back to the contact
       curl, so intent can never push a finger through a prop. */
    float amt = amount < 0.0f ? 0.0f : (amount > 1.0f ? 1.0f : amount);
    float want = amt * GRASP_POSE_CURL;
    if (amt <= 0.001f) return grasp_solve_curl(cols, ncols, handM, knuckle, thumb_yaw, len_scale, radius);
    if (!cols || ncols <= 0) return want;
    float s = hand_scale(handM);
    float cl0 = digit_clearance(cols, ncols, handM, knuckle, thumb_yaw, len_scale, s, radius, 0.0f);
    if (cl0 > 0.05f) return want;    /* free air: the pose curls, nothing to feel */
    float ccon = grasp_solve_curl(cols, ncols, handM, knuckle, thumb_yaw, len_scale, radius);
    float clq = digit_clearance(cols, ncols, handM, knuckle, thumb_yaw, len_scale, s, radius, GRASP_MAX_CURL * 0.3f);
    float cand;
    if (clq < cl0)                    /* wrapping: stop at first contact, never past it */
        cand = ccon > 0.0f ? (want < ccon ? want : ccon) : want;
    else                              /* resting: never below the smallest feasible curl */
        cand = want > ccon ? want : ccon;
    if (cand > GRASP_MAX_CURL) cand = GRASP_MAX_CURL;
    if (digit_clearance(cols, ncols, handM, knuckle, thumb_yaw, len_scale, s, radius, cand) < -0.0015f)
        cand = ccon;
    return cand;
}

/* ------------------------------------------------------------------ meshes + draw */

void grasp_build_segments(Mesh *prox, Mesh *dist, float s, uint8_t r, uint8_t g, uint8_t b)
{
    mesh_init(prox);
    mesh_init(dist);
    mk_rbox(prox, v3(0, -GRASP_LEN1 * s * 0.5f, 0), v3(0.0115f * s, GRASP_LEN1 * s * 0.5f, GRASP_FINGER_R * s),
            GRASP_SEG_R * s, 5, r, g, b);
    mk_rbox(dist, v3(0, -GRASP_LEN2 * s * 0.5f, 0), v3(0.0105f * s, GRASP_LEN2 * s * 0.5f, 0.0125f * s),
            GRASP_SEG_R * s, 5, r, g, b);
}

void grasp_draw_hand(Frame *fr, Cam *cam, const Mesh *prox, const Mesh *dist, M4 handM, int sd, float s,
                     float intent)
{
    static int no_grasp = -1, dbg = -1;
    static float pose_env = -1.0f;
    if (no_grasp < 0) no_grasp = getenv("WU_NO_GRASP") ? 1 : 0;
    if (dbg < 0) dbg = getenv("WU_GRASP_DEBUG") ? 1 : 0;
    if (pose_env < 0.0f) {
        const char *e = getenv("WU_GRASP_POSE");
        pose_env = e ? strtof(e, NULL) : -1.0f;
    }
    float amt = pose_env >= 0.0f ? pose_env : intent;
    /* knuckle line at the mitt's end edge: mitt centre y -(0.4992+0.070) with half-height 0.082 puts its
       end edge at -0.6512 (x s); knuckles sit just inside it so the digits grow out of the mitt, not
       off a separate palm that would read as a second hand. */
    static const float fx[4] = { -0.048f, -0.016f, 0.016f, 0.048f };
    static const float fls[4] = { 0.90f, 1.00f, 1.06f, 0.84f };
    float curls[5] = { 0, 0, 0, 0, 0 };
    for (int d = 0; d < 5; ++d) {
        V3 kn;
        float yaw = 0.0f, ls;
        if (d < 4) {
            kn = v3(fx[d] * s, -0.638f * s, 0.012f * s);
            ls = fls[d];
        } else {
            kn = v3((float)-sd * 0.058f * s, -0.578f * s, 0.028f * s);
            yaw = (float)-sd * GRASP_THUMB_F;
            ls = GRASP_THUMB_F;
        }
        float curl = 0.0f;
        if (!no_grasp) {
            V3 wk = m4_point(handM, kn);
            float near = GRASP_INF;
            for (int k = 0; k < g_ncols; ++k) {
                float dd = grasp_sdf(&g_cols[k], wk);
                if (dd < near) near = dd;
            }
            if (amt > 0.001f)
                curl = grasp_solve_curl_pose(g_cols, g_ncols, handM, kn, yaw, ls, GRASP_FINGER_R * s, amt);
            else if (g_ncols > 0 && near < 0.45f)
                curl = grasp_solve_curl(g_cols, g_ncols, handM, kn, yaw, ls, GRASP_FINGER_R * s);
        }
        curls[d] = curl;
        M4 s1, s2;
        finger_mats(handM, kn, yaw, ls, s, curl, &s1, &s2);
        draw_mesh_deferred(fr, cam, (Mesh *)prox, s1, 0);
        draw_mesh_deferred(fr, cam, (Mesh *)dist, s2, 0);
    }
    if (dbg)
        fprintf(stderr, "grasp sd %d curls %.2f %.2f %.2f %.2f thumb %.2f\n", sd,
                (double)curls[0], (double)curls[1], (double)curls[2], (double)curls[3], (double)curls[4]);
}
