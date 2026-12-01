#include "film_finish.h"
#include "film_grade.h"
#include "../src/wu_aa.h"
#include "../src/wu_text.h"

int film_finish_frame(Frame *f, const FilmFinishReq *r)
{
    int dust_px = 0;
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
    aa_fxaa(f, 0.12f);

    if (r->ref && r->set_frame >= 0 && (r->set_override < 0 || r->set_own == r->set_frame)) {
        if (r->tgt) film_grade_match(f->rgb, f->w, f->h, r->tgt);
    }
    if (r->lut) lut_apply_frame(r->lut, f, r->grade);

    if (r->fl) {
        float cap_a = 0.0f;
        const char *cap = film_caption_at(r->fl, r->t, &cap_a);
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
            text_face_fit(f, cap, 0.755f, 0.058f, 0.92f, cap_col, cap_out, 2, NULL);
        }
    }
    return dust_px;
}
