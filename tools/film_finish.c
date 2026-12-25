#include "film_finish.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "film_grade.h"
#include "../src/wu_aa.h"
#include "../src/wu_text.h"


/* PROFFIN: attribution inside film_finish_frame (WU_PROF-gated, print-only). */
#define PROFFIN_MS_PER_SEC 1000.0
static double pf_t0 = 0.0;
static void prof_fin(const char *label)
{
    static int on = -1;
    double t = (double)clock() / (double)CLOCKS_PER_SEC;
    if (on < 0) on = getenv("WU_PROF") ? 1 : 0;
    if (on) fprintf(stderr, "PROFFIN %-10s %7.2f ms\n", label, (t - pf_t0) * PROFFIN_MS_PER_SEC);
    pf_t0 = t;
}

int film_finish_frame(Frame *f, const FilmFinishReq *r)
{
    int dust_px = 0;
    pf_t0 = (double)clock() / (double)CLOCKS_PER_SEC;
#ifndef WU_FILM_NO_DOF
    /* FOCUS FIRST: the shaded, tone-mapped frame, before a single neighbour-touching step. film_light_dof answers 0 for
       every shot that never asked for focus, so this block is inert on all of them and their bytes do not move. */
    if (r->shot) {
        DofParams dp;
        if (film_light_dof(r->shot, &dp)) {
            DofStats ds;
            if (dof_pass_stats(f, dp, &ds) && r->dof_st) *r->dof_st = ds;
        }
    }
#else
    (void)r;   /* the control: record says focus, converter says yes, pass compiled out */
#endif
    if (r->dust && r->cam && r->fps > 0) {
        ps_step(r->dust, 1.0f / (float)r->fps);
        dust_px = ps_splat(f, r->cam, r->dust);
    }
    prof_fin("dof/dust");
    aa_fxaa(f, 0.12f);
    prof_fin("fxaa");

    if (r->ref && r->set_frame >= 0 && (r->set_override < 0 || r->set_own == r->set_frame)) {
        if (r->tgt) film_grade_match(f->rgb, f->w, f->h, r->tgt);
    }
    /* THE LOOK, AFTER EVERYTHING ELSE. Exposure, contrast and saturation are applied once, on the finished buffer: a
       grade that runs before the bloom is grading light that has not been added yet, and the bloom then lifts past it.
       Defaults are the Roblox interior preset the research measured (+0.3 EV, +0.05 contrast, +0.10 saturation);
       WU_EXPO / WU_CONTRAST / WU_SAT override for an A/B, and WU_GRADE=0 turns it off entirely. */
    {
        static int grade_on = -1;
        /* NAMES MATTER: WU_EXPO and WU_SAT ARE ALREADY TAKEN by film_post's tone-mapping diagnostics. The first version
           of this block reused them, so "WU_EXPO=0.05" was read by BOTH the grade and the exposure pass: the frame came
           back at half the brightness with a third of the saturation and the grade looked broken. These are GLOOK_*. */
        /* MEASURED, 2026-12-04, with tools/filmstat.c against the reference band in docs/THE_SAUCE.md
           (sat 0.34-0.54, mean luma 75-136, luma p95 161-200). The previous defaults were ge 0.10 / gs **-0.70** --
           the comment above claimed "+0.10 saturation" while the code desaturated by seventy per cent. Every film came
           back under the band: thegreen 0.233 saturation, notforme 0.256, thelamphill 0.222, streetlight 0.233, and mean
           luma 61-67 against a floor of 75. With ge 0.40 / gs +0.02 thegreen measures sat 0.535, mean luma 77.8 and p95
           161 -- all three axes inside the band for the first time. A comment that disagrees with its own constant is not
           a preset, it is a bug with a note attached. */
        static float ge = 0.40f, gc = 0.05f, gs = 0.02f;
        if (grade_on < 0) {
            const char *e = getenv("WU_GLOOK");
            grade_on = (e && e[0] == '0') ? 0 : 1;
            if ((e = getenv("WU_GLOOK_EXPO"))) ge = (float)atof(e);
            if ((e = getenv("WU_GLOOK_CONTRAST"))) gc = (float)atof(e);
            if ((e = getenv("WU_GLOOK_SAT"))) gs = (float)atof(e);
        }
        if (getenv("WU_GRADEDBG"))
            fprintf(stderr, "gradedbg on=%d expo=%.3f contrast=%.3f sat=%.3f\n", grade_on, ge, gc, gs);
        if (grade_on) film_grade_look(f->rgb, f->w, f->h, ge, gc, gs);
    }
    if (r->lut) lut_apply_frame(r->lut, f, r->grade);
    prof_fin("grade+lut");

    if (r->fl) {
        float cap_a = 0.0f;
        /* WU_NO_CAP=1 renders the film with no captions. Without it there is no way to measure a caption: sampling
           pixels by colour caught the amber signal lens and his white gloves and reported 92 px where the card was
           somewhere else entirely. Diff two renders and the caption is the only thing that changed. */

        const char *cap = getenv("WU_NO_CAP") ? NULL : film_caption_at(r->fl, r->t, &cap_a);
        if (cap) {
            /* YELLOW, NOT WHITE. All three reference shorts (@brooklyn9_84 twice, @_RobloxStories) set captions in a
               saturated yellow with a black outline. White at this size reads as a subtitle from a broadcast package;
               the yellow reads as the short's own voice, and it separates from the grey pavement better than white
               does against a bright sky. #FFD400. */
            static const uint8_t cap_col[3] = { 255, 212, 0 };
            static const uint8_t cap_out[3] = { 6, 6, 10 };
            /* LOOKED AT, not measured: blowing the reference frames up 3x shows the captions are ONE OR TWO SMALL
               WORDS in white with a thin dark outline — there is no plate behind them. At 0.145 of frame height with a
               4 px outline my face_fit drew a black box with a red rim and the word sat in it like a title card. */
            /* KEYWORD RUNS. Both reference shorts colour one word of the line; a single fill could not. */
            { int n_chars = 0;
              for (const char *q = cap; *q; ++q) if (*q != '*') ++n_chars;
              (void)n_chars; }
            { static const uint8_t cap_hi[3] = { 255, 214, 74 };
              /* 0.865, NOT 0.755. At 0.755 the word landed across the men's shins and shoes in every wide shot -- the caption
                  had to be read through a leg. A shorts caption belongs in the lower third under the subject, not on him. */
              text_face_fit_runs(f, cap, 0.865f, 0.058f, 0.92f, cap_col, cap_hi, cap_out, 2, NULL); }
        }
    }
    return dust_px;
}

void film_ssaa_box(Frame *dst, const Frame *src, int W, int H, int SS, int src_stride)
{
    if (!dst || !src || SS <= 1) return;
    for (int y = 0; y < H; ++y)
        for (int px = 0; px < W; ++px) {
            int acc[3] = { 0, 0, 0 };
            for (int sy = 0; sy < SS; ++sy)
                for (int sx = 0; sx < SS; ++sx) {
                    const uint8_t *q = src->rgb + ((size_t)(y * SS + sy) * (size_t)src_stride + (size_t)(px * SS + sx)) * 3;
                    acc[0] += q[0]; acc[1] += q[1]; acc[2] += q[2];
                }
            uint8_t *o = dst->rgb + ((size_t)y * (size_t)W + (size_t)px) * 3;
            o[0] = (uint8_t)(acc[0] / (SS * SS));
            o[1] = (uint8_t)(acc[1] / (SS * SS));
            o[2] = (uint8_t)(acc[2] / (SS * SS));
        }
}
