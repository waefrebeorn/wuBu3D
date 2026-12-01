/* wu_test_plan_35 — the sampling plan: which frames a gate is allowed to look at.

   vis_gate chose six frames per film by index -- i * total / 6 + total / 12 -- which is a property of the FILM's
   length and nothing else. On the four reels those six indices landed in 24 of the fleet's 67 shots, never once in
   shot 0, so 43 shots were never measured while the gate printed PASS on the strength of the 24 it happened to hit.

   The plan comes out of the cut now, and this file is the arithmetic's own gate: every shot with a frame is named,
   every planned frame really belongs to the shot it was planned for (decided by cut_index_at, the same function the
   renderer calls), both ends of a shot are sampled, a shot too short to contain a frame is skipped rather than
   invented, and the plan is strictly increasing. */
#include "wu_tests.h"

void wu_test_plan_35(void)
{
    const float fps = 30.0f;
    WuCut *cut = cut_new(8);
    if (!cut) { CHECK(0, "plan: cut_new failed"); return; }

    /* A film shaped like the real ones: a long opening, a short cut, a long walk, a closing medium. */
    cut_add(cut, 4.0f, 1);      /* shot 0: frames 0..119 */
    cut_add(cut, 0.5f, 1);      /* shot 1: frames 120..134 */
    cut_add(cut, 8.0f, 1);      /* shot 2: frames 135..374 */
    cut_add(cut, 1.0f, 1);      /* shot 3: frames 375..404 */
    const int ns = cut_count(cut);
    CHECK(ns == 4, "plan: the test cut has four shots -> %d", ns);

    /* THE DEFECT, MEASURED ON THIS CUT. Six uniform indices, the sampler this gate used to be. */
    {
        const int total = (int)(cut_total(cut) * fps + 0.5f);
        int named[8] = {0}, nd = 0;
        for (int i = 0; i < 6; ++i) {
            int f = i * total / 6 + total / 12;
            int s = cut_index_at(cut, (float)f / fps);
            if (s >= 0 && s < 8 && !named[s]) { named[s] = 1; nd++; }
        }
        CHECK(nd < ns && !named[1] && !named[3],
              "plan: the six-index sampler never looks at two of four shots -> %d of %d named, shot 1 %s, shot 3 %s",
              nd, ns, named[1] ? "hit" : "missed", named[3] ? "hit" : "missed");
    }

    /* THE PLAN. Three samples per shot, both ends included. */
    int plan[64];
    int n = cut_plan(cut, fps, 3, plan, 64);
    CHECK(n == 12, "plan: 3 samples x 4 shots -> %d samples", n);
    CHECK(n == 12 && plan[0] == 0 && plan[2] == 119 && plan[3] == 120 && plan[11] == 404,
          "plan: shot 0 spans 0..119 and the last sample is 404 -> %d..%d then %d, last %d",
          plan[0], plan[2], plan[3], plan[11]);

    /* EVERY SAMPLE BELONGS TO THE SHOT IT WAS PLANNED FOR. The renderer decides "which shot is this" with
       cut_index_at, so a sample whose index disagreed would measure one shot and be filed under another. */
    {
        int bad = 0, prev = -1;
        for (int k = 0; k < n; ++k) {
            int s = cut_index_at(cut, (float)plan[k] / fps);
            if (s < prev || s < 0) bad++;
            prev = s;
            if (k > 0 && plan[k] <= plan[k - 1]) bad++;
        }
        CHECK(bad == 0, "plan: every sample is in the shot it was planned for, in order -> %d disagreements", bad);
    }

    /* THE ENDS ARE IN IT. A camera that only comes right at the end of a dolly is still seen. */
    {
        int f0 = cut_shot_first(cut, fps, 0), n0 = cut_shot_frames(cut, fps, 0);
        int f2 = cut_shot_first(cut, fps, 2), n2 = cut_shot_frames(cut, fps, 2);
        CHECK(f0 == 0 && n0 == 120, "plan: shot 0 is frames 0..119 -> first %d, %d frames", f0, n0);
        CHECK(f2 == 135 && n2 == 240, "plan: shot 2 is frames 135..374 -> first %d, %d frames", f2, n2);
        CHECK(plan[0] == f0 && plan[2] == f0 + n0 - 1 && plan[6] == f2 && plan[8] == f2 + n2 - 1,
              "plan: shots 0 and 2 are sampled at their first AND last frames -> %d..%d, %d..%d (want %d..%d, %d..%d)",
              plan[0], plan[2], plan[6], plan[8], f0, f0 + n0 - 1, f2, f2 + n2 - 1);
    }

    /* EVERY FRAME, IN ORDER, when a caller asks for more samples than the shot has. */
    {
        static int all[512];
        int na = cut_plan(cut, fps, 1000, all, 512);
        CHECK(na == 405, "plan: more samples than frames yields the frames themselves -> %d (want 405)", na);
        CHECK(na == 405 && all[0] == 0 && all[119] == 119 && all[120] == 120 && all[404] == 404,
              "plan: the frame list runs 0..404 without a hole -> 0=%d 119=%d 120=%d 404=%d",
              all[0], all[119], all[120], all[404]);
    }

    /* ONE SAMPLE LANDS MID-SHOT: not the first frame, which is where a shot is least itself. */
    {
        int one[16];
        int n1 = cut_plan(cut, fps, 1, one, 16);
        int nf0 = cut_shot_frames(cut, fps, 0);
        CHECK(n1 == 4 && one[0] == nf0 / 2,
              "plan: one sample per shot lands mid-shot -> %d samples, first at %d (want %d)", n1, one[0], nf0 / 2);
    }

    /* A SHOT SHORTER THAN A FRAME. Its interval contains no frame instant, so it has no frame -- and a plan that
       invented one would sample a frame the renderer assigns to a neighbour. */
    {
        WuCut *tiny = cut_new(4);
        if (tiny) {
            cut_add(tiny, 1.017f, 1);   /* 30.51 frames long: the next shot starts off the frame grid */
            cut_add(tiny, 0.001f, 1);   /* 0.03 of a frame: covers no frame instant at all */
            cut_add(tiny, 1.0f, 1);
            int tp[16];
            int tn = cut_plan(tiny, fps, 3, tp, 16);
            CHECK(cut_shot_first(tiny, fps, 1) == -1 && cut_shot_frames(tiny, fps, 1) == 0,
                  "plan: a 0.001 s shot covers no frame -> first %d, %d frames",
                  cut_shot_first(tiny, fps, 1), cut_shot_frames(tiny, fps, 1));
            CHECK(tn == 6, "plan: the frameless shot is skipped, the other two are sampled -> %d samples (want 6)", tn);
            int leak = 0;
            for (int k = 0; k < tn; ++k) if (cut_index_at(tiny, (float)tp[k] / fps) == 1) leak++;
            CHECK(leak == 0, "plan: no sample is filed under the frameless shot -> %d", leak);
            cut_free(tiny);
        }
    }

    /* REFUSALS. */
    {
        int out[4];
        CHECK(cut_plan(NULL, fps, 3, out, 4) == -1, "plan: no cut is refused -> -1");
        CHECK(cut_plan(cut, 0.0f, 3, out, 4) == -1, "plan: zero fps is refused -> -1");
        CHECK(cut_plan(cut, fps, 0, out, 4) == -1, "plan: zero samples per shot is refused -> -1");
        CHECK(cut_plan(cut, fps, 3, NULL, 4) == -1, "plan: no output buffer is refused -> -1");
        CHECK(cut_shot_first(cut, fps, 99) == -1 && cut_shot_frames(cut, fps, -1) == 0,
              "plan: a shot that does not exist has no frame -> first %d, %d frames",
              cut_shot_first(cut, fps, 99), cut_shot_frames(cut, fps, -1));
        CHECK(cut_plan(cut, fps, 3, out, 2) == 2, "plan: a short buffer is filled and counted, not overrun -> %d", 2);
    }

    cut_free(cut);
}
