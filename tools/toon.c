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

/* Caption onset lag after the line start (value unchanged; measured on the caption track). */
#define TOON_CAP_ONSET 0.20f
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
int g_labels;

int g_planar_shadow = 1;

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
#include "toon_looks.h"
#include "toon_stage.h"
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
#include "toon_env.h"   /* word window + envelope lookups: toon_env.c (size gate) */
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

#define WU_PROF_PHASE 1

#define TOON_HDR_CH 3 /* float channels per pixel in the optional hdr buffer (WU_EXR_FRAME) */

int main(int argc, char **argv)
{
    if (getenv("WU_RF_SELFTEST")) return toon_rf_selftest();   /* subject_gate's staged control (WORKQUEUE item 5) */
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
    int W0 = arg_w > 0 ? arg_w : TOON_W, H0 = arg_h > 0 ? arg_h : TOON_H;
    /* WORKPRINT (GAPS H, measured workflow): half resolution + no supersampling for the iterate-
       review loop, synced sound unchanged (the wav is resolution-independent — the audio gate
       relies on the same fact). The master render is the same command without the env. */
    const int workprint = getenv("WU_WORKPRINT") != NULL;
    if (workprint) {
        W0 /= 2; H0 /= 2;
        if (W0 < 2) W0 = 2;
        if (H0 < 2) H0 = 2;
        printf("toon: WORKPRINT %dx%d (half res, SS off, sound unchanged)\n", W0, H0);
    }
    const int W = W0, H = H0;
    /* SUPERSAMPLING. There is no anti-aliasing anywhere in this renderer -- every edge in every film is a stair step,
       which is the loudest "cheap" tell left now that the bodies are right (critic 23 FAILed on it at 540 px). WU_SSAA=2
       renders at twice the width and height and box-filters down: an edge becomes the average of four samples. Cost is
       four times the raster, 0.85 s a frame to about 3.4 s, and it is off unless asked for, so nothing that already
       renders changes. */
    /* Outline width in DEVICE pixels -- 1.6 is a drawn line at 540 and at 1080, because ink_hull scales the extrusion by
       z/f. WU_INK=0 turns it off. */
    const float INK_W = toon_ink_width();
    const int SS = workprint ? 1 : (getenv("WU_SSAA") ? (atoi(getenv("WU_SSAA")) < 1 ? 1 : (atoi(getenv("WU_SSAA")) > 3 ? 3 : atoi(getenv("WU_SSAA")))) : 1);
    const int RW = W * SS, RH = H * SS;
    /* HOLD: drawings per frame. 2 is the cartoon standard (12 drawings/s at 24 fps) and,
       with the toon_stage reuse, halves the raster work for free; 1 renders on ones
       (WU_HOLD=1 restores the old byte-identical behaviour); 3-4 for held/background
       action. Quick action can still be authored on ones per shot in the document. */
    int film_hold = 2;
    if (getenv("WU_HOLD")) { film_hold = atoi(getenv("WU_HOLD")); if (film_hold < 1) film_hold = 1; if (film_hold > 4) film_hold = 4; }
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
        if (film_add(fl, ts->dur, film_hold, &s) < 0) { printf("toon: shot %d rejected\n", i); return 1; }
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
            float cstart = TOON_CAPTION[i].t0 + TOON_CAP_ONSET;
            float cdur = cend - cstart;
            if (cdur < 0.10f) cdur = TOON_CAPTION[i].t1 - TOON_CAPTION[i].t0;
            film_caption(fl, TOON_CAPTION[i].text, cstart, cdur);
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
    if (getenv("WU_EXR_FRAME")) f.hdr = (float *)calloc((size_t)RW * RH * TOON_HDR_CH, sizeof(float));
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

    Actor *A = NULL, *B = NULL;
    if (!toon_build_cast(&A, &B)) { printf("toon: no cast\n"); return 1; }

    WuRig *rig = rig_new(4);
    double t0 = now_ms();
    int drawn = 0;

    if (k1 < 0 || k1 >= frames) k1 = frames - 1;
    ToonStageCtx stage = { .f = &f, .fo = &fo, .yw = &yw, .sets = sets, .A = A, .B = B,
                             .rig = rig,
                             .lin = lin, .glow_gain = glow_gain, .fl = fl, .frames = frames,
                             .total = total, .SS = SS, .k0 = k0, .W = W, .H = H, .RW = RW, .RH = RH, .INK_W = INK_W, .card_mode = card_mode, .drawn = &drawn, .done = 0 };
    if (k0 > 0 && nfr == 0) {
        /* RANGE-RENDER PRE-ROLL. pose_finish carries integrator state (head spring, pose
           crossfade) seeded at the shot's first pose call, so a range starting mid-shot
           rendered different head pixels than the same frames in a full run (measured:
           framemd5 diverged from frame 104 on a 100-107 vs 104-107 comparison). Replay
           pose-only frames from the shot start so chunked renders match a full render.
           Measured against a from-0 render: with pre-roll a chunk matches the full run
           bitwise from its SECOND drawn frame on (from=104: frame 106 exact; from=102:
           104 exact; from=100: 102 exact). The first drawn frame can differ by subpixel
           antialiasing at the head-spring edge (~1000 px, invisible) -- one drawn frame
           advances some pose state the pose-only pass cannot. Start a chunk two frames
           early when a specific frame must match exactly. */
        /* 2 s of replay: the head spring's init transient decays as exp(-zeta*w*t) (zeta*w ~ 7.6/s
           measured in pose_finish), so 2 s puts it below pixel threshold whatever the init point was;
           the window also always contains the last pose change + crossfade snapshot before k0. */
        int ks = k0 - 2 * FPS;
        if (ks < 0) ks = 0;
        /* the window must open on a DRAWN tick (a shot start always is one): opening mid-hold would
           pose at the held ticks instead, shifting the spring's integration grid by one frame for the
           whole window -- measured as a persistent subpixel head diff at the first chunk frame. */
        { int shw = film_at(fl, (float)ks / (float)FPS).shot;
          while (ks > 0 && film_at(fl, (float)(ks - 1) / (float)FPS).shot == shw) --ks; }
        /* The last DRAWN tick before k0 also rasterises (write suppressed): a chunk opening on a
           held tick reuses the buffer, and pose-only replay would leave it undrawn. Counters saved. */
        int kd = ks;
        for (int kk = ks; kk < k0; ++kk) if (film_at(fl, (float)kk / (float)FPS).changed) kd = kk;
        int saved_drawn = *stage.drawn, saved_held = stage.held_count;
        for (int kk = ks; kk < k0; ++kk) {
            stage.preroll = kk != kd;
            stage.nowrite = kk == kd;
            toon_stage_frame(&stage, kk);
        }
        stage.preroll = 0; stage.nowrite = 0;
        *stage.drawn = saved_drawn; stage.held_count = saved_held; stage.done = 0;
    }
    for (int k = k0; k <= k1; ++k) {
        if (nfr > 0 && !toon_vis_wanted(fr_list, nfr, k)) continue;
        stage.done = 0;
        toon_stage_frame(&stage, k);
        if (stage.done) break;
    }
    y4m_close(&yw);
    if (!film_cues_to_wav(fl, 48000.0f, wav)) printf("toon: cue track failed\n");
    double dt = now_ms() - t0;
    printf("toon: wrote %s (%d frames, %d held on %s) and %s in %.0f ms (%.1f ms/frame)\n",
           out, drawn, stage.held_count, film_hold > 1 ? "holds" : "ones", wav, dt, drawn ? dt / (double)drawn : 0.0);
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
    dog_free(stage.dog);
    monitor_free(stage.mon);
    keyboard_free(stage.kb);
    free(lin);
    frame_release(&f);
    film_sets_free(sets);
    film_free(fl);
    return 0;
}
