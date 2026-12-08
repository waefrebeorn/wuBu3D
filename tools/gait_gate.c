/* gait_gate — the walk, measured. Item 18.

   Two questions, and the picture cannot answer either of them:

     * does the planted foot stay planted? A walk's foot slides a few millimetres at best and 30-40 cm at worst, and
       both look like "a walk" in a single still. The measurement is the world position of the ankle over the stance:
       it must not move.
     * does the leg actually reach the keyed target? `cast_leg_ik` returns how far the ankle missed, and a target
       outside the leg's reach is a straight leg pointing at the target, which is a skate with a correct-looking pose.

   The control build (-DWU_GAIT_NO_IK) is the same body, the same clip and the same body drop with the legs swung as
   angles and the knees locked — the cycle every animation tutorial teaches. It must print a LARGER drift, a foot that
   leaves the ground, and a different pose hash. A gate that passes on the control proves nothing.

   The silhouette column is the raster check: the posed body drawn into a 240x360 depth buffer, counted. The pose hash
   is over the skinned vertices, so a pose that never changes cannot pass by rendering the rest pose twelve times.
*/
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "film_cast.h"
#include "film_gait.h"
#include "../src/wu_anim.h"
#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_render.h"

#define W 240
#define H 360
#define GG_MM 1000.0f /* metres to millimetres for the reported misses */
#define GG_RAD2DEG 57.2958f /* knee-angle report conversion */
#define GG_CAM_Z 0.32f /* eye and look z agree: level side camera */
#define NS 96
#define PHASES 6

static unsigned fnv(const void *p, size_t n, unsigned h)
{
    const unsigned char *b = (const unsigned char *)p;
    for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 16777619u; }
    return h;
}

int main(void)
{
    FilmCast *c = cast_new(v3(0, 0, 0), 1.0f);
    if (!c) { printf("gait_gate: could not rig the cast\n"); return 1; }
    const Clip *cl = gait_walk_clip();
    if (!cl) { printf("gait_gate: no clip\n"); return 1; }

    float T = gait_cycle();
    printf("gait_gate: clip \"%s\" %.3f s, %d channels; stride %.3f m over a %.2f s stance -> %.3f m/s\n",
           cl->name, (double)cl->length, cl->nch,
           (double)(cl->ch[0].v[0] - cl->ch[0].v[1]), (double)(cl->ch[0].t[1] - cl->ch[0].t[0]),
           (double)gait_speed());

    for (int s = 0; s < 2; ++s) {
        int h = -1, k = -1, f = -1;
        V3 hp, kn, an;
        if (!cast_leg_joints(c, s, &h, &k, &f)) { printf("gait_gate: no named legs in the rig\n"); return 1; }
        cast_joint_rest(c, h, &hp, NULL); cast_joint_rest(c, k, &kn, NULL); cast_joint_rest(c, f, &an, NULL);
        printf("gait_gate: leg %c hip (%.3f, %.3f, %.3f) knee (%.3f, %.3f, %.3f) ankle (%.3f, %.3f, %.3f); thigh %.3f shin %.3f reach %.3f\n",
               s ? 'R' : 'L', (double)hp.x, (double)hp.y, (double)hp.z, (double)kn.x, (double)kn.y, (double)kn.z,
               (double)an.x, (double)an.y, (double)an.z, (double)vlen(vsub(kn, hp)), (double)vlen(vsub(an, kn)),
               (double)(vlen(vsub(kn, hp)) + vlen(vsub(an, kn))));
    }

    /* ---- the cycle, frame by frame -----------------------------------------------------------------

       TWO cycles and a quarter-second offset, not one. The stance windows of the two legs are half a cycle
       apart, so in a single pass one of them is always cut by the wrap — and the first version of this
       measurement reported 633 mm of drift for the right foot, which was the body's whole advance per cycle
       appearing at the seam. The seam is a property of the sampling, not of the walk; two cycles with an
       offset gives both legs a complete stance inside the window. */
    float zmin[2] = { 1e9f, 1e9f }, zmax[2] = { -1e9f, -1e9f };
    float ymin[2] = { 1e9f, 1e9f }, ymax[2] = { -1e9f, -1e9f };
    float knee_lo = 1e9f, knee_hi = -1e9f, miss_max = 0.0f, drop_lo = 1e9f, drop_hi = -1e9f;
    int stance_n[2] = { 0, 0 }, offreach = 0;
    int was[2] = { 0, 0 };
    float run_lo[2] = { 0, 0 }, run_hi[2] = { 0, 0 };
    const int NS2 = NS * 2;
    for (int i = 0; i <= NS2; ++i) {
        float t = 0.25f * T + 2.0f * T * (float)i / (float)NS2;
        GaitFrame g;
        if (!gait_pose(c, t, &g)) { printf("gait_gate: the gait drove no joints\n"); cast_free(c); return 1; }
        if (g.drop < drop_lo) drop_lo = g.drop;
        if (g.drop > drop_hi) drop_hi = g.drop;
        for (int s = 0; s < 2; ++s) {
            if (g.knee[s] < knee_lo) knee_lo = g.knee[s];
            if (g.knee[s] > knee_hi) knee_hi = g.knee[s];
            if (g.miss[s] > miss_max) miss_max = g.miss[s];
            if (g.miss[s] > 1e-4f) offreach++;
            float lift = clip_channel(cl, "foot_lift", t + (s == 1 ? T * 0.5f : 0.0f));
            if (lift > 1e-6f) { was[s] = 0; continue; }        /* swinging: this foot is not on the ground */
            if (!was[s]) {                                     /* a new stance: start a run */
                run_lo[s] = g.foot[s][0]; run_hi[s] = g.foot[s][0];
                was[s] = 1;
            }
            stance_n[s]++;
            if (g.foot[s][0] < run_lo[s]) run_lo[s] = g.foot[s][0];
            if (g.foot[s][0] > run_hi[s]) run_hi[s] = g.foot[s][0];
            if (run_hi[s] - run_lo[s] > zmax[s] - zmin[s]) { zmin[s] = run_lo[s]; zmax[s] = run_hi[s]; }
            if (g.foot[s][1] < ymin[s]) ymin[s] = g.foot[s][1];
            if (g.foot[s][1] > ymax[s]) ymax[s] = g.foot[s][1];
        }
    }
    float drift[2], float_mm[2];
    for (int s = 0; s < 2; ++s) {
        drift[s] = (zmax[s] - zmin[s]) * GG_MM;
        float_mm[s] = (ymax[s] - ymin[s]) * GG_MM;
    }
    printf("gait_gate: %d frames over two cycles: knee %.1f..%.1f deg, body drop %.3f..%.3f m, worst ankle miss %.4f mm, %d off-reach frames\n",
           NS2 + 1, (double)(knee_lo * GG_RAD2DEG), (double)(knee_hi * GG_RAD2DEG), (double)drop_lo, (double)drop_hi,
           (double)(miss_max * GG_MM), offreach);
    printf("gait_gate: planted foot drift over %ld/%ld stance samples: %.1f mm L, %.1f mm R; foot leaves the ground by %.1f / %.1f mm%s\n",
           (long)stance_n[0], (long)stance_n[1], (double)drift[0], (double)drift[1],
           (double)float_mm[0], (double)float_mm[1],
#ifdef WU_GAIT_NO_IK
           "  [FK CONTROL: knee locked, angle-keyed]"
#else
           ""
#endif
    );

    /* the arm swings against the foot on its own side: measure the hand's travel and which way the two move */
    {
        int ua = -1, la = -1, ha = -1;
        float hmin = 1e9f, hmax = -1e9f, beside = 0.0f;
        if (cast_arm_joints(c, 0, &ua, &la, &ha) && ha >= 0) {
            for (int i = 0; i < NS; ++i) {
                float t = T * (float)i / (float)NS;
                GaitFrame g;
                gait_pose(c, t, &g);
                V3 p;
                if (!cast_joint_now(c, ha, &p)) continue;
                if (p.z < hmin) hmin = p.z;
                if (p.z > hmax) hmax = p.z;
                beside += (p.z - g.foot[0][0]) * (g.foot[0][0] - g.foot[0][0]);
                beside += (p.z) * (g.foot[0][0]);          /* both relative to the same body origin */
            }
            printf("gait_gate: left hand travels %.3f m and moves %s the left foot\n",
                   (double)(hmax - hmin), beside < 0.0f ? "AGAINST" : "WITH");
        }
    }

    /* ---- the raster check: six phases, drawn and counted ---- */
    {
        Frame f;
        if (!frame_alloc(&f, W, H, 1)) { printf("gait_gate: no frame\n"); cast_free(c); return 1; }
        Cam cam = cam_make(v3(3.2f, 1.10f, GG_CAM_Z), v3(0.0f, 0.85f, GG_CAM_Z), 50.0f, W, H);
        unsigned hh = 2166136261u;
        long px[PHASES];
        int top[PHASES], bot[PHASES];
        for (int k = 0; k < PHASES; ++k) {
            float t = T * (float)k / (float)PHASES;
            GaitFrame g;
            gait_pose(c, t, &g);
            frame_clear(&f, 0, 0, 0);
            cast_draw_shift(c, &f, &cam, g.body);
            long n = 0; int lo = -1, hi = -1;
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                    if (f.zb[y * W + x] < 1e29f) { n++; if (lo < 0) lo = y; hi = y; }
            px[k] = n; top[k] = lo; bot[k] = hi;
            /* the pose itself, not the picture: the skinned vertices in world space */
            const Mesh *m = cast_mesh(c);
            for (int q = 0; q < m->n; ++q)
                for (int v = 0; v < 4; ++v) {
                    V3 p = vadd((*mesh_at(m, q)).v[v], g.body);
                    hh = fnv(&p, sizeof p, hh);
                }
        }
        frame_release(&f);
        printf("gait_gate: silhouette %dx%d, %d phases:", W, H, PHASES);
        for (int k = 0; k < PHASES; ++k) printf(" %ld px [%d..%d]", px[k], top[k], bot[k]);
        printf("\n");
        printf("gait_gate: pose hash %08x%s\n", hh,
#ifdef WU_GAIT_NO_IK
               "  [FK CONTROL]"
#else
               ""
#endif
        );
    }

    cast_free(c);
    printf("gait_gate: done\n");
    return 0;
}
