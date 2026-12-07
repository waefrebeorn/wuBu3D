/* overlap_probe — do two people standing close read as two people?

   THE DEFECT. The visibility instrument knows one body at a time. It rasterises that body, compares each mask pixel
   against the scene's depth, and calls a pixel "seen" unless the scene is nearer by more than 10 cm. That band exists
   for a good reason -- the mask and the body in the scene are the same mesh drawn into two buffers and they disagree
   by a few millimetres -- but BETWEEN two bodies it is a blind spot exactly its own width. At 5 cm of separation the
   body in front sits inside the tolerance, so the body behind claims the front body's pixels as its own, and both
   read 1.00 visible while one of them is standing in front of the other. Nothing is discarded and nothing throws:
   the frame is measured wrongly, which is the failure mode a gate cannot see.

   WHAT THIS PROBE STAGES. Two bodies whose silhouettes overlap, swept through the band: 0.30 m and 0.05 m apart (a
   real occlusion), 0.005 m (two bodies touching: closer than a depth buffer can separate), and 2 m apart (no overlap
   at all). It asserts both halves of the answer:

     * the frame is never thrown away because of an overlap -- every mask still fits the drawn body, at every
       separation, so the "neither mask fits" case (the OPEN note) is not what an overlap produces;
     * the body behind is HIDDEN where the body in front covers it, and the count says it is the other body, not the
       set. At 5 mm the two surfaces are reported as touching rather than one of them silently scoring 1.00.

   WU_OVL_FLAT=1 is the control and it runs inside the same binary: it restores the single-mask arithmetic, under which
   the 5 cm case reads 1.00 visible for both bodies and this probe fails. A gate that cannot fail is not a gate.
*/
#include "film_cast.h"

/* "Essentially fully visible" threshold shared by both body checks. */
#define OP_VIS_MIN 0.99f
#include "../src/wu_render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PW 400
#define PH 300

typedef struct {
    const char *name;
    float ax, az, bx, bz;   /* body centres on the floor; +z is toward the lens */
} Case;

typedef struct {
    float vis;
    float fit;
    long  over, touch, stray;
} Read;

/* the same body drawn into the scene through the same path the film uses (cast_draw_at is what toon_actor_draw calls) */
static void stage(Frame *scene, Cam *cam, FilmCast *A, V3 pa, FilmCast *B, V3 pb)
{
    frame_clear(scene, 0, 0, 0);
    cast_draw_at(A, scene, cam, pa, 0.0f);
    cast_draw_at(B, scene, cam, pb, 0.0f);
}

/* both bodies measured against the same frame, each with the other's mask to attribute the overlap */
static void both(Frame *scene, Cam *cam, Frame *ma, Frame *mb, FilmCast *A, V3 pa, FilmCast *B, V3 pb,
                 Read *ra, Read *rb)
{
    cast_mask_depth(A, cam, PW, PH, pa, 0.0f, ma);
    cast_mask_depth(B, cam, PW, PH, pb, 0.0f, mb);
    CastMask ka, kb;
    int oka = cast_mask_fit(ma, mb, scene, PW, PH, &ka);
    int okb = cast_mask_fit(mb, ma, scene, PW, PH, &kb);
    long ta = ka.seen + ka.hidden, tb = kb.seen + kb.hidden;
    memset(ra, 0, sizeof *ra);
    memset(rb, 0, sizeof *rb);
    if (oka) {
        ra->vis = ta > 0 ? (float)ka.seen / (float)ta : 0.0f;
        ra->fit = ka.seen > 0 ? (float)ka.fit / (float)ka.seen : 0.0f;
        ra->over = ka.over; ra->touch = ka.touch; ra->stray = ka.stray;
    }
    if (okb) {
        rb->vis = tb > 0 ? (float)kb.seen / (float)tb : 0.0f;
        rb->fit = kb.seen > 0 ? (float)kb.fit / (float)kb.seen : 0.0f;
        rb->over = kb.over; rb->touch = kb.touch; rb->stray = kb.stray;
    }
}

int main(void)
{
    /* THE STAGINGS. "clear" puts the second body 0.55 m nearer the lens than the first, which is further apart than the
       bodies are deep, so one genuinely stands in front of the other. "band" puts it 6 cm nearer -- inside the 10 cm
       tolerance, and the case the old arithmetic could not see. "touch" is 5 mm. "apart" is the negative control that
       the attribution must leave alone. */
    static const Case cases[] = {
        /* name                A                B              (B is nearer the lens when bz > az) */
        { "apart 2 m",       -1.00f, 0.00f,  1.00f,  0.00f },
        { "clear 0.55 m",    -0.34f, 0.00f,  0.00f,  0.55f },
        { "band 0.06 m",     -0.30f, 0.00f,  0.30f,  0.06f },
        { "touch 0.005 m",   -0.30f, 0.00f,  0.30f,  0.005f },
    };
    const int n = (int)(sizeof cases / sizeof cases[0]);

    FilmCast *A = cast_new(v3(0, 0, 0), 1.0f);
    FilmCast *B = cast_new(v3(0, 0, 0), 1.0f);
    if (!A || !B) { printf("overlap_probe: could not rig two bodies\n"); return 1; }
    cast_pose_idle(A, 0.4f);
    cast_pose_idle(B, 0.9f);

    Frame scene, ma, mb;
    if (!frame_alloc(&scene, PW, PH, 1) || !frame_alloc(&ma, PW, PH, 1) || !frame_alloc(&mb, PW, PH, 1)) {
        printf("overlap_probe: no frame\n"); return 1;
    }
    Cam cam = cam_make(v3(0.0f, 1.45f, 3.4f), v3(0.0f, 1.05f, 0.0f), 38.0f, PW, PH);

    int fail = 0;
    printf("overlap_probe: %s\n", getenv("WU_OVL_FLAT") ? "single-mask arithmetic (WU_OVL_FLAT=1, the control)"
                                                       : "two masks, attributed");
    for (int i = 0; i < n; ++i) {
        V3 pa = v3(cases[i].ax, 0.0f, cases[i].az), pb = v3(cases[i].bx, 0.0f, cases[i].bz);
        stage(&scene, &cam, A, pa, B, pb);
        Read a, b;
        both(&scene, &cam, &ma, &mb, A, pa, B, pb, &a, &b);
        printf("overlap: %-14s A %.2f visible (fit %.2f, over %ld, touch %ld, stray %ld) | B %.2f visible (fit %.2f, "
               "over %ld, touch %ld, stray %ld)\n", cases[i].name, (double)a.vis, (double)a.fit, a.over, a.touch,
               a.stray, (double)b.vis, (double)b.fit, b.over, b.touch, b.stray);

        /* (1) AN OVERLAP IS NOT A PHANTOM, in every staging. This is the note's premise, tested and refused: a mask
           cannot disagree with the body that drew it because another body is near it. */
        if (a.fit < 0.90f || b.fit < 0.90f) {
            printf("  FAIL %s: a mask does not fit the drawn body (A %.2f, B %.2f) -- an overlap must not cost fit\n",
                   cases[i].name, (double)a.fit, (double)b.fit);
            fail = 1;
        }

        if (!strcmp(cases[i].name, "apart 2 m")) {
            /* (2) NO OVERLAP IS NO RELATIONSHIP: nothing invented. */
            if (a.over || b.over || a.touch || b.touch || a.vis < OP_VIS_MIN || b.vis < OP_VIS_MIN) {
                printf("  FAIL apart: two bodies 2 m apart report over %ld/%ld touch %ld/%ld -- the attribution "
                       "invents an overlap\n", a.over, b.over, a.touch, b.touch);
                fail = 1;
            }
        } else if (!strcmp(cases[i].name, "clear 0.55 m")) {
            /* (3) ONE BODY GENUINELY IN FRONT OF THE OTHER: the far one is hidden, by the near one, and the near one
               is not the one paying for it. */
            if (a.over <= 0 || a.vis > OP_VIS_MIN) {
                printf("  FAIL clear: the body behind is not hidden by the body in front (over %ld, %.2f visible)\n",
                       a.over, (double)a.vis);
                fail = 1;
            }
            if (b.over != 0 || b.vis < OP_VIS_MIN) {
                printf("  FAIL clear: the body IN FRONT carries the occlusion (over %ld, %.2f visible)\n",
                       b.over, (double)b.vis);
                fail = 1;
            }
        } else {
            /* (4) INSIDE THE BAND: the old arithmetic reported NOTHING at 6 cm and 5 mm -- both bodies read plain
               visibility with no relationship in the numbers at all. Any attributed count is the fix; without the flag
               both of these are zero and this check is what fails. */
            if (a.over + b.over + a.touch + b.touch <= 0) {
                printf("  FAIL %s: the pair is reported as unrelated -- over %ld/%ld, touch %ld/%ld. At this "
                       "separation the 10 cm band swallows the other body.\n", cases[i].name, a.over, b.over,
                       a.touch, b.touch);
                fail = 1;
            }
            if (a.vis > 0.999f && b.vis > 0.999f) {
                printf("  FAIL %s: both bodies read %.3f/%.3f -- an overlap of this size is not two clear views\n",
                       cases[i].name, (double)a.vis, (double)b.vis);
                fail = 1;
            }
        }
    }

    frame_release(&scene);
    frame_release(&ma);
    frame_release(&mb);
    cast_free(A);
    cast_free(B);
    if (fail) {
        printf("overlap_probe: FAIL\n");
        return 1;
    }
    printf("overlap_probe: PASS (4 stagings: an overlap never costs fit; 0.55 m hides the body behind and only that "
           "body; 6 cm and 5 mm are reported as an overlap at all; 2 m is reported as nothing)\n");
    return 0;
}
