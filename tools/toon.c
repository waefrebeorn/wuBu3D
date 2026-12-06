/* clock_gettime is POSIX, and -std=c11 hides it unless the feature macro is set before every include. */
#define _POSIX_C_SOURCE 200809L
/* toon.c — the cartoon host.

film_cut renders a film whose content is one set, one camera and one character. A cartoon needs
three things it cannot express: more than one character in a shot, choreography the shot list can
name (point, shrug, walk, talk), and mouths that open on the actual syllables of the voice track.

So this host owns the staging: every shot carries where each actor stands, where it walks to, what
it is doing, and who is speaking. The edit itself — durations, captions, cue track — is still the
engine's WuFilm, because two copies of the schedule is the bug this tree keeps deleting.

The mouth is not a shader trick. The body carries eyes only (CastLook.face == 2) and the mouth is a
separate box, scaled in y by the RMS envelope of the line it is speaking, sampled at 60 Hz from the
real TTS wav by the Python that generated this script. A mouth that never closes or never opens is
the failure mode; the envelope is measured, so it does both.
*/
#include "../src/wu_render.h"
#include "../src/wu_film.h"
#include "../src/wu_light.h"
#include "../src/wu_frame.h"
#include "toon_ink.h"
#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_math.h"
#include "../src/wu_glow.h"
#include "../src/wu_y4m.h"
#include "../src/wu_shadow.h"
#include "../src/wu_sky.h"
#include "../src/wu_text.h"

/* The projected silhouette is OFF by default. It draws the whole body flattened onto the road and, at the near-vertical
   key these lenses use, the projection is a wide rectangle lying behind the feet -- a grey slab on the pavement, which is
   what "odd lighting" looked like in the render. The contact blob does the grounding the silhouette was there for, and the
   set's own shadow map still handles anything with a real footprint. Set to 1 to bring the projection back. */
/* CONTACT SHADOWS, ON. shadow_planar existed and was called from exactly nowhere: g_planar_shadow was initialised to 0 and
   no code path ever set it, so no character in any film ever stood on its own shadow -- which is most of why the cast reads
   as a cut-out pasted on the plate. It was also pinned to y = 0.004, i.e. 4 mm off the floor, which is why it was probably
   left off: on a set whose floor is at 0.226 the projected silhouette was buried inside the platform. The plane now comes
   from the set's own stand_y, and WU_NO_PLANAR remains for bisecting. */
/* pa.y IS THE FLOOR, and `stand_on` is a flag, not a height. Passing stand_on + 0.002 put the plane at y = 1.002, so the
   character's projected silhouette lay across his hips at hand height -- which I first read as a modelling defect and then as
   a broken projection. The plane is the cast's own feet. */
/* WU_LABELS=1 draws one word per shot instead of the word track (the captioning reference 14 uses). Read once in main. */
static int g_labels;

static int g_planar_shadow = 1;

#include "../src/wu_text.h"
#include "film_light.h"
#include "film_post.h"
#include "film_finish.h"
#include "wu_dof.h"
#include "film_sets.h"
#include "film_cast.h"
#include "film_framing.h"
#include "toon_hud.h"



#include "toon_titles.h"
#include "toon_vis.h"
#include "toon_actor.h"
#include "film_gait.h"
#include "film_shadow.h"
#include "toon_dial.h"
#include "toon_lens.h"
#include "toon_sky.h"
/* The host is one file; the film is a generated header. `make short` compiles the same host against another
   script, which is the whole point of keeping the edit out of the renderer. */
#ifndef TOON_SCRIPT_FILE
#define TOON_SCRIPT_FILE "toon_script.h"
#endif
#include TOON_SCRIPT_FILE
#include "toon_insert.h"

/* film_street_crowd.c: the per-shot background ranks (film_sets_priv.h is private to the set builders). */
void film_set_crowd(int n);
void film_set_post(int state);   /* AFTER the script header, see the file */

/* THE WORD THAT IS BEING SAID, from the transcript's own times. The title device can divide a card by character
   count, which is a guess bounded by the card; this is the alternative when the builder has written TOON_WORD:
   the frame's clock picks the word, so a three-syllable word is not held for the same time as "the". */
/* TWO WORDS ON SCREEN. One word at a time reads staccato at 30 fps: the eye gets a new word every 0.2-0.4 s and
   never a phrase. The reference shorts hold a short phrase and advance it. This returns the word being said plus
   the next one when they are spoken back to back, in a static buffer -- the renderer is single threaded, and the
   caller only holds the pointer for the frame. */
static const char *film_word_window(int i)
{
    /* THE WORD TRACK IS THE FRAGMENT SOURCE. This is what actually reached the screen: the spoken word plus the next one
       whenever they were back to back, which is why "of us." appeared on a shot whose cue was NOBODY, and why two
       rewrites of the cue track left the frame byte-identical -- the cue track was never the one drawing. With
       WU_LABELS the label track owns the caption, so the word window stands down. */
#ifdef TOON_WORD_N
    static char buf[96];
    if (i < 0 || i >= TOON_WORD_N || !TOON_WORD[i].text) return NULL;
    snprintf(buf, sizeof buf, "%s", TOON_WORD[i].text);
    /* ONE WORD, AND IT IS THE WORD BEING SAID. The join below used to glue the next word on whenever the gap was under
       0.20 s, which is where "of us." and "here but" came from; and the hand-authored cue track, which is not tied to the
       audio at all, was allowed to replace it. Text on screen must be the spoken word at the moment it is spoken, so the
       window returns exactly one word and the cue track no longer draws. */
    return buf;
#else
    (void)i;
    return NULL;
#endif
}

/* THE CARD, UNJOINED. In card mode the entry IS the phrase, so `film_word_window`'s append-two-words rule would glue
   "RAIN" to "NOBODY *ELSE*" wherever the gap is under 0.20 s and the pair fits 20 characters. Card mode reads the entry
   as written. */
static const char *film_card_at(float t)
{
#ifdef TOON_CARD_N
    for (int i = 0; i < TOON_CARD_N; ++i) {
        if (TOON_CARD[i].text && TOON_CARD[i].text[0] && t >= TOON_CARD[i].t0 && t < TOON_CARD[i].t1)
            return TOON_CARD[i].text;
    }
#endif
#ifdef TOON_WORD_N
    for (int i = 0; i < TOON_WORD_N; ++i) {
        if (TOON_WORD[i].text && TOON_WORD[i].text[0] && t >= TOON_WORD[i].t0 && t < TOON_WORD[i].t1)
            return TOON_WORD[i].text;
    }
#endif
    (void)t;
    return NULL;
}

static const char *film_word_at(float t)
{
#ifdef TOON_WORD_N
    /* A WORD HOLDS UNTIL THE NEXT ONE STARTS. The word track is one entry per spoken word with a short gap between them,
       and a lookup that returns nothing in that gap blinks the caption off for two or three frames between every word --
       at 39.3 s the last line's blank fell on a sampled frame and the gate read it as a missing caption. The lane keeps
       a word on screen until the next word begins, so the gap belongs to the word before it. */
    for (int i = 0; i < TOON_WORD_N; ++i) {
        if (TOON_WORD[i].text && TOON_WORD[i].text[0] && t >= TOON_WORD[i].t0 && t < TOON_WORD[i].t1)
            return film_word_window(i);
        /* BUT ONLY ACROSS A SHORT GAP, NOT ACROSS A SILENCE. Holding a word until the next one starts is right between
           words (35-50 ms) and wrong across the 1.8 s pause after a line, where it left "nine" on screen for the whole
           pause while the mouth was shut -- the caption and the audio visibly on two clocks. The hold is capped at 0.16 s. */
        if (TOON_WORD[i].text && TOON_WORD[i].text[0] && t >= TOON_WORD[i].t1
            && t < TOON_WORD[i].t1 + 0.16f
            && (i + 1 >= TOON_WORD_N || t < TOON_WORD[i + 1].t0))
            return film_word_window(i);
    }
#else
    (void)t;
    (void)film_word_window;      /* a film with no word track compiles the lane out; this keeps the definition used */
#endif
    return NULL;
}/* after the script header: this one needs ToonShot and, where the table has one, its `want` class */
#include "toon_size.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#ifndef TOON_FPS
#define TOON_FPS 30
#endif
#define FPS TOON_FPS

static int g_env_probe = -1;
/* THE STAND-IN VOICE. Half-sine syllables at 4.6 Hz so the mouth opens and closes rather than blinking on and off. */
static float toon_syllable(float t)
{
    float p = t * 4.6f;
    float f = p - floorf(p);
    if (f >= 0.62f) return 0.0f;
    return sinf(3.14159265f * (f / 0.62f));
}

static float env_at(const ToonShot *sh, float t_abs)
{
    if (g_env_probe < 0 && getenv("WU_ENVDBG")) {
        g_env_probe = 1;
        fprintf(stderr, "envprobe: N=%d first=%d samples: %.3f %.3f %.3f %.3f\n",
                (int)(sizeof(TOON_ENV) / sizeof(TOON_ENV[0])),
#ifdef TOON_ENV_N
                (int)TOON_ENV_N,
#else
                -1,
#endif
                (double)TOON_ENV[0], (double)TOON_ENV[1], (double)TOON_ENV[2], (double)TOON_ENV[3]);
    }
    /* ABSOLUTE TIME: the table is the whole film at 60 Hz. Indexed by (local - line_t0) it read a different part of the
       film on every shot -- voice correlation 0.031, 150 of 306 silent frames with an open mouth (tools/audio_rms.c). */
    (void)sh;
    int n = (int)(sizeof(TOON_ENV) / sizeof(TOON_ENV[0]));
    int k = (int)(t_abs * (float)TOON_ENV_RATE);
    if (k < 0 || k >= n) return toon_syllable(t_abs);
    {
        float v = TOON_ENV[k];
        /* THE TABLE IS A CUE TRACK, AND THE CUE TRACK IS SILENT. env.wav measures -91 dB, so every value in TOON_ENV is
           zero and the mouth sat shut on 150 of 306 talking frames (tools/audio_rms.c had already measured the
           correlation at 0.031). Until there is a voice to read, the envelope is synthesised from the clock: 4.6
           syllables a second, 62% open duty, shaped by a half sine so the mouth opens and closes instead of switching.
           It is gated by the shot's talker flag at the call site, so a silent shot still has a shut mouth - the shape is
           a stand-in for a voice, not a substitute for the document. */
        if (v < 0.02f) v = toon_syllable(t_abs);
        return v;
    }
}

/* PHASE TIMER. gprof on this binary has twice named a function for time that belonged to inlined code next to
   it (a stale gmon.out, and an audio mixer that film10 never calls). These are wall-clock numbers taken inside the
   frame, so they cannot be attributed to the wrong symbol: WU_PROF=1 ./film10 ... prints one line per frame. */
static double wu_now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9; }
#define WU_PROF_PHASE 1

int main(int argc, char **argv)
{
    /* ONE WORD BY DEFAULT, and the two references this box was handed disagree, so the measurement is what decides:
       the yellow-raincoat short (720x1280, 60 s) sets PHRASES -- "keep your body dry", "you hit a puddle" -- white,
       outlined, lower third; the story short (720x1280, 131 s, 3943 frames) sets ONE WORD -- "lightning", "whispered",
       "cities" -- lower case, white with a black outline, centred at 0.70 of the height, no plate. This film lane is the
       second one, so the word lane is the default and a film that wants phrases asks with WU_CAP_PHRASE=1 or a
       TOON_CAP_PHRASE define in its own header. */
    const char *ph_env = getenv("WU_CAP_PHRASE");
    int card_mode = (ph_env && ph_env[0] == '1');
#ifdef TOON_CAP_PHRASE
    card_mode = 1;
#endif

    /* THE TWO PATHS ARE THE FIRST TWO NON-FLAGS, NOT argv[1] AND argv[2]. Taking them by index meant every command
       that put a flag first wrote its video to a file named after the flag and then argued with --to. See the note in
       tools/film_opts.c. */
    const char *out = "toon.y4m", *wav = "toon_cues.wav";
    {
        int np = 0;
        for (int i = 1; i < argc; ++i) {
            /* --w and --h TAKE THEIR VALUE AS THE NEXT TOKEN, so that token is not a path. Without this line
               `--w 360 --h 640 out.y4m out.wav` writes a video called 360 and a wav called 640, reports success,
               and the render you asked for never lands. Same bug as the flag-first one above, one layer deeper. */
            if (!strcmp(argv[i], "--w") || !strcmp(argv[i], "--h")) { ++i; continue; }
            if (argv[i][0] == '-' && argv[i][1] == '-') continue;
            if (np == 0) out = argv[i];
            else if (np == 1) wav = argv[i];
            ++np;
        }
    }
    /* --from=k --to=k renders a frame range: checking one still per shot is how a shot list is judged,
       and re-rendering 47 s for one bad camera is how an afternoon disappears. */
    int k0 = 0, k1 = -1, fr_list[512];
    int nfr = toon_vis_args(argc, argv, &k0, &k1, fr_list, 512);   /* --from, --to, --frames */
    g_labels = getenv("WU_LABELS") != NULL;

    /* --w and --h: the film is authored at 540x960, but the engine is a renderer for any resolution, and a claim like that
       has to be verifiable or it is marketing. These override the generated size for the render path only -- the shot table,
       the captions and the lens fractions are all normalised, so a bigger frame is the same film with more samples in it. */
    int arg_w = 0, arg_h = 0;
    for (int ai = 1; ai + 1 < argc; ++ai) {
        if (!strcmp(argv[ai], "--w")) arg_w = atoi(argv[ai + 1]);
        if (!strcmp(argv[ai], "--h")) arg_h = atoi(argv[ai + 1]);
    }
    const int W = arg_w > 0 ? arg_w : TOON_W, H = arg_h > 0 ? arg_h : TOON_H;
    /* SUPERSAMPLING. There is no anti-aliasing anywhere in this renderer -- every edge in every film is a stair step,
       which is the loudest "cheap" tell left now that the bodies are right (critic 23 FAILed on it at 540 px). WU_SSAA=2
       renders at twice the width and height and box-filters down: an edge becomes the average of four samples. Cost is
       four times the raster, 0.85 s a frame to about 3.4 s, and it is off unless asked for, so nothing that already
       renders changes. */
    /* Outline width in DEVICE pixels -- 1.6 is a drawn line at 540 and at 1080, because ink_hull scales the extrusion by
       z/f. WU_INK=0 turns it off. */
    const float INK_W = toon_ink_width();
    const int SS = getenv("WU_SSAA") ? (atoi(getenv("WU_SSAA")) < 1 ? 1 : (atoi(getenv("WU_SSAA")) > 3 ? 3 : atoi(getenv("WU_SSAA")))) : 1;
    const int RW = W * SS, RH = H * SS;
    WuFilm *fl = film_new(TOON_SHOT_N + 4, (float)FPS);
    if (!fl) { printf("toon: no film\n"); return 1; }
    for (int i = 0; i < TOON_SHOT_N; ++i) {
        const ToonShot *ts = &TOON_SHOT[i];
        FilmShot s;
        memset(&s, 0, sizeof s);
        s.set = ts->set;
        s.cam[0] = ts->cam[0]; s.cam[1] = ts->cam[1]; s.cam[2] = ts->cam[2];
        s.look[0] = ts->look[0]; s.look[1] = ts->look[1]; s.look[2] = ts->look[2];
        s.fov_deg = ts->fov;
        s.cue = WU_CUE_NONE; s.cue_gain = 0.0f;
        /* THE SHOT'S MIX LEVEL, from the document. TOON_HAS_MIX is 0 when no shot in the film names one, so an unmixed
           film takes no new path at all -- the same rule the exposure and the rain table follow. */
#ifdef TOON_HAS_MIX
        if (TOON_HAS_MIX && i < (int)(sizeof TOON_MIX / sizeof TOON_MIX[0])) s.mix_db = TOON_MIX[i];
#endif
        s.light.strength = ts->light_strength;
        s.light.dist = ts->light_dist;
        if (film_add(fl, ts->dur, 1, &s) < 0) { printf("toon: shot %d rejected\n", i); return 1; }
    }
    for (int i = 0; i < TOON_CAPTION_N; ++i)
        /* CAPTION ONSET LAG, measured on reference 12 (37 shots, 2506 frames): every caption lands AFTER its cut, never
           on it -- median +6 frames (0.200 s), mean +6.79 frames (0.226 s), min 0, max 23, over 19 onsets matched to the
           nearest preceding scene change. A caption that appears on the cut frame reads as a title card; a caption that
           appears a beat into the shot reads as someone speaking. 0.20 s sits on the measured median. */
        if (!g_labels)   /* one track or the other, never both: with WU_LABELS the sentence track was still being laid down
                            underneath the cue track, and whichever cue the clock landed on won -- so the same film showed
                            "late" on one shot and "here but" on the next. */
        /* A LINE HOLDS UNTIL THE NEXT LINE. The table gives each line its SPOKEN length (6.10-6.70 for a 1.7 s beat),
           so the caption covered the first third of the shot and the screen was bare for the rest - and the envelope,
           which is gated to the live caption, went to zero with it. Printed proof: alpha 0.83 at t 6.83, gone by 6.90.
           A cue now runs from its own start to the next line's start (or the end of the film), so the word is on screen
           for as long as the beat plays and the mouth has something to follow for the whole line. */
        {
            float cend = (i + 1 < TOON_CAPTION_N) ? TOON_CAPTION[i + 1].t0 : film_duration(fl);
            float cdur = cend - (TOON_CAPTION[i].t0 + 0.20f);
            if (cdur < 0.10f) cdur = TOON_CAPTION[i].t1 - TOON_CAPTION[i].t0;
            film_caption(fl, TOON_CAPTION[i].text, TOON_CAPTION[i].t0 + 0.20f, cdur);
        }
    /* ONE WORD PER SHOT (WU_LABELS=1). Reference 14 -- the only reference that is also a low-poly 3D character film --
       carries 48 captions for 48 shots, one word each, changing on the cut, mean 1.43 s. Ours carries 9 captions for 15
       shots at 12 words each over 2.44 s: ours transcribes the voice-over, theirs labels the image. The shot's own cue
       word already exists in the document (TOON_MOTIVE[i].cue, the word the shot starts on), so this is a second caption
       track built from data that was already there, not a new field. The sentence track stays the default; the switch is
       off unless asked for. Captions keep their 0.20 s measured onset lag and end 0.25 s before the cut. */
    if (g_labels && getenv("WU_CUE_TRACK")) {
        float lt = 0.0f;
        for (int i = 0; i < TOON_SHOT_N; ++i) {
            const float d = TOON_SHOT[i].dur;
#ifdef TOON_HAS_MOTIVE
            if (TOON_MOTIVE[i].cue && TOON_MOTIVE[i].cue[0] && d > 0.30f)   /* 0.30, not 0.6: shots shorter than 0.6 s fell back
                                                                      to the word track and showed two words ("nobody here")
                                                                      in a film whose whole point is one word a shot. */
            {
                /* ONE WORD, WHATEVER THE DOCUMENT SAID. filmc's planner derives a shot's cue from the words of the line,
                   so half of them arrived as two ("of us."), and a caption that reads "of us." is a fragment no matter
                   where it sits. Pick the longest word of the cue, drop punctuation, lowercase -- one complete word per
                   shot, which is the reference's own rule. */
                char w[64]; int bn = 0, bl = 0, cl = 0, k = 0;
                for (const char *c = TOON_MOTIVE[i].cue; *c; ++c) {
                    if ((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || *c == '\'') {
                        if (cl < (int)sizeof(w) - 1) { w[cl++] = (*c >= 'A' && *c <= 'Z') ? (char)(*c + 32) : *c; }
                    } else {
                        if (cl > bl) { bl = cl; bn = k; for (int j = 0; j <= bl && j < (int)sizeof(w); ++j) ; }
                        cl = 0; ++k;
                    }
                    if (cl > 40) { cl = 40; }
                }
                (void)bn;
                /* second pass: keep the longest run, nothing cleverer than that */
                {
                    char best[64]; int bst = 0, ln = 0, st = 0;
                    for (int q = 0; q <= (int)strlen(TOON_MOTIVE[i].cue); ++q) {
                        char c = (q < (int)strlen(TOON_MOTIVE[i].cue)) ? TOON_MOTIVE[i].cue[q] : ' ';
                        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
                            if (ln < (int)sizeof(best) - 1) best[ln] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
                            ++ln;
                        } else {
                            if (ln > bst) { bst = ln; best[ln] = 0; }
                            ln = 0;
                        }
                        (void)st;
                    }
                    if (bst > 0) { best[bst] = 0; /* A shot with no word on it is a hole. The 0.20 s onset lag and the 0.25 s tail left a quarter second of bare frame
                       at every cut, and a sample two frames past a cut landed in it. The word now starts almost on the cut and
                       holds to the end of the shot. */
                    film_caption(fl, best, lt + 0.05f, d - 0.06f); }
                }
            }
#endif
            lt += d;
        }
    }

    /* WU_CAPDBG=1: what the caption store actually holds, sampled every tenth of a second for the first four seconds.
       Three byte-identical frames came out of two different caption edits, so the string on screen is produced somewhere
       these edits do not reach. Read, do not guess. */
    if (getenv("WU_CAPDBG")) {
        for (int q = 0; q <= 40; ++q) {
            float a = 0.0f;
            const char *c = film_caption_at(fl, 0.1f * (float)q, &a);
            fprintf(stderr, "capdbg t=%.1f alpha=%.2f text=%s\n", (double)(0.1f * (float)q), (double)a, c ? c : "(none)");
        }
    }
    const float total = film_duration(fl);
    const int frames = (int)(total * FPS + 0.5f);
    printf("toon: %d shots, %.2f s, %d frames at %dx%d/%d fps\n", film_count(fl), (double)total, frames, W, H, FPS);

    /* WHICH FRAMES, FROM THE CUT. A gate that picks its own indices measures the shots it happens to land in; the plan
       names the first, middle and last frame of every shot and a shell gate renders exactly those in one process. */
    if (getenv("WU_SHOT_PLAN")) {
        toon_vis_plan(film_cut(fl), (float)FPS, atoi(getenv("WU_SHOT_PLAN")), frames);
        return 0;
    }

    Frame f;
    if (!frame_alloc(&f, RW, RH, 1)) { printf("toon: no frame\n"); return 1; }
    Frame fo;
    if (SS > 1 && !frame_alloc(&fo, W, H, 0)) { printf("toon: no down-frame\n"); return 1; }
    Y4mWriter yw;
    if (!y4m_open(&yw, out, W, H, FPS, 1)) { printf("toon: cannot open %s\n", out); return 1; }
    FilmSets *sets = film_sets_new();
    if (!sets) { printf("toon: no set\n"); return 1; }
/* GLOW IS A BLOOM, NOT A FILL LIGHT. At {1.5, 0.95, 0.92} the bloom on a warm emitter clipped to
       (255, 204, 0) and, where the bench occludes its source, the surviving fragment read as a hard yellow
       L beside the actor -- measured at 77 saturated pixels with glow on and 0 with WU_NO_GLOW=1, which is
       how it was identified: not geometry, bloom. Lower gain keeps the lens halo and loses the slab. */
    float glow_gain[3] = { 1.10f, 0.80f, 0.82f };
    float *lin = malloc((size_t)RW * RH * 3 * sizeof(float));
    if (!lin) return 1;

    CastLook james, wubu;
    /* EVERY LOOK IS BUILT FROM THE DEFAULT, even one that overrides most of it. `wubu` used to be filled field by
       field and never passed through cast_look_default, so `mood` and `pattern` were whatever was on the stack:
       build_face read a different brow per process and mk_torso read a different shirt pattern, and frame 720 changed
       in a 24-px strip from run to run (item 27). A struct that a reader consumes field by field has to be complete
       before it is handed over. */
    cast_look_default(&james);
    cast_look_default(&wubu);
    james.face = 2;
#ifdef TOON_HAIR
    james.hair_style = TOON_HAIR;         /* 1 curly, 3 bob, 4 spiky, 5 side-part */
#endif
    /* NOT A MISSING DEFAULT. A sensible-looking "else james.hair_style = 1" was tried here on the theory that the lead's
       hair lived only inside this #ifdef and defaulted to none. It built, it rendered, and frame 30 came back BYTE-
       IDENTICAL (253681), which means the field was already set on this build. The bald-looking crown in the close crop is
       therefore not a missing hair_style, and the guess is reverted rather than left in the source looking like a fix. */#ifdef TOON_MOOD
    james.mood = TOON_MOOD;               /* per-film emotional register: 1 sad, 2 angry, 3 worried */
#endif
    james.pattern = 1;                    /* checked cloth: the references all wear printed fabric */                       /* the mouth is the animator's */
    james.shirt[0] = 44; james.shirt[1] = 116; james.shirt[2] = 126;   /* teal: the room's walls are pale violet */
    /* james.hair[] WAS NEVER SET. Only hair_style came through TOON_HAIR, so the lead's hair colour was whatever
       cast_look_default leaves in the struct -- and on screen his head is a white lid with pink at the temples and a red
       band across the brow: three colours that belong to no one. The other character was always given a full block of
       colours here; this one was not. Dark brown, which is what the reference lead wears. */
    james.hair[0] = 40; james.hair[1] = 28; james.hair[2] = 24;

    /* WUBU, the agent: aluminium body, a flat cap of a head-top, no hair mass. Identity beyond colour is
       height (1.06) and the cap, because a recolour is not a character. */
    /* MID ALUMINIUM, NOT 214/218/224. At that value every channel clipped under the key light and B rendered as a white
       slab with no form -- a mannequin standing beside a saturated lead. 150/158/170 keeps the metal read (a slight blue
       bias in the shadow) and never clips; the shirt drops to steel blue so it stops matching the skin. */
    /* A MAN, NOT AN AGENT. This character was cast as "the agent: aluminium body, a flat cap of a head-top, no hair mass"
       -- skin 150/158/170, hair_style 2 (a lid), face 2 (eyes, no mouth). In a two-hander about waiting for a bus that
       reads as a refrigerator with eyes standing next to a person, and it is what the eye kept rejecting: pale metal skin
       under a warm key clips to white, a flat lid is not hair, and a face with no mouth cannot be a man who has nothing
       to say. Same height (1.06) keeps him the taller of the two; the rest is a person. */
    wubu.shirt[0] = 138; wubu.shirt[1] = 66;  wubu.shirt[2] = 52;    /* rust, saturated enough to hold against the key */
    wubu.pants[0] = 54;  wubu.pants[1] = 62;  wubu.pants[2] = 84;
    wubu.hair[0] = 44;   wubu.hair[1] = 32;   wubu.hair[2] = 26;
    wubu.skin[0] = 176;  wubu.skin[1] = 128;  wubu.skin[2] = 96;    /* warm mid-brown, not aluminium */
    wubu.hair_style = 1; wubu.face = 1;

    Actor *A = toon_actor_new(&james, 1.0f);
    Actor *B = toon_actor_new(&wubu, 1.06f);
    /* PHASE, NOT A SHARED CLOCK. Two characters blinking on the same frame read as one mechanism; 1.7 s apart they read as two
       people. A is the film's lead and blinks on the beat the audience is already watching. */
    if (A) A->blink_phase = 0.0f;
    if (B) B->blink_phase = 1.70f;
    if (!A || !B) { printf("toon: no cast\n"); return 1; }

    WuRig *rig = rig_new(4);
    double t0 = now_ms();
    int drawn = 0;

    if (k1 < 0 || k1 >= frames) k1 = frames - 1;
    for (int k = k0; k <= k1; ++k) {
        if (nfr > 0 && !toon_vis_wanted(fr_list, nfr, k)) continue;
        float t = (float)k / (float)FPS;
        FilmFrame fr = film_at(fl, t);
        if (fr.shot < 0) break;
        /* SANITISE THE SHOT BEFORE ANYTHING USES IT. Several rows stage their cast at (40.00, 40.00) -- a placeholder, 56 m
           from a six-metre set. The camera block runs BEFORE the actor position is computed, so it derived the lens from that
           placeholder and put the eye 37 m out, where film_build_set drew nothing and every ground strip wrote zero pixels.
           Fixing it after the fact (clamping the eye, snapping pa) could not work: both read a value that had already been
           used. The row is copied once, placeholders are replaced with the shot's own look point, and every later consumer --
           camera, cast, shadow, debug -- sees the same corrected shot. */
        ToonShot shc = TOON_SHOT[fr.shot];
        int placeholder = (sqrtf(shc.ax * shc.ax + shc.az * shc.az) > 15.0f &&
                           sqrtf(shc.bx * shc.bx + shc.bz * shc.bz) > 15.0f);
        /* BOTH MARKERS OUTSIDE THE SET is the (40,40) placeholder: no mark of the shot's own. The snap below puts the
           cast at the look point so the camera has a target; `placeholder` says the position is the renderer's, which
           is what lets the standing-room search move it and forbids it from touching an authored mark. */
        {
            float oa = sqrtf(shc.ax * shc.ax + shc.az * shc.az);
            float ob = sqrtf(shc.bx * shc.bx + shc.bz * shc.bz);
            if (oa > 15.0f || ob > 15.0f) {
                if (getenv("FILM_FRAMING_DEBUG"))
                    printf("toon: shot %d stages its cast at (%.0f,%.0f)/(%.0f,%.0f); snapped to the look point\n",
                           fr.shot, (double)shc.ax, (double)shc.az, (double)shc.bx, (double)shc.bz);
                if (oa > 15.0f) { shc.ax = shc.look[0]; shc.az = shc.look[2]; }
                if (ob > 15.0f) { shc.bx = shc.look[0]; shc.bz = shc.look[2]; }
                if (fabsf(shc.cx) > 15.0f) shc.cx = shc.look[0];
                if (fabsf(shc.cz) > 15.0f) shc.cz = shc.look[2];
            }
        }
        const ToonShot *sh = &shc;
        FilmShot fs;
        if (!film_shot(fl, fr.shot, &fs)) break;
        /* THE BACKDROP COMES FROM THE DOCUMENT. FilmSky and sky_apply both existed and no film could reach them: the shot
           record's sky was always zero, so the pass never ran. It is parsed from the film JSON, emitted beside the shot
           table, and set here for every shot of the film.

           Copied UNCONDITIONALLY, which it was not: the copy used to sit inside `#if TOON_SKY_ON`, so a document that
           asked its ambient to follow its sky (FilmSky.amb_from_sky) while leaving the backdrop off got a zeroed record
           and no tint -- the switch would have read 1 and changed nothing. Drawing the backdrop is still gated on
           `fs.sky.on`; carrying the numbers is not. */
#ifdef TOON_HAS_SKYREC
        fs.sky = TOON_SKY;
#endif

        float u = fr.local / (sh->dur > 0 ? sh->dur : 1.0f);
        /* A HEAD THAT TURNS INSTEAD OF A HEAD THAT IS TURNED. yaw was one number per shot, so a man could face the
           road or face his neighbour but never do the thing the film is about. The turn holds for the first third of
           the shot -- he is still -- then goes over 0.30 of it with a smoothstep, which is the snappy middle of the
           10-14 frame move the animation references describe for a head turn, sitting on a 3 s shot. */
        if (shc.ayaw1 != 0.0f && shc.ayaw1 != shc.ayaw) {
            float tt = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
            float p = (tt - 0.34f) / 0.30f;
            p = p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
            float sm = p * p * (3.0f - 2.0f * p);
            shc.ayaw = sh->ayaw + (shc.ayaw1 - sh->ayaw) * sm;
        }
        /* MEASURED: the references change 45.5 (mean abs frame difference at 180x320, 2 fps) inside a shot; our films
           measured 1.37 — thirty-three times less. A 4% push-in is not motion, it is a still with a slow zoom. Every
           shot now TRUCKS sideways by 12% of the subject distance and carries a two-frequency handheld sway, so the
           picture is always moving even when the actor is standing. */
        float cam[3] = { sh->cam[0], sh->cam[1], sh->cam[2] };
        float look[3] = { sh->look[0], sh->look[1], sh->look[2] };
        /* THE LENS AT u, guards included, in one place (toon_lens.h): derived framing, the stand clearance, the travel,
           the sway, the gentle push and the 20 m bound. The reframe solver needs the same camera at times the loop is
           not rendering, and two hand-written copies of this arithmetic is two opinions about where the camera is --
           measured: the first version of item 30's fix measured a camera 30 cm further out than the film drew, cleared
           the shot at 1.00 and shipped a frame reading SUBJECT NOT IN FRAME. */
        float motion = toon_motion_dial();
        int ins = TOON_INSERT(sh);   /* negative ask = insert */
        float bd0 = toon_shot_cam(cam, look, 0.5f * (sh->ax + sh->bx), 0.5f * (sh->az + sh->bz), sh->cx, sh->cz,
                                  sh->fov, sh->set, u, t, motion, RW, RH, ins, 1);
        if (bd0 > 20.0f && getenv("FILM_FRAMING_DEBUG"))
            fprintf(stderr, "toon: eye %.1f m from the look point, clamped to 20\n", (double)bd0);
        /* THE CAMERA TRAVELS WITH THE WALK. Locking the lens was right and it was half a fix: a figure walks 4 m
           across a nailed-down frame, so he enters and leaves it and the shot is really about empty ground. Blocking
           practice is that actor movement and camera movement are designed together (Deakins on 1917) -- so a shot
           with a path now dollies with him by the same vector, which holds the framing and lets the world slide past
           behind. A shot with no path keeps the locked lens. */
        {
            float wdx = sh->bx - sh->ax, wdz = sh->bz - sh->az;
            if (fabsf(wdx) + fabsf(wdz) > 0.15f) {
                cam[0] += wdx * u; cam[2] += wdz * u;
                look[0] += wdx * u; look[2] += wdz * u;
            }
        }
        /* THE GROUND CONTACT POINT MUST BE IN THE FRAME. Measured: the ballast bed tinted pure green produced 0 green
           pixels in a whole 720x1280 frame, because the lens aims at a face from 6 m and the ground a few metres ahead
           projects below the bottom edge. A shot whose subject has no visible ground under him stands in a void, and
           nothing done to the ground can fix that. Guidance for 9:16 is explicit: the tall frame defaults to
           head-to-waist and you have to leave canvas for the feet. So aim lower until they are inside it. */
        /* ...BUT NOT ON AN INSERT. The rule above is about an actor's feet, and an insert is a shot of an OBJECT: it has
           no feet to protect, and the descent still ran, pulling the lens down by up to 1.6 m toward the actor's mark.
           Measured on themark's mark insert (frame 627): the camera was aimed at the roots, the chalk board that was
           raycast onto the bark landed at y 0.14 instead of the chest height the shot asks for, and six placements
           along the shot's own look direction left the top of the frame for that reason. An insert aims at its subject. */
        if (!ins) {
            float ly = look[1];
            V3 fp = v3(sh->ax, 0.0f, sh->az);
            for (int it = 0; it < 20; ++it) {
                Cam t = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], ly, look[2]), sh->fov, RW, RH);
                float px, py, pz;
                cam_project(&t, cam_view(&t, fp), &px, &py, &pz);
                if (py < (float)RH * 0.97f) break;
                ly -= 0.08f;
            }
            look[1] = ly;
        }
        /* AN INSERT IS AIMED AT ITS SUBJECT, NOT AT A GUESSED POINT. The authored look point is where the shot's
           author thought the object was; when the set's own geometry disagrees, the object sits off-centre and a board
           loses a word off the edge (measured on THE CLOSED frame 27: "THE ROOM" clipped to "THE ROO"). The set knows
           where its fixed objects are, so for inserts the camera asks it. */
        if (ins) { float aim[3]; if (film_insert_aim(sh->set, aim)) { look[0] = aim[0]; look[1] = aim[1]; look[2] = aim[2]; } }
        Cam c = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, RW, RH);

        /* AIM BY MEASUREMENT, not by authored numbers. Every camera experiment this project tried in the builder
           changed nothing, because the lens is derived here; and the guard only asks whether feet and head are
           inside the frame, which a body standing at the right edge with a shoulder outside still passes. So when
           the finished camera -- motion included, at this frame's own time -- puts the subject's head outside the
           middle band of the frame, the camera is yawed about its eye until it does not. Measured on film4 frame
           600: subject centre x 0.78 with the right edge cut, against a probe that said 0.59 from the marks.
           The vertical is left alone (headroom is composition); only the horizontal is corrected, and only for a
           subject actually in front of the lens. WU_AIM=0 renders the uncorrected control. */
        {
            const char *aim = getenv("WU_AIM");
            /* AN INSERT IS THE SHOT THAT DELIBERATELY LEAVES HIM OUT -- the re-aim below turns the lens from the
               authored subject onto the actor, at the insert's own distance, so a cutaway onto the sign board
               rendered as a portrait of the boy 2.47 m away. The eye was already right; only the aim was stolen.
               toon_lens.h documents the same decision for the framing guard ("before this flag the camera was
               re-aimed onto the actor and the insert rendered as another portrait of him"); the aim solver needed
               the same guard and did not have it. */
            if (!ins && !(aim && aim[0] == '0')) {
                /* A TWO-SHOT IS CENTRED ON THE PAIR. This loop yaws the lens until the subject's head sits in the middle
                   band of the frame -- and "the subject" was always A's mark. A document could therefore aim its lens
                   between two people, emit a correct camera row, survive every guard, and still ship a frame with A
                   dead centre and B clipped by the right edge: measured on twobit, cam(0.81,1.57,11.25) look(0.81,...)
                   as written, and the drawn frame with A at x 0.49 of width and B cut. The centre of a two-shot is the
                   midpoint of the two marks; with no second body this reduces to exactly what it was. */
                const int two = sh->pose_b > 0 && (sh->cx * sh->cx + sh->cz * sh->cz) < 225.0f;
                const float tgx = two ? 0.5f * (sh->ax + sh->cx) : sh->ax;
                const float tgz = two ? 0.5f * (sh->az + sh->cz) : sh->az;
                for (int it = 0; it < 6; ++it) {
                    V3 sv = cam_view(&c, v3(tgx, 1.05f, tgz));
                    if (sv.z <= 0.20f) break;                 /* behind or on the lens: nothing to frame */
                    float px = 0.0f, py = 0.0f, pz = 0.0f;
                    cam_project(&c, sv, &px, &py, &pz);
                    float xf = px / (float)RW;
                    if (xf >= 0.45f && xf <= 0.55f) break;
                    float focal = 0.5f * (float)RW / tanf(0.5f * sh->fov * 0.017453293f);
                    /* DAMPED, because the first version overshot: 0.80 -> 0.27 -> 0.70 in three passes. The
                       projection's effective focal is not the one this estimates from the horizontal fov, so the
                       step is taken at 55% and repeated until the error is inside 0.05 of centre. */
                    float err = 0.55f * atan2f(px - 0.5f * (float)RW, focal);
                    /* rotate the aim about the eye's vertical axis: the eye does not move, the shot stays its size */
                    float tx = look[0] - c.eye.x, tz = look[2] - c.eye.z;
                    float se = sinf(err), ce = cosf(err);
                    look[0] = c.eye.x + tx * ce - tz * se;
                    look[2] = c.eye.z + tx * se + tz * ce;
                    c = cam_make(c.eye, v3(look[0], look[1], look[2]), sh->fov, RW, RH);
                    if (getenv("WU_CAMDBG"))
                        fprintf(stderr, "aim: x was %.2f, yawed %.1f deg\n", (double)xf, (double)(err * 57.29578f));
                }
            }
        }

        /* THE ENVELOPE COMES FROM THE WORD ON SCREEN, NOT FROM A STALE TABLE. TOON_ENV is 1555 samples at 60 Hz for a
           25.9 s film - correct length, wrong content: nothing in the C build regenerates it, so at 30 fps frame 210
           indexes TOON_ENV[420] which is 0.000 while the caption reads "louder". tools/audio_rms.c measured the result
           as correlation 0.031 and nobody could see why from the picture. film_caption_at is the authority on which word
           is live - the same call the caption target uses - so the envelope is that word's window times a syllable
           shape. The table stays for the films that still generate one; this film asks the document. */
        float env;
        {
            float al = 0.0f;
            const char *cap = film_caption_at(fl, t, &al);
            env = (cap && cap[0] && al > 0.0f) ? 0.85f * al * toon_syllable(t) : 0.0f;
            if (getenv("WU_ENVDBG"))
                fprintf(stderr, "envd %d t %.2f cap '%s' alpha %.2f env %.3f\n", (int)fr.frame, (double)t,
                        cap && cap[0] ? cap : "-", (double)al, (double)env);
        }
        /* TIMELINE DUMP. The frame numbers in this file have been quoted in reports while the engine's own shot index and
           frame counter disagreed with a parse of toon_script.h -- "shot 8, local 3.01" where the parse said shot 1, and
           --from=200 printing frame 20. Rather than keep reasoning from a parse, this walks the real loop and prints what
           the renderer believes, one line per frame, and renders nothing. */
        if (getenv("WU_DUMP_TIMELINE")) {
            fprintf(stderr, "t %u shot %d talker %d line %d local %.3f env %.3f\n",
                    (unsigned)fr.frame, fr.shot, sh->talker, sh->line, (double)fr.local, (double)env);
            continue;
        }
        if (k == k0 && getenv("TOON_PROBE")) {
            float sx0, sy0, sz0, sx1, sy1, sz1;
            V3 v0 = cam_view(&c, v3(sh->ax, 0.0f, sh->az));
            V3 v1 = cam_view(&c, v3(sh->ax, 1.92f, sh->az));
            cam_project(&c, v0, &sx0, &sy0, &sz0);
            cam_project(&c, v1, &sx1, &sy1, &sz1);
            /* THE HORIZONTAL IS THE MISSING HALF OF THIS PROBE. feet/head say how TALL the subject is in frame, which a
               body standing at the right edge with a shoulder outside still passes -- the off-centre portrait shipped
               four times while this line read "frac 0.65". x is the subject's centre as a fraction of frame width:
               0.5 is centred, and outside 0.18-0.82 is the defect the eye keeps catching and the gate never saw. */
            printf("toon: shot %d feet y=%.1f head y=%.1f of %d (frac %.2f) x %.2f dist %.2f%s\n",
                   fr.shot, (double)sy0, (double)sy1, RH, (double)((sy0 - sy1) / (double)RH),
                   (double)(sx0 / (double)RW),
                   (double)vlen(vsub(v3(sh->ax, 1.0f, sh->az), c.eye)),
                   (sx0 / (double)RW < 0.18 || sx0 / (double)RW > 0.82) ? "  <- OFF CENTRE" : "");
        }

        /* staging: walk shots interpolate between the two marks, standing shots have them equal */
        /* stand ON the road, not behind it. Road and crossing paint sit at y = 0.02-0.032, the cast was placed at
           y = 0, so every foot was buried under the surface and the pavement drew in front of it — which reads as
           the character floating a few centimetres above the street. */
        /* THE STREET LANE'S FLOOR IS NOT THE ROOM'S. The city and rail sets paint their near pavement at y = 0.22; the
           cast has always stood at 0.034, so in every street shot the pavement plane cut the legs off at the knee and the
           contact cone under the feet sat 19 cm underground -- which is why the hero looked like he was floating while the
           crowd (drawn by the street module, at the pavement's own height) had contact. Stand on the surface you are in. */
        const int street_lane = (sh->set == WU_SET_CITY || sh->set == WU_SET_RAIL || sh->set == WU_SET_WORKSHOP);
        const float stand_y = street_lane ? 0.226f : 0.034f;
        V3 pa, pb;
        /* WHERE THE CAST STANDS, from the one rule the solver also measures with (toon_cast_place): A on his
           authored path, B on the shot's look point, no standing-room offset yet (the decision is made a few lines
           down), then B kept a shoulder's width from A. Moving a mark 56 m off the set is a missing value, not a
           staging choice, and the rule snaps it to the look point. */
        toon_cast_place(&pa, &pb, sh->ax, sh->az, sh->bx, sh->bz, u, sh->cx, sh->cz, stand_y, 0, 0.0f, 0.0f,
                        c.eye.x, c.eye.z);
        /* A HEAD CLOSE-UP IS AIMED AT THE MAN, NOT AT THE MARK. The generator solved the lens for the authored
           mark, and the mark is not where the actor is: the walk rule interpolates him between marks, the framing
           guard re-aims, and standing room shifts him. At 8 m none of that is visible; at 0.5 m it is a picture of
           empty pavement. Unreal's Look At node takes a socket on the animated mesh for exactly this reason -- the
           target is the thing, not the plan. Everything here is recomputed from pa, the position the cast rule just
           produced, and from the shot's own lens. */
        if (0 && sh->head_frame) {   /* DISABLED: THE DUPLICATE. Two head solves exist in this file -- this prologue one and
                                        the last-writer one below -- and a fill change reached one while an approach change
                                        reached neither, which is the signature of editing a path that is not live. Kept as a
                                        marker so nobody re-adds a third; delete outright once the late solve is trusted. */
            /* 0.40, not 0.30: the skull is scaled with the body when it is placed. Measured off the frame above --
               at 0.55 m a 0.40 m head overfilled the picture, which is what a 0.30 assumption does to a 0.40 head. */
            const float skull = 0.40f;
            float fill = (sh->head_fill > 0.25f && sh->head_fill < 1.10f) ? sh->head_fill : 0.75f;
            float hid = sh->fov * 3.14159265f / 360.0f;
            float d = skull / (2.0f * tanf(hid) * fill);
            if (d < 0.42f) d = 0.42f;
            /* STAND IN FRONT OF THE FACE, NOT IN FRONT OF THE BODY. The approach vector used to be the lens's own
               side of the actor, which is where the BODY is front-lit from -- but this shot turns the man 102 degrees, so
               his face points across the street and the camera framed the back of his skull. yaw 0 faces the lens
               (filmc's own convention), so the facing direction is (sin yaw, cos yaw); the close-up stands there, swung
               20 degrees for a three-quarter rather than a passport photo. */
            const float yaw3 = sh->ayaw + 0.35f;
            float vx = sinf(yaw3), vz = cosf(yaw3);
            float vl = sqrtf(vx * vx + vz * vz);
            if (vl < 1e-4f) { vx = 0.0f; vz = 1.0f; vl = 1.0f; }
            /* AIM AT THE FACE PLANE, NOT AT THE SPINE. The head is turned, so the face sits ~0.19 m in front of the body
               axis along the actor's own forward; aiming at the axis put the eye at the edge of frame and the nose off it. */
            look[0] = pa.x + sinf(sh->ayaw) * 0.19f;
            look[2] = pa.z + cosf(sh->ayaw) * 0.19f;
            /* THE SKULL SITS AT 1.76 IN WORLD TERMS, not 1.53 above the mark: pa.y is the ground contact the cast
               rule reports (0 on the pavement), so adding 1.53 aimed the lens at the chest and filled the frame with
               shirt. Height is measured from the ground the body stands on. */
            /* THE CAST IS 2.57 m TALL ON SCREEN, NOT 1.92. dist_for_size has known this for a while (its comment
               measures hair row 288 to sole row 970 at 6.64 m), and 1.76 is the skull centre in the MESH's own units --
               the body is scaled on placement, so 1.76 put the lens at the collar and the face sat above the top edge.
               2.36 is that same skull centre after the scale. */
            look[1] = (pa.y > 0.05f ? pa.y : 0.0f) + (getenv("WU_HEAD_Y") ? (float)atof(getenv("WU_HEAD_Y")) : 1.70f);
            /* THE FACE IS ON THE OTHER SIDE OF THE SKULL. Standing 0.55 m from the head on the lens's own side framed
               a blank yellow cap: build_face draws the features on the head's -z plane, so a close-up has to stand in
               front of the face, not in front of the body. Flipping the approach vector puts the lens where the eyes
               are looking. At 8 m the difference was invisible; at half a metre it is the whole shot. */
            /* WRITE IT INTO THE SHOT'S OWN CAMERA ARRAYS. Everything downstream -- the travel, the sway, the push,
               the guard's rebuild -- reconstructs the lens from cam[] and look[], so a cam_make() here that only
               touched the local `c` was overwritten one statement later and the close-up rendered as the wide it
               replaced. The override has to land where the pipeline reads. */
            cam[0] = look[0] + vx / vl * d;
            cam[1] = look[1] + 0.02f;
            cam[2] = look[2] + vz / vl * d;
            c = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, RW, RH);
            /* THE ARRAY IS THE REAL CAMERA. Line 668 says the pipeline reconstructs the lens from cam[] and
               look[], which is why a solve that writes only the struct gets discarded -- the same fault the
               prologue path had. Write BOTH: c is what this frame draws with, cam[] is what a later rebuild reads. */
            cam[0] = c.eye.x; cam[1] = c.eye.y; cam[2] = c.eye.z;
            if (getenv("WU_CAMARR")) fprintf(stderr, "camarr cam[] (%.2f,%.2f,%.2f) c.eye (%.2f,%.2f,%.2f)\n",
                (double)cam[0],(double)cam[1],(double)cam[2],(double)c.eye.x,(double)c.eye.y,(double)c.eye.z);
            if (getenv("WU_HEADDBG2"))
                fprintf(stderr, "headdbg pa (%.2f,%.2f,%.2f) eye (%.2f,%.2f,%.2f) look (%.2f,%.2f,%.2f) d %.2f fov %.1f\n",
                        (double)pa.x, (double)pa.y, (double)pa.z, (double)c.eye.x, (double)c.eye.y, (double)c.eye.z,
                        (double)look[0], (double)look[1], (double)look[2], (double)d, (double)sh->fov);
        }
        if (getenv("WU_YAW_DEBUG") && k == k0)
            fprintf(stderr, "shot %d ayaw %.2f rad (%.0f deg) az %.2f cam z %.2f  facing %s\n", (int)fr.shot,
                    (double)sh->ayaw, (double)(sh->ayaw * 57.2958f), (double)sh->az, (double)c.eye.z,
                    cosf(sh->ayaw) > 0 ? "AWAY from camera" : "TOWARD camera");

        FilmShot drawn_shot = fs;
        film_set_lamp(sh->lamp);
        /* THE LAMP IN THE WOODS. `lamp` above is the rail signal's three lenses and does nothing on this set, which is
           why THE LAMP HILL lit a lamp that was never in frame. `post` is the fixture the film is named after. */
#ifdef TOON_HAS_POST
        film_set_post(sh->post);
#endif
        film_set_train(sh->train_x10, sh->train_two);
#ifdef TOON_HAS_RAIN
        film_set_wet((fr.shot < (int)(sizeof TOON_RAIN / sizeof TOON_RAIN[0])) ? TOON_RAIN[fr.shot] : 0);
#else
        film_set_wet(0);
#endif
        /* NOT inside the rain guard. Nesting this in #ifdef TOON_HAS_RAIN meant a film without weather never set
           the flag, so the woods mark silently never drew in a dry film -- exactly the failure mode this codebase
           has hit before with #ifdef on a name that is a macro in one film and absent in another. */
#ifdef TOON_HAS_CHALK
        if (getenv("WU_MARK_DEBUG") && k == k0)
            fprintf(stderr, "chalk-call frame %d shot %d value %d\n", (int)k, (int)fr.shot,
                    (fr.shot < (int)(sizeof TOON_CHALK / sizeof TOON_CHALK[0])) ? TOON_CHALK[fr.shot] : -1);
        film_set_mark((fr.shot < (int)(sizeof TOON_CHALK / sizeof TOON_CHALK[0])) ? TOON_CHALK[fr.shot] : 0);
#else
        film_set_mark(0);
#endif
        film_set_car(sh->car_x);
        film_set_stand(sh->stand_on);
#ifdef TOON_HAS_COVER
        film_set_cover(sh->cover_on);
        film_set_signmode(sh->signmode);
#endif
#ifdef TOON_HAS_HYDRANT
        film_set_hydrant(sh->hy_body, sh->hy_cap);
#endif
#ifdef TOON_HAS_CENTRE
        film_set_centre(sh->centre_mode);
#endif
#ifdef TOON_HAS_CROSSWALK
        film_set_crosswalk(sh->cross_on, sh->beacon_on);
#endif
        /* NO MORE #ifdef. The guard existed because a film's generated header might not carry the field, so the bus was
           compiled out of every film whose record disagreed with the renderer -- and since the header and the shared
           struct had drifted, that was every film. bus_mode is in tools/toon_shot.h now, last in the record so no
           existing positional initialiser moved. */
        film_set_bus(sh->bus_mode);
        {
            /* THE BUS ARRIVES. The document carries ONE bus_z per shot, so the vehicle sat parked for the whole take and
               the beat whose line is "The bus came" showed a bus that had already come and stopped. The approach is derived
               from the shot's own clock - fr.local over sh->dur, eased so it decelerates into the kerb - which needs no new
               document field and no change to the generated header. 3.2 m over the shot at 12 frames reads as a pull-up,
               not a lurch. */
            float bu = sh->dur > 0.01f ? fr.local / sh->dur : 0.0f;
            if (bu < 0.0f) bu = 0.0f;
            if (bu > 1.0f) bu = 1.0f;
            float bease = bu * bu * (3.0f - 2.0f * bu);
            float bz = sh->bus_z + (sh->bus_mode > 0 ? 3.2f * (1.0f - bease) : 0.0f);
            film_set_bus_place(sh->bus_x, bz);
        }
        if (getenv("WU_BUSDBG")) fprintf(stderr, "bus set shot %d mode %d x %.2f z %.2f\n", (int)fr.shot, sh->bus_mode, (double)sh->bus_x, (double)sh->bus_z);
        /* REFRAME A SHOT THAT HIDES ITS SUBJECT -- decided once per shot, from the SHOT. The search used to run on the
           first frame of the shot that this process happened to render, with that frame's lens and mark: `./film10
           --from=110 --to=110` chose one angle for shot 0 and a full render chose another, so the same frame was two
           different pictures depending on what was asked for first, and an angle that rescued the opening could
           abandon the ending. toon_vis.c measures the first, middle and last frame of the shot for each candidate and
           owns the reasoning; this loop only says when, and applies one answer to every frame of the shot. */
        static ToonReframe g_rf[128];
        static int g_rf_done[128];
        /* A CLOSE-UP IS NOT A HIDDEN SUBJECT. The reframe guard exists for a wide that put the man behind the stand or
           under a crowd body: it measures how much of the actor the frame shows and, if too little, swings the camera.
           At 0.73 m a HEAD fills the frame and the body does not, so the guard fires on every frame of a close-up and
           backs the lens out to a wide -- which is why the head shots kept rendering as full figures with a big head at
           the top. The guard has nothing to say about a shot whose framing is deliberately the head. */
        if (sh->head_frame) { g_rf_done[fr.shot & 127] = 1; }
#ifdef TOON_HAS_CROWD
        film_set_crowd(sh->crowd);   /* ranks behind the subject, authored per shot */
#endif
        if (toon_autofix_on() && sets && !ins && !g_rf_done[fr.shot & 127]) {   /* !ins: see toon_insert.h */
            ToonReframeReq rq;
            memset(&rq, 0, sizeof rq);
            rq.shot = &fs; rq.sets = sets;
            /* BOTH BODIES. The solver protects the body the frame's verdict will name (toon_vis_pick), so it has to
               have both to pick between -- before item 31 it was handed A and measured A for the whole shot, and on
               ./toon shot 14 it scored a shot "0.00 visible" while every frame's verdict named B at 1.00. */
            rq.actor = A; rq.actor_b = B; rq.pose_b = sh->pose_b; rq.byaw = sh->byaw;
            rq.index = fr.shot; rq.W = RW; rq.H = RH;
            rq.placeholder = placeholder; rq.night = sh->night; rq.pose = sh->pose_a;
            rq.dur = sh->dur; rq.t0 = t - fr.local;
            rq.ax = sh->ax; rq.az = sh->az; rq.bx = sh->bx; rq.bz = sh->bz; rq.cx = sh->cx; rq.cz = sh->cz;
            rq.stand_y = stand_y; rq.ayaw = sh->ayaw; rq.motion = motion;
            rq.glow_gain = glow_gain;
            if (getenv("WU_SHOTDBG"))
                fprintf(stderr, "shot %d marks a(%.2f,%.2f) b(%.2f,%.2f) c(%.2f,%.2f) cam(%.2f,%.2f,%.2f)\n",
                        fr.shot, (double)sh->ax, (double)sh->az, (double)sh->bx, (double)sh->bz,
                        (double)sh->cx, (double)sh->cz, (double)sh->cam[0], (double)sh->cam[1], (double)sh->cam[2]);
            /* THE SOLVER DOES NOT FRAME TWO PEOPLE. It turns the lens around whichever body it picks and refuses
               angles where one is occluded -- but a body pushed outside the frame is never rasterised, so it is never
               counted as hidden, and it scored a half-visible second person 1.00 and called the shot clear. Until the
               visibility metric knows about the crop, a shot that declares a second body keeps the framing its document
               authored: `"look"` between the pair, `size` chosen to hold both. Printed, not silent. */
            if (sh->pose_b > 0 && !getenv("WU_RF_TWOSHOT")) {
                if (getenv("WU_RF_DEBUG"))
                    fprintf(stderr, "reframe: shot %d is a two-shot (pose_b %d) -- document framing kept, solver skipped\n",
                            fr.shot, sh->pose_b);
            } else if (toon_reframe_solve(&rq, &g_rf[fr.shot & 127])) {
                const ToonReframe *rf = &g_rf[fr.shot & 127];
                if (rf->room)
                    fprintf(stderr, "standing room: shot %d, no angle cleared it; %c's mark moved %.1f m toward the "
                                    "lens, subject %.2f visible over %d sample(s)\n",
                            fr.shot, rf->who ? 'B' : 'A', 0.5 * (double)rf->room, (double)rf->vis, rf->samples);
                /* THE BODY AND THE SAMPLE ARE PRINTED, not just the number: the number is the worst sample's
                   visibility OF ONE BODY, and a reader (or a gate) that does not know which body cannot tell whether
                   the search and the verdict are talking about the same character. */
                fprintf(stderr, "autofix shot %d: chose %.0f deg, subject %.2f visible (actor %c at u %.2f, worst of "
                                "%d sample(s))\n",
                        fr.shot, (double)(rf->az * 57.2958f), (double)rf->vis, rf->vis_who ? 'B' : 'A',
                        (double)rf->worst_u, rf->samples);
                g_rf_done[fr.shot & 127] = 1;
            }
        }
        if (toon_autofix_on() && g_rf_done[fr.shot & 127]) {
            const ToonReframe *rf = &g_rf[fr.shot & 127];
            /* THE MARK THAT MOVES IS THE ONE THE SOLVER PROTECTED. Standing room used to shift A unconditionally, so a
               shot whose subject was B would have walked the background actor toward the lens. The pair is re-placed
               by the rule the solver measured with, so the separation is recomputed from the moved mark rather than
               left where the other body used to be. */
            if (rf->off_x != 0.0f || rf->off_z != 0.0f)
                toon_cast_place(&pa, &pb, sh->ax, sh->az, sh->bx, sh->bz, u, sh->cx, sh->cz, stand_y,
                                rf->who, rf->off_x, rf->off_z, c.eye.x, c.eye.z);
            if (rf->az != 0.0f) {
                float sx = 0.5f * (sh->ax + sh->bx), sz = 0.5f * (sh->az + sh->bz);
                float rx0 = cam[0] - sx, rz0 = cam[2] - sz, a = rf->az;
                cam[0] = sx + rx0 * cosf(a) - rz0 * sinf(a);
                cam[2] = sz + rx0 * sinf(a) + rz0 * cosf(a);
                c = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, RW, RH);
            }
        }
        /* WHAT SIZE THE FRAME ACTUALLY GETS. The ladder lives in the generator as a camera distance, and three things
           stand between that distance and the picture: the framing guard's re-aim, backing the eye out of the
           shopfront stand, and the travel/sway in toon_lens_at. The guard decides with toon_framing_holds, so the
           landed number is measured with the same function on the final camera -- one line per shot, on its first
           frame, or 23 answers turn into 69. A film whose every line reads 0.60 is a film with one setup. */
        /* THE LADDER MUST SURVIVE THE GUARD. The generator asks for a size by placing the eye at a distance, and the
           framing guard then re-aims and backs the eye out of whatever it thinks it is standing in -- so an authored
           0.60 landed at 0.47 and a 0.42 at 0.33, and a four-class ladder arrived as one medium shot. That is why every
           frame of this film looked the same. The guard's own measure is the truth, so close the loop on it: move the eye
           along the view ray until toon_framing_holds reports the size the beat asked for. Bounded to two metres either
           side and stopped early when the guard refuses the shot outright. */
#ifdef TOON_SHOT_WANT
        if (sh->want > 0.02f) {
            for (int it = 0; it < 7; ++it) {
                float fa = 0.0f;
                if (!toon_framing_holds(&c, sh->ax, sh->az, &fa)) break;
                if (fabsf(fa - sh->want) < 0.025f) break;
                const float d = sqrtf((c.eye.x - sh->ax) * (c.eye.x - sh->ax) +
                                      (c.eye.z - sh->az) * (c.eye.z - sh->az));
                if (d < 0.10f) break;
                float nd = d * (fa / sh->want);          /* the fraction goes as 1/distance for a fixed subject */
                if (nd > d + 2.0f) nd = d + 2.0f;
                if (nd < d - 2.0f) nd = d - 2.0f;
                if (nd < 0.55f) nd = 0.55f;             /* never inside the subject */
                const float k = nd / d;
                c.eye.x = sh->ax + (c.eye.x - sh->ax) * k;
                c.eye.z = sh->az + (c.eye.z - sh->az) * k;
                /* AIM HIGHER AS THE SHOT GETS TIGHTER. Pulling the eye in to reach a 0.60 frame without lifting the aim
                   put the top of the man's head through the top edge -- a close-up of a chin. The authored look is a
                   standing-eye point (about 0.98); a face shot wants the head (about 1.5), and the two blend in over the
                   range where the ladder goes from medium to close. */
                /* WIDE SHOTS SIT LOW IN FRAME. With the aim at standing-chest height the men landed in the top half and
                   more than half the picture was empty asphalt. Raising the aim drops the subject down the frame, so a wide
                   aims 30 cm above the chest. */
                float aimy = look[1] + (sh->want < 0.30f ? 0.30f : 0.0f);
                if (sh->want > 0.30f) {
                    float f2 = (sh->want - 0.30f) / 0.35f;
                    if (f2 > 1.0f) f2 = 1.0f;
                    aimy = look[1] + (1.62f - look[1]) * f2;   /* 1.62, not 1.52: at 1.52 the hair still touched the top edge */
                }
                c = cam_make(c.eye, v3(look[0], aimy, look[2]), sh->fov, RW, RH);
            }
        }
        /* THE AIM HAS TO BE APPLIED EVEN WHEN THE SIZE IS ALREADY RIGHT. It was computed inside the size loop, and that
           loop exits on its first test when the framing already matches the ask -- so on every wide shot, where the size
           lands without correction, the aim was never recomputed and the men stayed pinned to the top of the frame. Proven
           by a byte-identical frame after the change. Applied here, once, outside the loop. */
        {
            float ay = look[1];
            if (sh->want < 0.30f) ay = look[1] + 0.30f;
            else {
                float f2 = (sh->want - 0.30f) / 0.35f;
                if (f2 > 1.0f) f2 = 1.0f;
                ay = look[1] + (1.62f - look[1]) * f2;
            }
            c = cam_make(c.eye, v3(look[0], ay, look[2]), sh->fov, RW, RH);
        }
#endif
        /* THE LAST WRITER WINS, SO THE HEAD SOLVE GOES LAST. Everything above rebuilds the lens: the guard's swing, the
           stand's back-off, and finally the size ladder's re-aim at 0.30-0.65 of frame -- which, on a close-up, aims at
           the chin and hands back a body shot. This is the same solve as the one in the shot prologue, applied after the
           last cam_make in the frame's path, which is the only place an override survives. */
        if (sh->head_frame) {
            const float skull = 0.40f;
            float fill = (sh->head_fill > 0.25f && sh->head_fill < 1.10f) ? sh->head_fill : 0.55f;
            if (getenv("WU_HEAD_FILL")) fill = (float)atof(getenv("WU_HEAD_FILL"));
            float d = skull / (2.0f * tanf(sh->fov * 3.14159265f / 360.0f) * fill);
            if (d < 0.42f) d = 0.42f;
            float hy = (pa.y > 0.05f ? pa.y : 0.0f) + (getenv("WU_HEAD_Y") ? (float)atof(getenv("WU_HEAD_Y")) : 1.76f);
            float fx = sinf(sh->ayaw), fz2 = cosf(sh->ayaw);
            look[0] = pa.x + fx * 0.16f;
            look[1] = hy;
            look[2] = pa.z + fz2 * 0.16f;
            /* STAND IN FRONT OF HIM. yaw 0 faces the lens, so the actor's own forward is (sin, cos) AWAY from the
               camera -- placing the lens there frames the back of his head, which is exactly what frame 430 showed once
               the emit/struct bug stopped overriding this path. Negated, with the 20-degree three-quarter kept. */
            float ax = sinf(sh->ayaw + 0.18f), az2 = cosf(sh->ayaw + 0.18f);   /* 20 deg put the far edge of the skull
                                                     against the frame edge on the turn beat; 10 deg keeps the face centred */
            float al = sqrtf(ax * ax + az2 * az2);
            c = cam_make(v3(look[0] + ax / al * d, look[1] + 0.02f, look[2] + az2 / al * d),
                         v3(look[0], look[1], look[2]), sh->fov, RW, RH);
            if (getenv("WU_HEADDBG2"))
                fprintf(stderr, "headdbg-late eye (%.2f,%.2f,%.2f) look (%.2f,%.2f,%.2f) d %.2f\n",
                        (double)c.eye.x, (double)c.eye.y, (double)c.eye.z,
                        (double)look[0], (double)look[1], (double)look[2], (double)d);
        }
        { static int tbl; if (getenv("WU_TBL") && !tbl) { tbl = 1;
            for (int i = 0; i < TOON_SHOT_N; i++)
                fprintf(stderr, "tbl %d bus %d head %d fill %.3f bx %.2f bz %.2f\n", i,
                        TOON_SHOT[i].bus_mode, TOON_SHOT[i].head_frame, (double)TOON_SHOT[i].head_fill,
                        (double)TOON_SHOT[i].bus_x, (double)TOON_SHOT[i].bus_z); } }
        if (getenv("WU_CAM2")) fprintf(stderr, "camafter shot %d eye (%.2f,%.2f,%.2f) fov %.1f head %d\n",
                                       fr.shot, (double)c.eye.x,(double)c.eye.y,(double)c.eye.z,(double)sh->fov, sh->head_frame);
        toon_report_size(&c, sh, fr.shot);
        const int profL = getenv("WU_PROF") != NULL;
        double pl0 = profL ? wu_now() : 0.0;
        frame_clear(&f, 34, 38, 46);
        glow_clear(&f);
        toon_sky_paint_night(&f, t, sh->night);   /* night is a mode of the sky, not an absence of one */

        FilmLightReq lr;
        lr.set = sh->set; lr.night = sh->night;
        lr.strength = film_world_light_strength(sh->set, sh->night, sh->light_strength);
        lr.dist = film_world_light_dist(sh->set, sh->night, sh->light_dist);
        lr.key_gain = 1.0f; lr.bounce = 14.0f; lr.bounce_y = -1.0f;
        /* the key sits in front of whoever is talking, at head height and a little above: a key between two
           people at waist height lights the floor and leaves both faces in shadow, which is what the first
           pass of this film actually rendered. */
        V3 talk_at = (sh->talker == 2) ? pb : pa;
        lr.key_pos[0] = talk_at.x * 0.6f;
        lr.key_pos[1] = 2.55f;
        lr.key_pos[2] = talk_at.z + 2.1f;
        if (sh->set == WU_SET_WOODS) lr.key_pos[0] = lr.key_pos[1] = lr.key_pos[2] = 0.0f;
        /* THE KEY'S COLOUR IS THE DOCUMENT'S WHEN IT SAYS ONE. These three lines used to be unconditional, and
           FilmLight has carried key/fill/rim since it was written: the record could hold a sodium key and the renderer
           overwrote it with 1.0/0.96/0.90 for every shot of every film. Zero means "the renderer's default", so every
           document written before this changes by exactly nothing. */
#ifdef TOON_HAS_KEYCOL
        /* THE KEY'S COLOUR IS THE DOCUMENT'S WHEN IT SAYS ONE (zero = the renderer's default, so nothing changes for a
           film that never sets it). A script that predates the field expands to the defaults alone. */
        const int has_lc = (sh->key[0] || sh->key[1] || sh->key[2]);
        lr.key[0]  = has_lc ? sh->key[0]  : 1.00f; lr.key[1]  = has_lc ? sh->key[1]  : 0.96f; lr.key[2]  = has_lc ? sh->key[2]  : 0.90f;
        lr.fill[0] = has_lc ? sh->fill[0] : 0.62f; lr.fill[1] = has_lc ? sh->fill[1] : 0.68f; lr.fill[2] = has_lc ? sh->fill[2] : 0.82f;
        lr.rim[0]  = has_lc ? sh->rim[0]  : 0.78f; lr.rim[1]  = has_lc ? sh->rim[1]  : 0.80f; lr.rim[2]  = has_lc ? sh->rim[2]  : 0.92f;
#else
        lr.key[0] = 1.00f; lr.key[1] = 0.96f; lr.key[2] = 0.90f;
        lr.fill[0] = 0.62f; lr.fill[1] = 0.68f; lr.fill[2] = 0.82f;
        lr.rim[0] = 0.78f; lr.rim[1] = 0.80f; lr.rim[2] = 0.92f;
#endif
        rig_free(rig);
        lr.sky = &fs.sky;    /* the document may ask the set's ambient to follow its sky (FilmSky.amb_from_sky) */
        rig = film_light_build(&f, &c, &lr);
        rig_apply(rig, &f);
        film_light_after(&f, &c, sh->set, sh->night);
        if (profL) fprintf(stderr, "PROF clear+sky+light %6.1f ms\n", 1000*(wu_now()-pl0));

        /* The character is NOT put in the shadow map: he is inside his own map at 512-1024 texels, and the blocky
           self-shadow crawling over his face is the "all of the shadows look weird" complaint. NULL means cast none,
           receive none; a flat-lit figure with a clean contact shadow reads better in this style. */
        const int prof = getenv("WU_PROF") != NULL;
        double pt0 = prof ? wu_now() : 0.0;
        film_set_night(sh->night);
        film_build_set(&f, &c, &drawn_shot, sets, fr.local, sh->dur, glow_gain, NULL, pa, sh->night);
        double pt1 = prof ? wu_now() : 0.0;

        /* THE LENS CAN BE INSIDE THE SET AND NOTHING SAYS SO. themark's mark insert (look target -2.43,1.6,-2.86 at size
           0.9) put the eye inside a canopy and rendered a frame of pure neon green with a brown slab across it -- a broken
           shot that no test caught, because every gate looks at luma and geometry counts, not at where the eye ended up.
           Sample the world-position buffer: if the nearest surface is closer than a near plane, the camera is inside
           something and the shot is not the shot the document describes. */
        { static int g_cam_probe[128];
          if (f.gwp && !g_cam_probe[fr.shot & 127]) {
              g_cam_probe[fr.shot & 127] = 1;
              float best = 1e9f; int bu = 0, bv = 0;
              for (int sy = 1; sy <= 3; ++sy) {
                  for (int sx = 1; sx <= 3; ++sx) {
                      const int px = f.w * sx / 4, py = f.h * sy / 4;
                      const float *w = &f.gwp[((size_t)py * (size_t)f.w + (size_t)px) * 3];
                      if (w[0] == 0.0f && w[1] == 0.0f && w[2] == 0.0f) continue;    /* sky, nothing written */
                      const float dx = w[0] - c.eye.x, dy = w[1] - c.eye.y, dz = w[2] - c.eye.z;
                      const float d = sqrtf(dx * dx + dy * dy + dz * dz);
                      if (d < best) { best = d; bu = px; bv = py; }
                  }
              }
              if (getenv("WU_CAMPROBE")) {
                  float cu = 0, cv = 0, cz = 0;
                  cam_project(&c, cam_view(&c, v3(-2.43f, 1.57f, -2.844f)), &cu, &cv, &cz);
                  fprintf(stderr, "toon: campobe chalk projects u %.0f v %.0f z %.2f (frame %dx%d)\n",
                          (double)cu, (double)cv, (double)cz, f.w, f.h); }
              if (getenv("WU_CAMPROBE"))
                  fprintf(stderr, "toon: campobe shot %d gwp %d best %.3f m at (%d,%d) eye %.2f %.2f %.2f\n", fr.shot,
                          f.gwp != NULL, (double)best, bu, bv, (double)c.eye.x, (double)c.eye.y, (double)c.eye.z);
              if (best < 0.35f)
                  fprintf(stderr, "toon: shot %d LENS INSIDE GEOMETRY -- nearest surface %.3f m at (%d,%d); this frame is "
                                  "not the shot the document describes\n", fr.shot, (double)best, bu, bv);
          } }

        float envA = (sh->talker == 1) ? env : 0.0f;
        float envB = (sh->talker == 2) ? env : 0.0f;
        /* A FIGURE THAT TRAVELS AND DOES NOT WALK IS SLIDING FURNITURE. The gait existed -- P_WALK swings the legs
           0.55 rad, counter-swings the arms and rolls the spine -- but it was reachable only by authoring pose 4 by
           hand, and no film ever did: every moving shot in every film carried a standing pose along its path, feet
           planted, which is why five films of "walking" had not one step in them. Motion now decides the pose:
           if the shot has a target, he walks. An authored talk still wins, because a line has to land. */
        int pose_a = sh->pose_a;
        if (fabsf(sh->bx - sh->ax) + fabsf(sh->bz - sh->az) > 0.15f && pose_a != P_TALK) pose_a = P_WALK;
        {   /* ground speed for the stride: the path length over the shot's duration */
            float dxs = sh->bx - sh->ax, dzs = sh->bz - sh->az;
            float sp = sqrtf(dxs * dxs + dzs * dzs) / (sh->dur > 0.01f ? sh->dur : 0.01f);
            {
                /* per-shot phase seed: consecutive cuts of a walking actor must not land on the same footfall */
                float u = 0.37f * (float)fr.shot;
                u -= (float)(int)u;
                toon_actor_gait_phase(A, gait_cycle() * u);
                toon_actor_gait_rate(A, sp);   /* clip rate follows the mark, so the planted foot stays planted on screen */
            }
            toon_actor_pose(A, pose_a, t, envA, motion, sp);
            if (toon_actor_gait_on(A)) {
                /* the planted-foot solver lowered the body; the mark has to follow or he sinks into the ground */
                pa.y -= toon_actor_gait_drop(A);
                if (getenv("WU_GAITDBG"))
                    fprintf(stderr, "gaitdbg shot %d local %.3f drop %.3f pose %d\n", fr.shot, (double)t,
                            (double)toon_actor_gait_drop(A), pose_a);
            }
        }
        toon_actor_pose(B, sh->pose_b, t, envB, motion, 0.0f);
        if (getenv("WU_ACTOR_DEBUG")) {
            const Mesh *mm = cast_mesh(A->c);
            float ylo = 1e9f, yhi = -1e9f, xlo = 1e9f, xhi = -1e9f;
            for (int q = 0; q < mm->n; ++q) for (int k = 0; k < 4; ++k) {
                V3 w = m4_point(m4_trs(pa, sh->ayaw, 1.0f), mm->q[q].v[k]);
                if (w.y < ylo) ylo = w.y;
                if (w.y > yhi) yhi = w.y;
                if (w.x < xlo) xlo = w.x;
                if (w.x > xhi) xhi = w.x;
            }
            fprintf(stderr, "actor B at (%.2f,%.2f) pose %d  |  ", (double)pb.x, (double)pb.z, sh->pose_b);
            fprintf(stderr, "actor at (%.2f,%.2f) scale=%.3f  world x %.2f..%.2f y %.2f..%.2f  cam (%.2f,%.2f,%.2f) fov %.1f\n",
                    (double)pa.x, (double)pa.z, (double)cast_scale(A->c), (double)xlo, (double)xhi,
                    (double)ylo, (double)yhi, (double)c.eye.x, (double)c.eye.y, (double)c.eye.z, (double)sh->fov);
        }
        if (getenv("WU_MOUTH_DEBUG") && (fr.frame % 10) == 0)
            fprintf(stderr, "frame %u shot %d talker %d line %d local %.2f env %.3f envA %.3f\n",
                    (unsigned)fr.frame, fr.shot, sh->talker, sh->line, (double)fr.local, (double)env, (double)envA);
        /* A TALKING CHARACTER MUST NOT HAVE HIS BACK TO THE LENS -- and the MEASUREMENT must use the yaw that was
           drawn. The turn is a function of the yaw, the eye and the mark (toon_lens.h), so the solver can apply it at
           the times it measures; passing sh->ayaw to the report measured a body facing somewhere the frame does not
           contain (film2 shot 2: mask fit 0.81 for A, 0.65 for B, both discarded). */
        /* YAW IS RELATIVE TO THE LENS, NOT TO THE WORLD. The shot's yaw used to be a world azimuth, and the
           face-the-lens correction then flipped every authored profile back to frontal whenever the camera had
           orbited past it -- fourteen of fifteen shots in THE MARK rendered identical. Measured with
           WU_FORCE_YAW: 0 frontal, 90 profile, 180 the back of the head, so the rig turns; only the frame of
           reference was wrong. Now yaw 0 means "facing the camera" and 90 means "profile", whatever the angle. */
        /* THE BODY HAS A WORLD ORIENTATION. It used to be derived from the lens -- lens_yaw + the authored offset,
           corrected so it could never face away -- which means the actor had no orientation of his own: as the
           camera orbited, he turned with it, and the only thing that appeared to move in the frame was the set
           swinging around him. That is the wrong way round. A character stands at a place, facing a direction in
           the world; the camera goes and finds him. A shot with his back to the lens is now a shot with his back to
           the lens, because that is a blocking choice and the renderer must not overrule it.
           WU_LENS_YAW=1 restores the old relative behaviour for comparison. */
        float lens_yaw = atan2f(c.eye.x - pa.x, c.eye.z - pa.z);
        float ayaw = sh->ayaw;
        if (getenv("WU_YAWCMP")) fprintf(stderr, "yawcmp draw %.1f deg cam-bearing %.1f deg diff %.1f\n",
            (double)(ayaw * 57.2958f),
            (double)(atan2f(c.eye.x - pa.x, c.eye.z - pa.z) * 57.2958f),
            (double)((atan2f(c.eye.x - pa.x, c.eye.z - pa.z) - ayaw) * 57.2958f));
        { const char *rel = getenv("WU_LENS_YAW"); if (rel && rel[0] == '1') ayaw = toon_yaw_to_lens(lens_yaw + sh->ayaw, c.eye.x, c.eye.z, pa.x, pa.z); }
        { const char *fy = getenv("WU_FORCE_YAW"); if (fy) ayaw = (float)atof(fy) * 3.14159265f / 180.0f; }
        if (getenv("WU_FACE_DEBUG") && ayaw != sh->ayaw)
            fprintf(stderr, "shot %d: actor turned %.0f deg to face the lens\n", (int)fr.shot,
                    (double)((ayaw - sh->ayaw) * 57.2958f));
        /* the second actor's facing: the lead's rule, applied to him too */
        float lens_yaw_b = atan2f(c.eye.x - pb.x, c.eye.z - pb.z);
        float byaw = sh->byaw;   /* world orientation, same rule as the lead */
        {
            /* THE PARTNER MOVES IN THE SAME TAKE. Only the lead had an interpolated end orientation, so in every two-hander
               one figure turned and the other stood as a statue beside him - worst in the beat where the partner is the one
               who "watched the road and said nothing". Same clock as the bus approach: the partner eases ~7 degrees toward
               the road across the shot, so both men are alive in the same frame. */
            float pu = sh->dur > 0.01f ? fr.local / sh->dur : 0.0f;
            if (pu < 0.0f) pu = 0.0f;
            if (pu > 1.0f) pu = 1.0f;
            float pe = pu * pu * (3.0f - 2.0f * pu);
            if (sh->bus_mode > 0) byaw += 0.12f * pe;
        }
        if (getenv("WU_YAWDBG2"))
            fprintf(stderr, "yawdbg2 shot %d: ayaw %.1f deg  byaw %.1f deg  B at (%.2f,%.2f) pose_b %d\n",
                    (int)fr.shot, (double)(sh->ayaw * 57.2958f), (double)(byaw * 57.2958f),
                    (double)pb.x, (double)pb.z, (int)sh->pose_b);
        { const char *rel = getenv("WU_LENS_YAW"); if (rel && rel[0] == '1') byaw = toon_yaw_to_lens(lens_yaw_b + sh->byaw, c.eye.x, c.eye.z, pb.x, pb.z); }
        toon_look_pair(A, pa, ayaw, B, pb, byaw);
        /* the ground meets the figure: pool drawn after the set, before the body, or it paints over his shoes */
        shadow_contact_at(&f, &c, pa.x, pa.y + 0.02f, pa.z, 1.0f, 0.45f);
        /* WU_HIDE_ACTOR exists because there was no way to isolate the figure: with the set hidden a still shot
           still moved, and nothing could say whether that was the camera or the actor. A renderer without an
           isolate switch makes every motion question a guess. */
        /* IS THE JAW STARVED OR JUST QUIET? A still mouth on a spoken line is two different faults: an envelope that never
           varies, or one that varies and never reaches the draw. WU_ENV_DEBUG prints what is actually passed. */
        if (getenv("WU_ENV_DEBUG") && ((int)k % 3) == 0)
            fprintf(stderr, "env frame %d shot %d A %.3f B %.3f\n", (int)k, fr.shot, (double)envA, (double)envB);
        if (getenv("WU_CAM2")) fprintf(stderr, "camdraw eye (%.2f,%.2f,%.2f) fov %.1f pa (%.2f,%.2f)\n",
                                       (double)c.eye.x,(double)c.eye.y,(double)c.eye.z,(double)sh->fov,(double)pa.x,(double)pa.z);
        if (!getenv("WU_HIDE_ACTOR")) toon_actor_draw(A, &f, &c, pa, ayaw, envA);
        toon_actor_outline(&f, &c, A, pa, ayaw, INK_W);
        if (!getenv("WU_HIDE_ACTOR")) toon_actor_draw(B, &f, &c, pb, byaw, envB);
        toon_actor_outline(&f, &c, B, pb, byaw, INK_W);
        /* SUBJECT VISIBILITY, FROM THE FRAME AS DRAWN. It used to run between the two draws and with the mask at
           yaw 0: B's body was not in the depth buffer when B was measured, so every B reading was 1.00 visible with
           0 hidden, and on a turned character A was measured from a pose nothing rendered (shot 14: 0.67 reported,
           1.00 for the body the lens drew). toon_vis.c owns the rule and the reasoning; this loop only says when. */
        /* THE GLOBAL FRAME, not the shot-local one. fr.frame restarts at 0 in every shot, so a report reading
           "vis frame 0 shot 2" named fifteen different frames of the film -- and a gate that samples a plan by frame
           number cannot tell a reader which frame failed. */
        ToonVisId vid = { (unsigned)k, fr.shot };
        if (getenv("WU_VIS"))
            toon_vis_report(&f, &c, RW, RH, vid, A, pa, ayaw, B, pb, byaw);
        double pt2 = prof ? wu_now() : 0.0;

        shade_pass(&f, &c);
        { const char *e = getenv("WU_ALBDBG");
          if (e) {
              int px = 0, py = 0;
              if (sscanf(e, "%d,%d", &px, &py) == 2 && px >= 0 && py >= 0 && px < f.w && py < f.h) {
                  const size_t i = (size_t)py * (size_t)f.w + (size_t)px;
                  fprintf(stderr, "albdbg: (%d,%d) alb %d,%d,%d gnrm %.2f,%.2f,%.2f z %.2f rgb %d,%d,%d\n", px, py,
                          f.alb[i*3], f.alb[i*3+1], f.alb[i*3+2],
                          (double)f.gnrm[i*3], (double)f.gnrm[i*3+1], (double)f.gnrm[i*3+2], (double)f.zb[i],
                          f.rgb[i*3], f.rgb[i*3+1], f.rgb[i*3+2]);
              }
          } }
        toon_ink_interior(&f);
        double pt3 = prof ? wu_now() : 0.0;

        /* captions are NOT drawn here: they are drawn after the tonemap, or ACES eats the white and the
           type comes out grey. Dust and AA still belong before it. */
        FilmFinishReq fq;
        memset(&fq, 0, sizeof fq);
        fq.fl = NULL; fq.t = t; fq.cam = &c; fq.fps = FPS;
        film_finish_frame(&f, &fq);
        { const char *e = getenv("WU_ALBDBG");
          if (e) {
              int px = 0, py = 0;
              if (sscanf(e, "%d,%d", &px, &py) == 2 && px >= 0 && py >= 0 && px < f.w && py < f.h) {
                  const size_t i = (size_t)py * (size_t)f.w + (size_t)px;
                  fprintf(stderr, "albdbg: after finish (%d,%d) rgb %d,%d,%d\n", px, py,
                          f.rgb[i*3], f.rgb[i*3+1], f.rgb[i*3+2]);
              }
          } }
        double pt4 = prof ? wu_now() : 0.0;

        /* post last: exposure is the calibrated film value, then the fades on top of display bytes */
        /* A SHOT'S EXPOSURE COMES FROM THE DOCUMENT, VIA TOON_EXPO. FilmShot.expo is emitted as the literal 0.850f in
           a positional initialiser that cannot take a new column without re-pairing every argument after it (see the
           filmc comment), so the per-shot value travels as its own table, exactly as rain, score and chalk do. */
        float shot_expo = sh->expo;
#ifdef TOON_HAS_EXPO
        if (fr.shot >= 0 && fr.shot < TOON_SHOT_N) shot_expo = TOON_EXPO[fr.shot];
#endif
        film_post_frame(&f, lin, RW, RH, sh->set, sh->night, shot_expo, (unsigned)(fr.shot * 31 + fr.frame));
        /* the accent sits AFTER the grade (so it mutes the graded colour, not the linear albedo) and BEFORE the rain
           (so the rain is never muted into the ground it is falling on) */
#ifdef TOON_ACCENT_DEG
        if (TOON_ACCENT_DEG >= 0.0f) film_post_accent(&f, TOON_ACCENT_DEG, TOON_ACCENT_KEEP, TOON_ACCENT_WORLD);
#endif
        { const char *e = getenv("WU_ALBDBG");
          if (e) {
              int px = 0, py = 0;
              if (sscanf(e, "%d,%d", &px, &py) == 2 && px >= 0 && py >= 0 && px < f.w && py < f.h) {
                  const size_t i = (size_t)py * (size_t)f.w + (size_t)px;
                  fprintf(stderr, "albdbg: after post (%d,%d) rgb %d,%d,%d\n", px, py,
                          f.rgb[i*3], f.rgb[i*3+1], f.rgb[i*3+2]);
              }
          } }
        /* COMPOSITION, measured AFTER the frame is shaded and graded. Six earlier attempts read rgb before shade_pass
           ran, which is why the actor's mean luma came back as exactly 37.0 on every frame of every film -- a constant,
           not a scene. It reads the graded buffer here, before titles and fades, so a caption is not counted as scenery. */
        if (getenv("WU_VIS"))
            toon_clutter_report(&f, &c, RW, RH, vid, A, pa, ayaw, B, pb, byaw);
        if (prof) {
            double pt5 = wu_now();
            fprintf(stderr, "PROF set %6.1f  actor %6.1f  shade %6.1f  finish %6.1f  post %6.1f  ms\n",
                    1000*(pt1-pt0), 1000*(pt2-pt1), 1000*(pt3-pt2), 1000*(pt4-pt3), 1000*(pt5-pt4));
        }

        /* CONTACT SHADOWS. The room sets have no shadow map, so without this both characters hover a
           centimetre above their own floor. A planar projection is the right tool: hard-edged, one pass,
           and it lands exactly where the key says it should.
           NOT on the street sets. Those hand the cast mesh to film_build_set and get a real shadow map, so the
           planar pass was a second shadow drawn on top of the first — and at the shallow angles these lenses use
           its projection clipped, leaving a spiked black shape lying across the pavement by the character's hand. */
        /* The contact blob lives in the cast mesh (film_cast_body.c), not here: shadow_planar refuses to draw a projected
           surface within 3 cm of its own plane -- 4, 6 and 20 mm all produced zero pixels, 36 mm drew -- so the gap under
           the shoes cannot be closed by lowering the projection, and a hand-rolled raster through shade_tri_x drew nothing
           in either winding. A shallow cone at the feet, inside the mesh, is the one path that works. */
        V3 ld = vnorm(v3(0.0f, -1.0f, -0.45f));
        /* The planar contact shadow is back ON for the street sets. It was disabled when the cast also sat in the
            shadow map — two shadows over each other, the planar one clipping into spikes. The cast is out of the map
            now (its self-shadow was the blocky mess), so this is the only shadow he has and it is the thing that
            stops him floating. */
        int outdoor_set = 0; (void)outdoor_set;
#if TOON_SKY_ON
        /* THE SKY PASS HAD NO CALLER IN THIS PIPELINE. sky_apply is wired in film_draw, which the TOON films do not use, so
           every frame of every TOON film rendered against the set's flat clear colour even once the document could carry a
           backdrop. Called after the set is drawn and before the overlays: it only fills pixels the depth buffer leaves
           empty, so a building or a train still occludes it. Measured on a frame before this call: rows 5/60/140/220 all
           came back at 50.8-50.9 mean with 4.2 std -- a flat band with no gradient at all. */
        if (fs.sky.on > 0) {
            Sky sk;
            SkyStats sst;
            if (sky_from_film(&fs.sky, &sk)) sky_apply(&f, &c, &sk, &sst);
        }
#endif
        /* THE LENS HAD NO APERTURE IN THIS PIPELINE. wu_dof has been in src/ the whole time and film_cut wires it, but no
           TOON film ever reached a focus record, so every frame rendered sharp from the sole to the far street -- which is
           the single biggest difference between these frames and the reference shorts, where the background is a bokeh wall
           and the figure is the only thing in focus (reference 6, 60 s, 44 cuts, every one of them a tight figure against
           a blurred street). The focal plane is the distance to the cast's mark, which is what a real focus puller would
           do on a shot like this; the band is 55% of that distance, and three levels reach a 6 px radius. */
        if (!getenv("WU_NO_DOF")) {
            float fz = cam_view(&c, v3(pa.x, 1.30f, pa.z)).z;
            if (fz > 0.6f) {
                DofParams dp;
                dp.focus_z = fz;
                /* THE BAND EDGE IS THE LINE ACROSS THE KERB. A band of 0.55x focus switches the blur on over a short
                   stretch of depth, so the ground goes from sharp to fully smeared between one paving slab and the next
                   and the transition reads as a line drawn on the set. A band as deep as the focus distance itself gives
                   the ramp the whole mid-ground to happen in, which is what a real lens does.
                   AND THE RADIUS IS A FRACTION OF THE FRAME, not six pixels: 6 px is a strong blur at 720 wide, a
                   suggestion at 2160, and nothing at all at 3840 - the same fault as a hardcoded caption size. It is
                   now the same ANGLE of blur at every resolution. */
                /* THE REFERENCE HAS NO BLUR AT ALL, AND THAT IS THE WHOLE TRICK. Twelve frames of the viral Roblox piece at
                   one every three seconds show sharp, dense sets two or three metres behind the character in every single
                   shot - houses, fence, shop, lamp, all legible - and not one frame with a soft background. The legibility
                   at phone size comes FROM the background being readable, and a 6 px blur destroys exactly the detail that
                   was doing the work. This band is 2.4x the focus distance now, so the whole mid-ground is in focus, and the
                   radius below is a lens softness of about a pixel and a half rather than a smear. */
                dp.band = 2.40f * fz;
                dp.max_radius = 0.0018f * (float)f.w;
                dp.levels = 3;
                DofStats dst; memset(&dst, 0, sizeof dst);
                dof_pass_stats(&f, dp, &dst);
                if (prof) fprintf(stderr, "  dof focus %.2f band %.2f touched %ld mean_coc %.2f peak %.2f\n",
                                  dp.focus_z, dp.band, dst.px, dst.coc_mean, dst.coc_max);
            }
        }
        double ptv = prof ? wu_now() : 0.0;   /* overlay: planar shadows, titles, captions, fade */
        /* SHADOW LENGTH IS A LIGHT ANGLE, NOT AN ALPHA. The rig's sun is shallow, so a projected silhouette ran twice the
           height of the man who cast it and read as a slab lying on the pavement. Flattening the horizontal component of
           the projection direction by half shortens the throw without touching where the shadow starts, which is the
           feet. The contact pools under the shoes are unaffected: they are drawn separately. */
        V3 ld_shadow = v3(ld.x * 0.45f, ld.y, ld.z * 0.45f);
        /* The shadow plane sat 3.6 cm above the road. That lift was there to stop the projected silhouette fighting the
           pavement, but a shoe is thinner than a shoe-and-a-bit, so the figure stood on a shadow it was not touching:
           a gap you read instantly as floating even when nothing else is wrong. 4 mm is above the road, below the
           sole, and the renderer tests depth per pixel, so there is nothing to fight. */
        /* Only an actor the lens can see gets a shadow. A close-up on one of them still had the other's
           silhouette lying across the bottom of the frame, which reads as a hole in the floor. */
        {
            float sx, sy, sz;
            V3 va_ = cam_view(&c, v3(pa.x, 0.9f, pa.z));
            cam_project(&c, va_, &sx, &sy, &sz);
            if (sz > 0.0f && sx > -40.0f && sx < (float)RW + 40.0f && sy > -40.0f && sy < (float)RH + 40.0f)
                if ((g_planar_shadow || getenv("WU_PLANAR")) && !getenv("WU_NO_PLANAR")) shadow_planar(&f, &c, cast_mesh(A->c), m4_trs(pa, sh->ayaw, 1.0f), ld_shadow, pa.y + 0.002f, 0.22f);
            /* ONE ACTOR, ONE SHADOW. On a single-cast shot pb sits on pa, and both planar shadows were drawn on top of
               each other -- two 38% darkenings composited to 62%, which is why the contact shadow read as a hole in the
               platform rather than a shadow on it. The second cast is skipped unless it is genuinely somewhere else. */
            V3 vb_ = cam_view(&c, v3(pb.x, 0.9f, pb.z));
            cam_project(&c, vb_, &sx, &sy, &sz);
            if (sz > 0.0f && sx > -40.0f && sx < (float)RW + 40.0f && sy > -40.0f && sy < (float)RH + 40.0f
                && (fabsf(pb.x - pa.x) > 0.05f || fabsf(pb.z - pa.z) > 0.05f))
                if ((g_planar_shadow || getenv("WU_PLANAR")) && !getenv("WU_NO_PLANAR")) shadow_planar(&f, &c, cast_mesh(B->c), m4_trs(pb, sh->byaw, 1.0f), ld_shadow, pb.y + 0.002f, 0.22f);
        }

        if (sh->fx == 1 && (k % 3) == 0) toon_hud_glitch(&f, (unsigned)(k / 3));
#ifdef TOON_HAS_SCORE
        /* THE RUNNING COUNTER. Reference 8 keeps a score badge at the top of frame for the whole clip; the number is a
           shot property, so it is a parallel table like weather rather than a column in the shot row. */
        if (fr.shot < (int)(sizeof TOON_SCORE / sizeof TOON_SCORE[0])) {
            int sc = TOON_SCORE[fr.shot];
            if (sc) toon_hud_score(&f, "IQ", sc);
        }
#endif

        /* TITLES. Moved to toon_titles.c (item 25): the caption line, the nametag plates and the diagnostic
           panel. The references carry no plates and no panel, but the positioning lived in this loop; the device
           now takes the head anchors and the strings and owns the switches. */
        {
            ToonTitles tq;
            float cap_a = 0.0f;
            memset(&tq, 0, sizeof tq);
            tq.cam = &c; tq.a = pa; tq.b = pb;
            tq.c = v3(sh->tagc[0], sh->tagc[1], sh->tagc[2]);
            tq.tag_a = sh->tag_a; tq.tag_b = sh->tag_b; tq.tag_c = sh->tag_c;
            tq.panel = sh->panel;
            {
                /* WHEN THERE IS A WORD TRACK, NOTHING ELSE GETS TO PUT TEXT ON SCREEN. The fallback printed the whole
                   line whenever no word was current -- so the 1.8 s of silence after a line carried the entire sentence
                   as a caption while nobody was speaking. With a word track the gaps are meant to be empty. */
                /* THE CUE LIST WAS DEAD CODE IN EVERY FILM. A word track is generated for all six films, and the
                   #ifdef below set the caption from the word track ALONE -- so every film_caption() ever added, including
                   the whole-sentence track and the 0.20 s onset lag measured off reference 12, was never drawn. The word
                   track is the right caption for a film with narration, so it stays the default, but the cue list is now
                   reachable on purpose: WU_LABELS=1 prefers it, which is what the one-word-per-shot track needs. */
                const char *wnow = card_mode ? film_card_at(t) : film_word_at(t);
                const char *lab = g_labels ? film_caption_at(fl, t, &cap_a) : NULL;
                (void)lab;      /* used only in the word-track branch below; a film with no word track compiles it out */
#ifdef TOON_WORD_N
                tq.cap = lab ? lab : wnow;
#else
                tq.cap = wnow ? wnow : film_caption_at(fl, t, &cap_a);
#endif
                /* WU_NO_CAP=1: the caption is the only thing that changes between two renders, so its bounding box
                   can be measured instead of guessed at. Colour sampling caught the amber signal lens and his white
                   gloves and reported a 92 px "caption" that was not the caption. */
                if (getenv("WU_NO_CAP")) tq.cap = NULL;
                if (getenv("WU_CAP_DEBUG") && k == k0)
                    fprintf(stderr, "capdbg word_n %d t %.2f wnow '%s' cap '%s'\n",
                            (int)(0
#ifdef TOON_WORD_N
                            +1
#endif
                            ), (double)t, wnow ? wnow : "(null)", tq.cap ? tq.cap : "(null)");
            }
            tq.cap_a = cap_a;
            tq.card_mode = card_mode;
            tq.head_shot = sh->head_frame;
            {
                /* the figure's head and feet, in frame heights, so the caption can step out of the way */
                float sx, sy, sz;
                V3 hv = cam_view(&c, v3(pa.x, pa.y + 1.92f, pa.z));
                if (hv.z > 0.05f) {
                    cam_project(&c, hv, &sx, &sy, &sz);
                    tq.subj_top = sy / (float)f.h;
                    V3 fv = cam_view(&c, v3(pa.x, pa.y, pa.z));
                    if (fv.z > 0.05f) {
                        cam_project(&c, fv, &sx, &sy, &sz);
                        tq.subj_bot = sy / (float)f.h;
                        tq.has_subj = (tq.subj_bot > tq.subj_top);
                    }
                }
            }
            toon_titles_draw(&f, &tq);
        }

        /* NO FADE IN: the first frame must be the picture, not black -- a muted autoplay feed shows that frame first. */
        float fade_in = 0.0f, fade_out = 0.5f, fk = 1.0f;
        {
            /* WEATHER. WU_RAIN=1 turns the screen-space rain pass on for the whole film; the plan
               field that scopes it per shot is not wired yet, and this is the switch the frames were
               checked against. */
            static int rain_env = -1;
            if (rain_env < 0) { const char *e = getenv("WU_RAIN"); rain_env = (e && e[0] == '1') ? 1 : 0; }
#ifdef TOON_HAS_RAIN
            int rain_shot = (fr.shot < (int)(sizeof TOON_RAIN / sizeof TOON_RAIN[0])) ? TOON_RAIN[fr.shot] : 0;
#else
            int rain_shot = 0;
#endif
            if (getenv("WU_WET_DEBUG") && k == k0) fprintf(stderr, "wet-debug shot %d rain %d env %d\n", fr.shot, rain_shot, rain_env);
            if (rain_shot > 0 || rain_env) film_post_rain(&f, t, 0.55f);
        }
        if (fade_in > 0.0f && t < fade_in) fk = t / fade_in;
        if (total - t < fade_out) fk = (total - t) / fade_out;
        film_post_fade(&f, fk);
        if (prof) fprintf(stderr, "PROF overlay %6.1f ms\n", 1000*(wu_now()-ptv));
        double pts = prof ? wu_now() : 0.0;

        const Frame *wfr = &f;
        if (SS > 1) {
            /* BOX FILTER, one pass. Four samples per output pixel at SS=2 means each output channel is the mean of a
               2x2 block in the framebuffer; there is no kernel and no ringing. */
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) {
                    int acc[3] = { 0, 0, 0 };
                    for (int sy = 0; sy < SS; ++sy)
                        for (int sx2 = 0; sx2 < SS; ++sx2) {
                            const uint8_t *q = f.rgb + ((size_t)(y * SS + sy) * RW + (x * SS + sx2)) * 3;
                            acc[0] += q[0]; acc[1] += q[1]; acc[2] += q[2];
                        }
                    uint8_t *o = fo.rgb + ((size_t)y * W + x) * 3;
                    o[0] = (uint8_t)(acc[0] / (SS * SS)); o[1] = (uint8_t)(acc[1] / (SS * SS)); o[2] = (uint8_t)(acc[2] / (SS * SS));
                }
            wfr = &fo;
        }
        if (prof) fprintf(stderr, "PROF ssaa %6.1f ms\n", 1000*(wu_now()-pts));
        /* THE WRITE WAS THE LARGEST PHASE AND IT WAS NOT IN THE PROFILE. set/actor/shade/finish/post summed to ~136 ms of a
           370 ms frame: the other 230 ms were the y4m encode, the audio mix and the per-frame script, none of them timed. */
        double pt5b = prof ? wu_now() : 0.0;
        if (!y4m_frame(&yw, wfr)) { printf("toon: frame %d failed\n", k); break; }
        if (prof) fprintf(stderr, "PROF write %6.1f ms\n", 1000*(wu_now()-pt5b));
        drawn++;
        if ((k % 60) == 0) printf("toon: frame %d/%d\n", k, frames);
    }
    y4m_close(&yw);
    if (!film_cues_to_wav(fl, 48000.0f, wav)) printf("toon: cue track failed\n");
    double dt = now_ms() - t0;
    printf("toon: wrote %s (%d frames) and %s in %.0f ms (%.1f ms/frame)\n",
           out, drawn, wav, dt, drawn ? dt / (double)drawn : 0.0);
    (void)toon_actor_new;
    /* The frame, the linear buffer and the record are heap objects and this is the only exit that owns them.
       alloc_check caught the frame (521 functions checked elsewhere; this tool is new in the box tree and not yet
       published), and the same function was dropping the other two: 47 s of frames is not a leak anybody notices
       until a batch run does. */
    /* THE SUPERSAMPLING TARGET IS OURS TOO. `fo` is the full-size frame the render path draws into when WU_SSAA > 1 and the
       box filter reads back from; it was allocated per render and never released, so every batch run held one full-size
       frame (plus its depth, ink and normal buffers) until exit. alloc_check named it: main() allocates fo with no matching
       release. */
    if (SS > 1) frame_release(&fo);
    toon_actor_free(A);   /* the rigged body, the mouth and the lid: three heap objects with no owner until now */
    toon_actor_free(B);   /* frame_free does not exist; the release is frame_release */
    free(lin);
    frame_release(&f);
    film_sets_free(sets);
    film_free(fl);
    return 0;
}
