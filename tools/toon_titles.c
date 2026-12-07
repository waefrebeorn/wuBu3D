/* The inverse build cats this file in front of toon.c, so the POSIX feature macro has to be the first thing
   any of them says - a define after toon_sky.c has included <math.h> no longer reaches clock_gettime. */
#define _POSIX_C_SOURCE 200809L

/* Caption lane constants (values unchanged): the standard band top, cap height as a
   frame-height fraction, and the widest a caption may run. */
#define TITLES_BAND_Y  0.545f
#define TITLES_CAP_H   0.050f
#define TITLES_MAX_W   0.62f
#define TITLES_CH    3 /* RGB stride in the caption band fills */
/* toon_titles.c - see toon_titles.h.

   Three devices, one rule: drawn after the tonemap, in pixels, over whatever the renderer produced.
     * the caption line - ALWAYS on; it is the film's dialogue, bare type with an outline;
     * the nametag plates - off in the films (TOON_TAG_PLATES=0): the references have no floating labels, and a
       300 px plate over a head that projects 150 px from its neighbour covers the neighbour. The positioning code
       is kept because the switch is how the diagnostic probes reach it;
     * the diagnostic panel - off in the films (TOON_HUD_PANEL=0): the 330x132 dark plate with the red hot-rim
       that I had been shipping AS the caption. A blown-up reference frame shows no plate anywhere.
   Both switches default to 0, so the shipped frames are caption-only; titlesprobe is built twice, once with both
   switches on, to prove the off paths are off and the on paths still paint. */
#include "toon_titles.h"
#include "toon_hud.h"

static const uint8_t TITLES_HI[3] = { 255, 214, 74 }; /* keyword highlight (one colour, four former local decls) */

#include "../src/wu_text.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>

/* A SOLID PLATE UNDER THE CARD. Seen in a rendered frame: at a medium crop the figure fills the frame to the bottom
   edge, so every card was printed across his chest -- the same defect as the shoes earlier, one framing class up. The
   reference short this format comes from solves it with a black band at the foot of the frame with a hairline rule on
   top, and the card set inside the band: the words never sit on the actor, whatever the framing class is. */
static void cap_plate(Frame *f, float y0f)
{
    if (!f || !f->rgb) return;
    int y0 = (int)(y0f * (float)f->h);
    if (y0 < 0) y0 = 0;
    for (int y = y0; y < f->h; ++y) {
        uint8_t *row = f->rgb + (size_t)y * (size_t)f->w * TITLES_CH;
        for (int x = 0; x < f->w; ++x) { row[x * TITLES_CH + 0] = 10; row[x * TITLES_CH + 1] = 10; row[x * TITLES_CH + 2] = 12; }
    }
    /* the hairline, 2 px, in the warm gold the reference uses */
    for (int y = y0; y < y0 + 2 && y < f->h; ++y) {
        uint8_t *row = f->rgb + (size_t)y * (size_t)f->w * TITLES_CH;
        for (int x = 0; x < f->w; ++x) { row[x * TITLES_CH + 0] = 214; row[x * TITLES_CH + 1] = 176; row[x * TITLES_CH + 2] = 96; }
    }
}


/* ONE WORD AT A TIME. The lane's own convention (docs/research/PAD_RING.md, nine accounts): a single word on
   screen, never a subtitle, changing on the word. Our cards carry 2-4 words and switch on the clause, which is the
   other system. Given a card and its progress through its own span, this picks the word that is being said now --
   weighted by length, because "the" is not held for as long as "basement" -- and sets only that word.
   It is an approximation of the word onset, bounded by the card: the card's own times come from the transcript, so
   the error can never exceed one card. */

static int cap_word_draw(Frame *f, const char *card, float a, const ToonTitles *q)
{
    /* MEASURED OFF THE LANE, NOT CHOSEN. Frame-level read of _robloxstories "In This World, A Mask Follows
       Everyone" (720x1280, 160 s, 702 words, 126 cuts): the caption is ONE word, LOWER CASE, white with a heavy
       black outline, centred horizontally, sitting in the middle of the picture over the subject (y 0.50-0.65
       across the frames sampled), and there is NO plate behind it and no band under it. Gold capitals on a black
       band at the bottom is a different lane's look and it is what this film was wearing. */
    char w[8][48];
    int nw = 0, total = 0, i = 0;
    const char *p = card;
    while (*p && nw < 8) {
        while (*p == ' ') ++p;
        if (!*p) break;
        int k = 0;
        /* LOWER CASE, because the lane sets lower case (three sampled frames of the mask film read 'time',
           'jealous', 'every'). The transcript table stores the word as spoken in caps, so it is folded here. */
        while (*p && *p != ' ' && k < 47) { w[nw][k++] = (char)tolower((unsigned char)*p); ++p; }
        w[nw][k] = 0;
        if (k) { total += k; ++nw; }
    }
    if (!nw) return 0;
    static const uint8_t white[3] = { 255, 255, 255 };
    static const uint8_t black[3] = { 0, 0, 0 };
    /* y0 is the top of the cap band: 0.545 puts the word's middle at 0.60 of frame height. 0.105 is the cap height
       in frame heights (~134 px at 1280 tall against the reference's ~130 px), 0.62 the widest a word may run. */
    /* THE CAPTION STEPS OUT OF THE FIGURE'S WAY. Measured on streetlight: at the lane's fixed 0.60 the word sat across
       his thighs in every medium and across his feet in every wide, covering the contact shadow. The rule is the one a
       subtitle follows: prefer the standard band; if the figure is under it, go below his feet when there is room, else
       above his head; if neither has room, keep the standard band and say nothing -- an overlapped caption is the lane,
       a caption on the floor is a mistake. */
    float y0 = TITLES_BAND_Y;
    /* A CUTAWAY HAS NO FIGURE TO STEP AROUND, so the rule had nothing to say and the caption sat at the lane's
       default 0.545 -- which on the signal shot is exactly where the lit lens is. No subject in frame means the
       lower third: nothing else lives there, and the lamp stays the brightest thing in the picture. */
    if (!q->has_subj || q->subj_top > 1.02f || q->subj_bot < -0.02f) y0 = 0.735f;
    /* NOTE: y0 is the TOP of the text box, not its baseline or centre. A 0.545 lane with a 0.15-tall
       box puts the glyphs' centre at ~0.62, which is where the reference captions sit. Reading the
       rendered frame as "too low" without this in mind led to three changes that did nothing. */
    if (q->head_shot) y0 = 0.84f;   /* low, clear of a face that fills the picture */
    if (q->has_subj) {
        const float band_top = TITLES_BAND_Y, band_bot = TITLES_BAND_Y + TITLES_CAP_H;
        int overlap = !(q->subj_bot < band_top - 0.01f || q->subj_top > band_bot + 0.01f);
        /* THE REFERENCE OVERLAPS THE FIGURE, so overlap when the figure fills the frame. Every measured
           short keeps one caption band across the body at 0.62-0.72 and relies on the outline for
           legibility; stepping below the feet put the word at y0 0.83 on a full-body two-shot, which reads
           as a burn-in error at the bottom edge, not as a choice. */
        const int fills_frame = (q->subj_bot - q->subj_top) > 0.55f;
        if (overlap && !fills_frame) {
            /* HEADROOM FIRST. This test was written under the feet first and over the head second, and on a wide
               two-shot that put the word on the pavement between two pairs of shoes - the case the paragraph above calls
               a burn-in at the bottom edge rather than a choice. Above the head is subtitle space: the sky and the
               building tops carry nothing, so a word there reads as placed and never as spilled. Below the feet is still
               the fallback, for the frame where the figure really does run to the top edge. */
            /* THE MEASURED BAND, NOT THE SPACE ABOVE THE HEAD. This branch used to step the word above the subject because
               "above the head is subtitle space", and on a full-body two-shot that puts it at y 0.31 - a third of the way
               up the frame, beside the faces, which is where it reads as a label on the scene rather than as the line being
               spoken. The paragraph twenty lines up already has the measurement: every short worth copying keeps ONE
               caption band across the BODY at 0.62-0.72 and relies on the black outline where it crosses the figure. That
               is the band, and the outline is what makes it legal over a body. */
            y0 = 0.655f;
            /* The old chain here stepped UNDER the feet when the band was taken and dropped to 0.86 on a face close-up.
               Both are gone with the headroom branch: the band is the band on every frame, and the outline carries it
               across a face the same way it carries it across a jacket. One rule, no cases. */
        }
    }
    /* DEBUG THE FINAL VALUE, not the default. Both earlier "fixes" edited the 0.545/0.815 defaults above and
       changed nothing on a full-body frame, because the overlap rule below overwrites y0 to subj_bot + 0.06
       whenever the figure is under the band. On frame 760 that is y0 = 0.835 -- the word sits under the feet
       by design, and no default you touch will move it. */
    if (getenv("WU_CAP_DEBUG"))
        fprintf(stderr, "cap-debug subj %d top %.3f bot %.3f y0 %.3f (final)\n", q->has_subj, q->subj_top, q->subj_bot, y0);
    /* ONE LANE FOR THE FILM. Measured on a 2 fps contact sheet of the whole piece: the word sat at ~0.62 on
       character shots and at the bottom edge on inserts, because the "step out of the way" rule moves y0 per
       shot. A viewer reads that as two different caption systems. Clamped to the reference band's lower edge. */
    /* A HEAD CLOSE-UP IS THE ONE SHOT WHERE THE LANE IS WRONG. This clamp was the last writer and it pulled the
       head-shot's deliberate 0.84 back down to 0.70 -- the mouth -- on every tight shot in the film, which is exactly
       the frame built to show a mouth speaking. The clamp exists so wides share one lane; it does not apply to a face
       that fills the picture. */
    if (!q->head_shot && y0 > 0.70f) y0 = 0.70f;
    if (nw == 1) {
        { 
        text_face_fit_runs(f, w[0], y0, TITLES_CAP_H, TITLES_MAX_W, white, TITLES_HI, black, 5, NULL); }
        return 1;
    }
    float acc = 0.0f, cut = a * (float)total;
    int pick = nw - 1;
    for (i = 0; i < nw; ++i) {
        acc += (float)strlen(w[i]);
        if (cut < acc) { pick = i; break; }
    }
    /* TWO-WORD WINDOWS. One word at a time reads staccato -- the reference shorts keep a short phrase on
       screen and advance it, so the eye has something to parse without the words piling up. The window
       advances with the same progress that picked the word, and the fitter shrinks the face to stay inside
       the lane's 0.62 width. */
    /* THE WINDOW IS BOUNDED AT BOTH ENDS. gcc warned that "%s %s" could write 335 and 383 bytes into 128, and it was
       right: a word token comes from the document, and nothing in the tokeniser promises a length. A phrase that silently
       truncates mid-word is a caption defect that only shows up on the one line that is too long, so the precision is now
       explicit -- two words of at most 60 characters, which cannot overflow 128 with the separator. */
    char phrase[128];
    if (pick + 1 < nw)
        snprintf(phrase, sizeof phrase, "%.60s %.60s", w[pick], w[pick + 1]);
    else
        snprintf(phrase, sizeof phrase, "%.60s", w[pick]);
    { 
        text_face_fit_runs(f, phrase, y0, TITLES_CAP_H, TITLES_MAX_W, white, TITLES_HI, black, 5, NULL); }
    return 1;
}

#ifndef TOON_TAG_PLATES
#define TOON_TAG_PLATES 0
#endif
#ifndef TOON_HUD_PANEL
#define TOON_HUD_PANEL 0
#endif

#if TOON_TAG_PLATES
/* Project an anchor and say whether it landed on the frame. A plate cut by the edge reads as a mistake, so the
   caller drops it instead of drawing half a tag. */
static int anchor(Frame *f, Cam *cam, V3 p, int *cx, int *cy)
{
    float sx, sy, sz;
    V3 v = cam_view(cam, p);
    cam_project(cam, v, &sx, &sy, &sz);
    if (sz <= 0.0f) return 0;
    *cx = (int)(sx + 0.5f); *cy = (int)(sy + 0.5f);
    return *cx >= 0 && *cx < f->w && *cy >= 0 && *cy < f->h;
}

/* One plate. Stacked rather than side by side: two heads a metre apart project ~150 px apart and a 300 px plate
   would cover its neighbour. */
static int plate(Frame *f, Cam *cam, V3 at, const char *s, int accent)
{
    int cx, cy;
    if (!s || !s[0]) return 0;
    if (!anchor(f, cam, at, &cx, &cy)) return 0;
    toon_hud_tag(f, s, cx, cy, accent);
    return 1;
}
#endif

#if TOON_HUD_PANEL
/* "A|B|C" split in place: three lines of terminal type on the plate. */
static int panel(Frame *f, const char *spec)
{
    char tmp[192];
    if (!spec || !spec[0]) return 0;
    snprintf(tmp, sizeof tmp, "%s", spec);
    char *p1 = tmp, *p2 = strchr(tmp, '|'), *p3 = NULL;
    if (p2) { *p2++ = 0; p3 = strchr(p2, '|'); if (p3) *p3++ = 0; }
    toon_hud_panel(f, p1, p2, p3, 0);
    return 1;
}
#endif

int toon_titles_draw(Frame *f, const ToonTitles *q)
{
    int drawn = 0;
    if (!f || !q) return 0;

#if TOON_TAG_PLATES
    drawn += plate(f, q->cam, q->a, q->tag_a, 0);
    drawn += plate(f, q->cam, q->b, q->tag_b, 1);
    drawn += plate(f, q->cam, q->c, q->tag_c, 2);
#endif
#if TOON_HUD_PANEL
    drawn += panel(f, q->panel);
#endif
    /* LOCATION/NAME CARD: rides on the shot for its hold, then leaves. Fast in (0.35 s), faster
       out (0.25 s); default hold 3.0 s — long enough to read twice (broadcast lower-third rule). */
    if (q->loc && q->loc[0]) {
        const float dur = q->loc_dur > 0.05f ? q->loc_dur : 3.0f;
        const float t = q->local - q->loc_t0;
        if (t >= 0.0f && t <= dur) {
            float fade = t / 0.35f;
            const float out = (dur - t) / 0.25f;
            if (out < fade) fade = out;
            if (fade > 1.0f) fade = 1.0f;
            if (fade > 0.0f) {
                char tmp[160];
                snprintf(tmp, sizeof tmp, "%s", q->loc);
                char *l1 = tmp, *l2 = strchr(tmp, '|');
                if (l2) *l2++ = 0;
                toon_hud_loccard(f, l1, l2, fade);
                drawn++;
            }
        }
    }
    /* LOGO BUMPER: same timing family as the card, shorter default hold (2.0 s) — it is a join,
       not an introduction. */
    if (q->bump && q->bump[0]) {
        const float dur = q->bump_dur > 0.05f ? q->bump_dur : 2.0f;
        const float t = q->local - q->bump_t0;
        if (t >= 0.0f && t <= dur) {
            float fade = t / 0.35f;
            const float out = (dur - t) / 0.25f;
            if (out < fade) fade = out;
            if (fade > 1.0f) fade = 1.0f;
            if (fade > 0.0f) { toon_hud_bumper(f, q->bump, fade); drawn++; }
        }
    }



    /* The caption is NOT drawn before the tonemap: ACES eats the white and the type comes out grey. 0.755 down the
       frame clears the mouth of a walking actor, and 0.070 tall is the size the references measure. */
    if (q->cap && q->cap[0]) {
        /* the plate is painted by each setter, below: 0.775 for one word, 0.745 for a full card */
        /* YELLOW, NOT WHITE. Three reference shorts in a row (@brooklyn9_84 twice, @_RobloxStories) set captions in a
           saturated yellow with a black outline; white at this size reads as a broadcast subtitle rather than the short's
           own voice. #FFD400. */
        static const uint8_t cap_col[3] = { 255, 212, 0 };
        static const uint8_t cap_out[3] = { 6, 6, 10 };
        /* MEASURED AGAINST A REFERENCE FRAME, side by side at the same scale: theirs is "his" -- about 90 px wide
           and 40 px tall in a 540-wide frame, mixed case, sitting at 0.65 of the height. Ours was "STOP", 200 px wide
           and 55 tall, all caps, at 0.755. Twice the width, a tenth of the frame too low, and shouting where they
           murmur. 0.045 tall, 0.40 of the width, 0.685 down. */
        /* THE CARD WAS WIDTH-CLAMPED, NOT SIZED. max_frac_w 0.40 meant every card wider than 40% of the frame was
           scaled down until it fit: measured on film2 frame 60, ink 27 px on a 960 frame (2.8% of the height), and
           doubling max_frac_h changed NOTHING because the clamp, not the height, was setting the size. The reference
           shorts set a card at 6-8% of the height and let it run most of the width. Now 0.075 height, 0.92 width: a
           thirteen-character card measures ~0.55 of the width and 62 px tall. The width cap is 0.84, not 0.92: at
           0.92 the longest card ran to 86% of the frame and its outline sat 70 px from the edge, which is a card
           touching the frame rather than a card in it. */
        /* THE TOP SETTER. Measured off @_robloxstories "The Numbers" (720x1280, 30 fps, 159.8 s, 91 hard cuts, so
           1.76 s a shot): every card is ONE TO THREE WORDS IN CAPS, white with a heavy dark outline, and it sits at
           the TOP of the frame -- cap top about 0.045 down, cap height about 0.050 -- not at the bottom, and it
           changes with the beat rather than with the sentence. Six full frames read at 540-wide-equivalent: the
           cards are 8-14 characters wide, never a full sentence, so the reading speed is one phrase per cut.
           Ours is the other system (mixed case, yellow, lower third, one card per clause) and it stays the default;
           WU_CAP_STYLE=top renders the short-form setter for films that want it. */
        const char *style = getenv("WU_CAP_STYLE");
        /* ONE WORD AT A TIME, on by default: WU_CAP_WORD=0 restores whole-card setting. The plate shrinks with the
           word -- a band sized for three lines of type under one word is a quarter of the frame spent on black. */
        const char *word_mode = getenv("WU_CAP_WORD");
        /* THE PHRASE SETTER, and the default: the reference short for this box sets "keep your body dry" and "you hit a
           puddle" -- three to five words, white with a black outline, no plate, lower third. Same geometry as the card
           branch below, minus the band: a black band behind a phrase is a subtitle, and the reference has none. */
        if (q->card_mode) {
            static const uint8_t c_white[3] = { 255, 255, 255 };
            static const uint8_t c_out[3] = { 6, 6, 10 };
            static const uint8_t c_hi[3] = { 214, 214, 214 };
            const float mh = q->cap_max_h > 0.0f ? q->cap_max_h : 0.072f;
            const float mw = q->cap_max_w > 0.0f ? q->cap_max_w : 0.84f;
            text_face_fit_runs(f, q->cap, 0.805f, mh, mw, c_white, c_hi, c_out, 3, NULL);
            return drawn + 1;
        }
        if (!(style && style[0] == 't') && !(word_mode && word_mode[0] == '0')) {
            /* NO PLATE. The measured reference sets one white word over the picture with nothing behind it; the band
               sized for three lines of type was a quarter of the frame spent on black. WU_CAP_PLATE=1 puts it back
               for a control render. */
            const char *plate = getenv("WU_CAP_PLATE");
            if (plate && plate[0] == '1') cap_plate(f, 0.775f);
            drawn += cap_word_draw(f, q->cap, q->cap_a, q);
            return drawn;
        }
        if (style && style[0] == 't') {
            char up[160];
            int n = 0;
            for (const char *c = q->cap; *c && n < (int)sizeof up - 1; ++c) up[n++] = (char)toupper((unsigned char)*c);
            up[n] = 0;
            static const uint8_t top_col[3] = { 255, 255, 255 };
            { 
        text_face_fit_runs(f, up, 0.045f, TITLES_CAP_H, 0.90f, top_col, TITLES_HI, cap_out, 4, NULL); }
        }
        else {
            cap_plate(f, 0.745f);
            { 
              text_face_fit_runs(f, q->cap, 0.805f, 0.072f, 0.84f, cap_col, TITLES_HI, cap_out, 3, NULL); }
        }   /* 0.78, not 0.685: on a full-body
              shot the figure's sneakers sit at 68-74% of the frame, so every caption was printed across the shoes. The three
              references put the word under the feet, on the ground. */
        drawn += 1;
    }
    return drawn;
}
