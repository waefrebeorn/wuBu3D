/* film_cut — render a film from its shot record.

Every film in this tree before this one was a for-loop: the edit existed as C control flow, so changing the order of
two shots meant editing the renderer, and the picture and the sound had two private copies of the durations. Here the
film is a `WuFilm` — three `FilmShot` records — and the loop asks it what is live at each wall-clock time. The
soundtrack is synthesised from the same record by `film_cues_to_wav`, so the two cannot disagree.

    ./film_cut out.y4m out.wav      (then ffmpeg muxes them; see docs/STEPLOG.md step 0070)

Sets are built from the engine's own primitives: a floor and a wall as textured quads, a sign as a quad that also
emits, boxes as meshes. Everything goes through shade_pass so the quads and the meshes are lit by the same light — the
older probes skipped shading entirely and used albedo as if it were light, which is why they could never put a box next
to a sign without one of them looking wrong.
*/
#include "../src/wu_render.h"
#include "../src/wu_film.h"
#include "../src/wu_light.h"
#include "film_light.h"
#include "film_post.h"
#include "film_camera.h"
#include "film_draw.h"
#include "film_cast2.h"
#include "film_finish.h"
#include "../src/wu_shadow.h"
#include "../src/wu_shutter.h"
#include "../src/wu_lut.h"
#include "../src/wu_cartoon.h"
#include "../src/wu_camera.h"
#include "../src/wu_exr.h"
#include "../src/wu_particles.h"
#include "film_sets.h"
#include "film_opts.h"
#include "film_exr.h"
#include "film_desc.h"
#include "film_cast.h"
#include "film_gait.h"
#include "film_framing.h"
#include "ref_profile.h"
#ifdef WU_HAVE_WUA
#include "wua_engine.h"      /* Wu, wu_run_file, film_bound — only in the `make film_lua` build */
#endif
#include "../src/wu_math.h"
#include "../src/wu_tex.h"
#include "../src/wu_glow.h"
#include "../src/wu_text.h"
#include "../src/wu_post.h"
#include "../src/wu_aa.h"
#include "../src/wu_y4m.h"
#include "../src/wu_mesh.h"
#include "../src/wu_cut.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* g_pass/g_fail used to live here because the old monolith counted assertions. A renderer counts frames, not
   assertions — and defining them meant the tool could not be linked against anything else that kept the counters. */

/* Overridable at compile time: `-DWU_FILM_W=768 -DWU_FILM_H=576` renders the same film at four times the pixels. The
   blur claim cannot be judged at 384x288 — a ten-pixel smear on a 60-pixel box is technically present and visually
   invisible.
   The names are prefixed because the first attempt used `-DH=576` and collided with `V3 H` in wu_brdf.h — a one-letter
   macro is a claim on every identifier in every header the file includes. */
#ifndef WU_FILM_W
#define WU_FILM_W 384
#endif
#ifndef WU_FILM_H
#define WU_FILM_H 288
#endif
#define W WU_FILM_W
#define H WU_FILM_H

/* A shot is composed ACROSS the frame, so the horizontal field is the thing that must not move; the vertical is what
   adapts to the canvas. Changing only the aspect ratio — which is what a first attempt at 9:16 did — keeps the vertical
   field and squeezes the horizontal, and the establishing shot of this film lost its subject entirely: an empty wall
   and an empty floor, which is the in-engine version of centre-cropping a wide frame to vertical.
   The reference canvas is 4:3 at 44 degrees vertical, whose horizontal field is 56.62 degrees; every canvas derives its
   vertical angle from that. */
#ifndef WU_FILM_FPS
#define WU_FILM_FPS 24
#endif
#define FPS WU_FILM_FPS

int main(int argc, char **argv)
{
    FilmOpts o;
    film_opts_parse(argc, argv, &o);
    const char *out = o.out;
    const char *wav = o.wav;

    /* ---- the film, as data ---- */
    WuFilm *fl = NULL;

#ifdef WU_HAVE_WUA
    /* The edit can come from the script instead of from C. Both go through `wu_film`, so the renderer cannot tell the
       difference — which is the test: build the same film two ways and compare the output byte for byte. */
    const char *lua = o.lua;
    if (lua) {
        Wu *vm = wu_new(64, 64);        /* the VM context is not the render target; film_cut owns those pixels */
        char err[256] = {0};
        /* wu_run_file returns TRUTHY on success — the host reads it as `if (!wu_run_file(...))`. This said `!= 0`, so a
           script that had already declared a 4.0 s film was reported as failed. */
        if (!vm || !wu_run_file(vm, lua, err, sizeof err)) {
            printf("film_cut: %s: %s\n", lua, err[0] ? err : "script failed");
            return 1;
        }
        fl = film_bound();
        if (!fl) { printf("film_cut: %s declared no film\n", lua); return 1; }
        printf("film_cut: edit from %s\n", lua);
    }
#endif

    if (!fl) {
        /* The capacity has to fit the shot list, not a guess: `--ref` builds 28 shots from the measured profile, and a
           capacity of 8 silently dropped twenty of them — the film came out 21.7 s instead of 84.2 s and said nothing. */
        fl = film_new(o.ref ? REF_SHOT_COUNT + 4 : 8, (float)FPS);
    }
    if (!fl) { printf("film_new failed\n"); return 1; }
    if (o.ref) film_desc_ref(fl, W, H);      /* 28 shots at the target's own durations */
    else film_describe_c(fl, W, H);          /* the C shot list; a no-op when a script already supplied the record */
    if (o.captions) film_desc_words(fl);   /* opt-in: a word-timed track over the demo film */



    const float total = film_duration(fl);
    const int frames = (int)(total * FPS + 0.5f);
    printf("film_cut: %d shots, %.2f s, %d frames at %d fps\n", film_count(fl), (double)total, frames, FPS);

    Frame f;
    if (!frame_alloc(&f, W, H, 1)) { printf("frame_alloc failed\n"); film_free(fl); return 1; }
    Y4mWriter yw;
    if (!y4m_open(&yw, out, W, H, FPS, 1)) { printf("cannot open %s\n", out); frame_release(&f); film_free(fl); return 1; }

    FilmSets *sets = film_sets_new();
    if (!sets) { printf("cannot build the set\n"); frame_release(&f); film_free(fl); return 1; }
    float glow_gain[3] = { 4.0f, 1.5f, 1.3f };
    float *lin = malloc((size_t)W * H * 3 * sizeof(float));
    if (!lin) { y4m_close(&yw); frame_release(&f); film_free(fl); return 1; }

    WuRig *rig = rig_new(4);
    if (!rig) { printf("no rig\n"); return 1; }

    /* One parse, aliased to the names the loop below already used, so the render path did not move. Every default and
       the measurement behind it now lives in film_opts.h next to the field it belongs to. */
    const int   blur      = o.blur;
    const int   spline    = o.spline;
    const int   dust_cap  = o.dust_cap;
    const float grade     = o.grade;
    const float boil      = o.boil;
    const float key_gain  = o.key_gain;
    const float bounce    = o.bounce;
    const float bounce_y  = o.bounce_y;
    const float spec      = o.spec;
    const float rough     = o.rough;
    const float expo      = o.expo;
    ParticleSystem dust;
    int have_dust = 0;
    if (dust_cap > 0) {
        static const FxStop dust_ramp[] = {
            /* Additive, so these are what gets ADDED to whatever is behind: a mote over the bright floor barely changes
               it, and the same mote in front of the dark ceiling is the only light there — which is how dust reads.
               Alpha-over made the sprite subtract the floor and look like dirt. */
            {0.42f, 0.40f, 0.36f, 0.00f},   /* arrives from nothing */
            {0.60f, 0.57f, 0.52f, 0.55f},   /* motes at their brightest in the beam */
            {0.36f, 0.34f, 0.31f, 0.16f},   /* and fade as they drift out of it */
            {0.22f, 0.21f, 0.19f, 0.00f},
        };
        Emitter e;
        memset(&e, 0, sizeof e);
        e.rate = 260.0f;
        e.life_min = 5.0f; e.life_max = 11.0f;
        e.speed_min = 0.005f; e.speed_max = 0.03f;
        e.spread = 3.14159f;                 /* a room, not a jet */
        /* millimetres. The first attempt used 0.6-1.7 and rendered a single white moon: `rad = size * f / z`, so the
           unit is world metres and 1.7 m is a beach ball. */
        e.size_min = 0.004f; e.size_max = 0.010f;
        e.spawn_half = v3(2.4f, 1.2f, 2.8f);   /* born anywhere in the room, not in one place */
        e.origin = v3(0.0f, 1.2f, 0.0f);
        e.gravity = -0.012f; e.drag = 0.6f;
        e.wind = v3(0.01f, 0.0f, 0.0f);
        e.origin = v3(0.0f, 1.1f, 1.0f);
        e.dir = v3(0.0f, 1.0f, 0.0f);
        e.up_bias = 0.0f;
        /* ps_init returns ZERO on success, not 1. Assigning its result straight to a boolean meant `have_dust` was 0
           and the dust pass never ran — the render came out byte-identical with and without --dust, which is the exact
           failure `flags_gate` exists to catch. (frame_alloc in this same tree returns 1 on success. Two conventions,
           and the caller pays for both.) */
        have_dust = (ps_init(&dust, dust_cap, e, dust_ramp, 4, 0x5eed1234u) == 0);
        /* ps_init zeroes the system, so this has to come after it. Lit dust: the key in this room is the only thing that
           makes a mote visible, and a mote 6 m from it should be nearly gone. */
        if (have_dust) { dust.light_scale = 1.0f; dust.additive = 1; }
    }

    /* wu_exr has been complete and gated since the split and the film only ever wrote y4m — the gap list's own first
       priority, sitting unwired. `--exr=<frame>` exports that frame as beauty + Z + normals so a compositor can relight
       or defocus without a re-render. */
    int exr_frame = o.exr_frame;
    /* the shade pass keeps its float radiance only when this buffer exists, and a HELD frame never runs the shade pass —
       so it is allocated up front, not on the frame being exported. */
    if (exr_frame >= 0) {
        f.hdr = (float *)calloc((size_t)W * H * 3, sizeof(float));
        if (!f.hdr) { printf("no hdr buffer\n"); return 1; }
    }

    /* The engine has had a 3D LUT stage since wu_lut (identity, from_curve, apply, apply_frame, write_cube,
       read_cube) and the film never used it — the gap list's second priority was half-built: the tool existed, the
       pipeline ignored it. `--grade=1.0` runs every frame through a look built at startup. */
    Lut3D *lut = NULL;
    if (grade > 0.0f) {
        lut = (Lut3D *)calloc(1, sizeof *lut);
        if (!lut || lut_alloc(lut, 33) != 0 || lut_from_curve(lut, 1.12f, 0.02f, 0.95f) != 0) {
            printf("film_cut: could not build the LUT\n");
            return 1;
        }
    }
    /* 180 deg shutter, four sub-frames. Cost is 4x the render; motion vectors would need per-pixel velocity and bring
       their own artefacts, and this is exact. */
    /* budget 20 -> 10 sub-frames at 180 deg. Four samples over a ten-pixel sweep produced four distinct ghosts rather
       than a streak: the number of samples has to exceed the length of the smear in pixels or the blur reads as a
       stutter. This is the real cost curve of accumulation blur, and it belongs in the number, not in a comment. */
    /* after the flags are parsed: the frame exists before argv has been read, so setting these next to frame_alloc
       silently shaded with an unparsed 0 — the same ordering trap as the shot record's inherited exposure. */
    f.spec_gain = spec;
    f.spec_rough = rough;

    const int NS = blur ? shutter_samples(180.0f, 20) : 1;
    double *acc = blur ? (double *)calloc((size_t)W * H * 3, sizeof(double)) : NULL;
    if (blur && !acc) { printf("no accumulator\n"); return 1; }

    int skip_hold = o.skip_hold;

    /* One character, auto-rigged by wu_skin at startup, posed and skinned per frame.
       Built at the ORIGIN and placed per shot by the record's mark (see the framing block below): the rig's weights are
       computed from distances between the joints and the vertices, and computing them 2 m from the world origin buys
       nothing but rounding at large coordinates. Every shot in the tree before item 26 put him on one hardcoded mark,
       which is why building at that mark looked like the whole story. */
    FilmCast *cast = NULL;
    FilmCast *cast2 = NULL;      /* the second person, built only if a shot asks for one */
    if (o.cast) {
        cast = cast_new(v3(0.0f, 0.0f, 0.0f), 1.0f);
        if (!cast) { printf("film_cut: could not rig the cast\n"); return 1; }
        printf("film_cut: cast rigged from %d joints\n", cast_joints(cast));
        { int any_b = 0; for (int i = 0; i < fl->nshots; ++i) any_b |= (fl->shots[i].pose_b != 0); cast2 = film_cast2_new(any_b); }
    }

    /* A frame range makes a full-resolution comparison possible at all: 1080x1920 is 6.22 MB per frame and the whole
       film is 15.7 GB, which does not fit on this box. Rendering 60-frame chunks keeps each artefact ~370 MB.
       A chunk cannot use the hold — the previous frame's buffer belongs to a chunk that was never rendered — so holds are
       disabled for ranged runs and every frame is drawn. */
    int k0 = o.from < 0 ? 0 : o.from;
    int k1 = (o.to < 0 || o.to >= frames) ? frames - 1 : o.to;
    if (o.to >= 0 || o.from > 0) { skip_hold = 0; }
    if (k0 > k1) { printf("film_cut: empty range %d..%d\n", k0, k1); k0 = k1 = 0; }

    int rendered = 0, held = 0, last_shot = -1, sky_printed = -1, gait_printed = -1, focus_printed = -1;
    int cast_printed = -1;
    double t0 = now_ms(), t_write = 0.0;
    for (int k = k0; k <= k1; ++k) {
        float t = (float)k / (float)FPS;
        FilmFrame fr = film_at(fl, t);
        if (fr.shot < 0) break;

        /* THE HOLD. A shot on twos re-uses one image for two frames, so the second is a copy of what is already in
           the frame buffer — the whole point of limited animation is that two thirds of the work is not done. Redraw
           anything that is a new update, anything at the first frame of a shot (a cut is never held, and trusting
           cut_changed alone across a boundary would smear the outgoing shot through the incoming one), and the very
           first frame. Everything else is written straight out. */
        if (skip_hold && k > 0 && !fr.changed && fr.shot == last_shot) {
            /* A held frame is written without rendering, so an export requested on one has to happen here — that is
               exactly how `--exr=60` produced nothing: 60 is even, the film is on twos, and the frame was held. */
            film_exr_frame(&f, k, exr_frame, W, H);
            double tw = now_ms();
            int wrote = y4m_frame(&yw, &f);
            t_write += now_ms() - tw;
            if (!wrote) { printf("frame %d failed\n", k); break; }
            held++;
            continue;
        }
        last_shot = fr.shot;

        /* the camera outlives the sub-frame loop so dust can be splatted against it after accumulation */
        Cam cam_frame;
        int cam_ready = 0;
        /* The set this FRAME is drawn in, at frame scope: the colour match runs after the sub-frame loop, where that loop's
           own `sh` is out of scope, and it needs to know whether the override has taken the frame off its measured set. */
        int set_frame = -1, set_own = -1;   /* drawn-in vs. measured-on: the two are only equal when no override is active */
        /* This frame's backdrop count. Zeroed every frame, not every shot: a shot with no sky must report zero even
           when the shot before it had one, and a stale count is exactly the kind of number this tree prints to catch. */
        SkyStats sky_st;
        memset(&sky_st, 0, sizeof sky_st);
        /* This frame's focus count, zeroed for the same reason as the sky's: a sharp shot must report zero even when the
           shot before it was a focus pull, and a stale count is exactly the number this tree prints to catch. */
        DofStats dof_st;
        memset(&dof_st, 0, sizeof dof_st);
        DofParams dof_used;
        memset(&dof_used, 0, sizeof dof_used);
        /* The shot's record at FRAME scope, because the focus pass runs after the sub-frame loop, where that loop's `sh`
           has gone out of scope. `--dof=<m>` is applied here, once, rather than inside the loop: it is a property of the
           shot, and ten sub-frames must all be focused at the same distance or the blur resolves into a shimmer. */
        FilmShot focus_shot;
        int focus_ok = 0;
        {
            FilmShot shf;
            if (film_shot(fl, fr.shot, &shf)) {
                set_own = shf.set;
                set_frame = (o.set_override >= 0) ? o.set_override : shf.set;
                focus_shot = shf;
                focus_ok = 1;
                if (o.dof_focus > 0.0f) {
                    focus_shot.dof.on = 1;
                    focus_shot.dof.focus_z = o.dof_focus;
                    focus_shot.dof.band = o.dof_band > 0.0f ? o.dof_band : 0.60f * o.dof_focus;
                    focus_shot.dof.max_radius = 8.0f;
                    focus_shot.dof.levels = 3;
                }
            }
        }
        if (blur) shutter_clear(acc, W * H * 3);
        /* Sub-frames: the SAME shot at slightly different instants, never across a cut — a blur that carried the
           outgoing shot's geometry into the incoming one is a dissolve nobody asked for. */
        for (int sb = 0; sb < NS; ++sb) {
        float ts = shutter_time(t, (float)FPS, 180.0f, sb, NS);
        /* `film_at` QUANTISES to the frame index, so its `local` is the same for all ten sub-samples and the motion this
           feature exists to integrate collapses to one pose — the first attempt at this rendered a blur identical to no
           blur, and only looking at the frame showed it. Anchor on the frame's own (quantised) local time and offset by
           the exact sub-frame delta instead. */
        float local = fr.local + (ts - t);
        float dur_s = film_duration_of(fl, fr.shot);
        if (local < 0.0f) local = 0.0f;
        if (dur_s > 0.0f && local > dur_s) local = dur_s;
        FilmShot sh;
        if (!film_shot(fl, fr.shot, &sh)) break;

        /* The camera drifts on the QUANTISED frame, not on wall-clock local time. That is what makes a held frame a
           pure function of (shot, frame): if motion followed local seconds, the second frame of an on-twos pair would
           be a different picture, and the hold would only be byte-identical because we skipped rendering it — an
           optimisation that silently changes the film the moment someone re-enables the render. With quantised time,
           rendering every frame and skipping half of them produce the same stream. */
        float qt = local;      /* continuous within the shot: quantised time would make every sub-frame identical */
        float dur = film_duration_of(fl, fr.shot);
        float a = 0.10f * (dur > 0.0f ? qt / dur : 0.0f) - 0.05f;
        /* How the camera moves belongs to film_camera; which shot is playing belongs to the timeline. */
        Cam cam = film_camera_solve(fl, &sh, fr.shot, a, spline, boil, (unsigned)fr.frame, W, H);
        /* the same camera at frame level: the sub-frame loop's `cam` goes out of scope, and dust is splatted after it */
        cam_frame = cam;
        cam_ready = 1;

        frame_clear(&f, 34, 38, 46);
        glow_clear(&f);

        /* The rig now comes from wu_light instead of six hand-tuned numbers. Those numbers were the residue of three
           render iterations: the arrays had never been set at all (ambient 0.22 was the whole light), then a key that
           read at 4 m was invisible at 10 m because the shader divides by (1 + d²), then a front fill was needed
           because every camera-facing surface was ambient-only. rig_three_point() pre-multiplies the falloff, so the
           strength means the same thing at any working distance, and the three-point key/fill/rim is a preset rather
           than an afternoon. */
        /* 14 m rather than 7: the preset normalises exposure at the SUBJECT, but the floor runs toward the light and
           inverse-square wins over any normalisation at the subject — the near floor sat ~1 m from a 7 m key and blew
           to white. A distant key flattens the distance range across the room, which is why film sets use big lights
           far away rather than small ones close. */
        float st = 0.0f, ds = 0.0f, kc[3], fc[3], rc[3];
        film_shot_light(fl, fr.shot, &st, &ds, kc, fc, rc);
        const int set_now = (o.set_override >= 0) ? o.set_override : sh.set;
        /* The rig belongs to film_light: what a set is lit by is that module's business, and the timeline's is which shot
           is playing. It also owns the set's background, ambient and fog, which used to be set once for every set beside
           the timeline and silently overwrote the woodland's daylight haze with the room's near-black fog. */
        FilmLightReq lr;
        lr.set = set_now; lr.night = o.night; lr.strength = st; lr.dist = ds; lr.key_gain = key_gain;
        lr.bounce = bounce; lr.bounce_y = bounce_y;
        lr.key_pos[0] = lr.key_pos[1] = lr.key_pos[2] = 0.0f;   /* the room's own key position */
        lr.key[0] = kc[0]; lr.key[1] = kc[1]; lr.key[2] = kc[2];
        lr.fill[0] = fc[0]; lr.fill[1] = fc[1]; lr.fill[2] = fc[2];
        lr.rim[0] = rc[0]; lr.rim[1] = rc[1]; lr.rim[2] = rc[2];
        rig_free(rig);
        rig = film_light_build(&f, &cam, &lr);
        rig_apply(rig, &f);
        film_light_after(&f, &cam, set_now, o.night);

        /* WHERE THE CAST STANDS. The shot's own mark when it names one; otherwise the mark this film has always used
           (on the aim line of the sign shot, far enough back to be a figure in a room rather than a torso against the
           lens). The cast is built at the origin, so the mark IS the displacement and a shot with staging off draws at
           exactly the coordinates the old baked-in build produced. The flag is the negative control `make stage_gate`
           builds: the record still carries its mark and this renderer ignores it, which is what the tree did before the
           field existed. */
        V3 mark = v3(-0.55f, 0.0f, -2.0f);
#ifndef WU_NO_FILM_STAGE
        if (sh.stage.on) mark = v3(sh.stage.at[0], sh.stage.at[1], sh.stage.at[2]);
#endif
        V3 place = mark;

        /* When a subject is on set, the camera is DERIVED from the framing rather than taken from the shot's hand-tuned
           eye/look: that is the difference between "shot 2 is a close-up" and numbers that happened to look right once.
           The authored camera says from WHERE; the framing says how FAR. Snapping the azimuth to 0 (+z) threw the
           authored angle away and reframed every staged shot from the front — the eye-to-mark angle is the shot's. */
        /* A SHOT MAY NAME ITS OWN LENS. The builder has always written `want = -1` on an insert and the comment here
           has always claimed that clears the framing ask -- but the guard read only `o.framing`, so every insert was
           still reframed around the cast's mark and the film photographed its actor in a corner of the room instead of
           the object the line is about. THE BASEMENT played over a portrait. Honouring the negative class is what makes
           an insert an insert. */
        if (cast && o.framing > 0.0f && sh.want >= 0.0f) {
            float az = atan2f(sh.cam[0] - mark.x, sh.cam[2] - mark.z);
            /* THE CAMERA MUST SEE ITS SUBJECT, AND THE WORLD BEHIND IT. A framing fraction is a claim about how tall the
               subject is in frame; at small fractions it puts the eye tens of metres back, and the rail shots rendered a
               character on flat indigo with the railway 37 m away and every ground strip writing zero pixels. The
               silhouette test already existed here and only printed. Now it decides: try the authored framing, then
               tighter ones, and take the first that actually frames the subject. The choice is cached per shot so the
               camera does not change mid-shot. */
            static float cached_frac = 0.0f;
            static int cached_shot = -1;
            if (k == k0 || cached_shot != fr.shot) {
                static const float tries[4] = { 0.0f, 0.34f, 0.50f, 0.66f };
                float pick = o.framing;
                for (int ti = 0; ti < 4; ++ti) {
                    float f = (ti == 0) ? o.framing : tries[ti];
                    Cam tc = framing_cam(mark, f, 0.0f, az, sh.fov_deg, W, H);
                    int t1 = 0, b1 = 0, c1 = 0;
                    long px1 = 0;
                    float got1 = 0.0f;
                    /* t1 > 0 is the headroom test: cast_silhouette reports the first row that has geometry, so a
                       top row of 0 means the skull is cut by the edge. A crop through the cap shipped twice because
                       every other number here agreed with the plan while the picture had no air above the head. */
                    if (cast_silhouette(cast, &tc, W, H, place, &t1, &b1, &c1, &px1, &got1) && t1 > 0 &&
                        got1 >= 0.18f && got1 <= 1.10f) {
                        pick = f;
                        break;
                    }
                }
                cached_frac = pick;
                cached_shot = fr.shot;
                if (pick != o.framing && getenv("FILM_FRAMING_DEBUG"))
                    printf("film_cut: framing %.2f does not frame the subject; using %.2f\n",
                           (double)o.framing, (double)pick);
            }
            cam = framing_cam(mark, cached_frac, 0.0f, az, sh.fov_deg, W, H);
            if (k == k0) {
                /* self-check by silhouette: the framing is a claim about how tall the subject is in frame, so measure the
                   object-ID pass rather than trusting the arithmetic that produced the camera. The centre column is
                   measured too: a subject at the right height but off the side is not framed, it is cropped. */
                int t = 0, b = 0, col = 0;
                long px = 0;
                float got = 0.0f;
                if (cast_silhouette(cast, &cam, W, H, place, &t, &b, &col, &px, &got))
                    printf("film_cut: framing %.2f -> eye (%.2f, %.2f, %.2f); silhouette %d..%d = %.3f of height (%ld px), centre %.3f of width\n",
                           (double)o.framing, (double)cam.eye.x, (double)cam.eye.y, (double)cam.eye.z,
                           t, b, (double)got, px, (double)col / (double)W);
                else
                    printf("film_cut: framing %.2f -> eye (%.2f, %.2f, %.2f); silhouette EMPTY (subject off frame)\n",
                           (double)o.framing, (double)cam.eye.x, (double)cam.eye.y, (double)cam.eye.z);
            }
        }

        /* HARD BOUND ON THE EYE. Whatever produced it -- a framing fraction, a camera move, a script row -- no camera is
           allowed to leave the world. The rail shots rendered a character alone on flat indigo with the eye 37 m from a set
           6 m across, and film_build_set answered by drawing nothing and every strip writing zero pixels. Twenty metres is
           outside every set in this build and inside the far plane; a camera that wants to be further is a bug, and it gets
           pulled back along its own view ray rather than silently rendering a void. */
        {
            float bx = cam.eye.x - mark.x, by = cam.eye.y - mark.y, bz = cam.eye.z - mark.z;
            float bd = sqrtf(bx * bx + by * by + bz * bz);
            if (bd > 20.0f) {
                float k2 = 20.0f / bd;
                cam.eye = v3(mark.x + bx * k2, mark.y + by * k2, mark.z + bz * k2);
                if (getenv("FILM_FRAMING_DEBUG"))
                    printf("film_cut: eye %.1f m from the mark, clamped to 20 (was %.1f,%.1f,%.1f)\n",
                           (double)bd, (double)cam.eye.x, (double)cam.eye.y, (double)cam.eye.z);
            }
        }
        FilmShot drawn = sh;
        drawn.set = set_now;                                  /* the override decided above, before the light rig */
        /* Set, cast, shading and post are all film_draw's; the timeline only says which shot at which instant. */
        {
            FilmDrawReq dr;
            dr.fl = fl; dr.shot = &drawn; dr.sets = sets; dr.cast = cast;
            dr.local = local; dr.dur = dur; dr.glow_gain = glow_gain; dr.t = t;
            /* A walk needs somewhere to walk. The three room shots are on a mark — the shot list composes around a
               standing figure — and the closing exterior is the shot with continuous ground, which is the same reason
               item 17 put the backdrop there. So the cast stands in the rooms and walks in the clearing. */
            /* A WALK IS A PROPERTY OF THE SHOT, NOT OF THE SET. This was hardcoded to WU_SET_WOODS, and measured across the
               corpus: no film sets a walk target at all (bx/bz appear in no document), and the only set that could walk is
               the one no film uses -- so the entire gait system, its IK, its planted-foot solver and its gate had no
               production caller. Ask the shot instead: two marks more than a centimetre apart is a walk, anywhere. */
            {
                float dx = sh.bx - sh.ax, dz = sh.bz - sh.az;
                const int has_target = (dx * dx + dz * dz) > 1e-4f;
                /* A B MARK WITH A POSE IS THE OTHER PERSON, NOT A WALK DESTINATION. Until now the only thing a second
                   mark could mean was "where he walks to", so a shot that put two people in a room walked the lead into
                   the neighbour and drew nobody. */
                const int two = film_cast2_fill(&dr, sh.pose_b, sh.bx, sh.bz, sh.byaw, cast2);
                /* THE TWO-HANDER HAD NO WALK AT ALL, AND THAT IS WHY EVERY SHOT IN twobit STANDS STILL. This line used to
                   read `two ? 0 : ...`, so the moment a film had a second body - which is the whole point of a two-hander -
                   the gait was switched off for the lead as well, and a beat that says "he walks to the kerb" was rendered
                   as a man standing at a different position. The pair is drawn by two independent bodies (cast and cast2),
                   so nothing about the second body forces the lead to hold; the lead walks whenever the shot gives him a
                   target to walk to. */
                dr.cast_walk = (cast != NULL) && (has_target || set_now == WU_SET_WOODS);
            }
            dr.stage = place;
            dr.frame = fr.frame;
            dr.night = o.night; dr.expo = expo; dr.seed = (unsigned)(fr.shot * 1000 + fr.frame);
            dr.sky_st = &sky_st;
            film_draw_subframe(&f, &cam, &dr, lin, W, H);
        }
        if (blur) shutter_add(acc, f.rgb, W * H * 3);
        }   /* sub-frames */
        /* One line per shot, on the first frame that drew it. A count per frame would be 2,000 lines for a finished
           film and would say the same thing 2,000 times; a count that is never printed is a pass nobody can see. */
        /* IS THERE A CAST AT ALL? The footfall emitter is gated on `cast`, and it printed nothing, so the first question
           is not why the gate failed but whether the thing the gate tests exists in this film. One line, once per shot. */
        if (fr.shot != cast_printed) {
            printf("film_cut: shot %d cast=%s\n", fr.shot, cast ? "yes" : "no");
            cast_printed = fr.shot;
        }
        if (sky_st.pixels > 0 && fr.shot != sky_printed) {
            printf("film_cut: shot %d sky: %ld of %d px filled (%ld covered left alone), disc %ld px, mean level %.1f\n",
                   fr.shot, sky_st.pixels, W * H, sky_st.covered, sky_st.disc,
                   (double)(sky_st.lum_sum / (double)sky_st.pixels));
            sky_printed = fr.shot;
        }
        /* The walk, measured over the whole shot rather than sampled at one instant: one frame of a walk says
           nothing, and the numbers a reader needs are the ones that hold across it — how far he travels, how deep
           the knee goes, and whether any frame of the shot asked the leg for a target it could not reach. */
        /* THE SET GATE WAS A LEFTOVER from when the gait was only used in the woods. A walk is a walk in any set, and the
           street film walks in set 5 - which is why the first run of the footfall emitter placed NOTHING and printed
           nothing: the code was correct and never reached. Gated on the cast and the shot now, not on the backdrop. */
        if (cast && fr.shot != gait_printed) {
            float shot_dur = film_duration_of(fl, fr.shot);
            float klo = 1e9f, khi = -1e9f, miss = 0.0f, last_adv = 0.0f;
            int off = 0;
            for (int i = 0; i <= 24; ++i) {
                GaitFrame gf;
                float lt = shot_dur * (float)i / 24.0f;
                gait_pose(cast, lt, &gf);
                if (gf.knee[0] < klo) klo = gf.knee[0];
                if (gf.knee[0] > khi) khi = gf.knee[0];
                if (gf.miss[0] > miss) miss = gf.miss[0];
                if (gf.miss[1] > miss) miss = gf.miss[1];
                if (gf.miss[0] > 1e-4f || gf.miss[1] > 1e-4f) off++;
                last_adv = gf.advance;
            }
            /* FOOTFALLS OFF THE GAIT'S OWN CLOCK. One event per stance, starting half a stance in so the first step is a
               step and not a step already in progress, each stamped with its time on the FILM's clock. Nothing here
               chooses a sound: the kind names a pool and the pool is the manifest's business. */
            {
                float step = gait_step_time();
                float t0 = film_start_of(fl, fr.shot);
                int placed = 0;
                if (step > 0.05f)
                    for (float lt = step * 0.5f; lt < shot_dur - 0.04f; lt += step)
                        if (film_event_add(fl, t0 + lt, WU_EV_STEP_PAVEMENT, 0.8f) >= 0) ++placed;
                printf("film_cut: shot %d footfalls: %d placed, one every %.3f s, first at film t %.2f\n",
                       fr.shot, placed, (double)step, (double)(t0 + step * 0.5f));
            }
            printf("film_cut: shot %d gait: %.2f m travelled in %.2f s at %.2f m/s; knee %.0f..%.0f deg; worst ankle miss %.4f mm; %d/25 frames out of reach\n",
                   fr.shot, (double)last_adv, (double)shot_dur, (double)gait_speed(),
                   (double)(klo * 57.2958f), (double)(khi * 57.2958f), (double)(miss * 1000.0f), off);
            gait_printed = fr.shot;
        }
        if (blur) shutter_resolve(acc, NS, f.rgb, W * H * 3);
        /* Older BOTH are finished on the frame. Dust is scene, not post: splat before AA so the discs get the same edge
           treatment as geometry, and step once per drawn frame so a blur's ten sub-samples do not advance the system ten
           times. */
        /* Everything applied to the image after shading lives in film_finish, in an order that cost renders to learn. */
        FilmFinishReq fq;
        fq.shot = focus_ok ? &focus_shot : NULL; fq.dof_st = &dof_st;
        fq.fl = fl; fq.t = t; fq.cam = cam_ready ? &cam_frame : NULL;
        fq.dust = have_dust ? &dust : NULL; fq.fps = FPS;
        fq.ref = o.ref; fq.set_frame = set_frame; fq.set_own = set_own; fq.set_override = o.set_override;
        fq.tgt = NULL;
        if (o.ref && set_frame >= 0 && (o.set_override < 0 || set_own == set_frame)) {
            int ri = film_ref_shot_at(t);                    /* which reference shot is live at this instant */
            if (ri >= 0) fq.tgt = REF_SHOTS[ri].rgb;
        }
        fq.lut = lut; fq.grade = grade;
        (void)film_finish_frame(&f, &fq);
        /* The focus, reported once per shot for the same reason the backdrop is: a pass whose count is printed nowhere is
           a pass nobody can see working, and a count printed per frame is 2,000 lines that say the same thing.
           Compiled out with the pass, so `make dof_gate`'s control says nothing at all — a control that still prints the
           record's numbers would be reporting a pass it does not run. */
#ifndef WU_FILM_NO_DOF
        if (focus_ok && fr.shot != focus_printed && film_light_dof(&focus_shot, &dof_used)) {
            printf("film_cut: shot %d focus: %.2f m, band %.2f m, radius %.0f px, %d levels; %ld of %ld px defocused (%.1f%%), mean CoC %.2f, peak %.2f\n",
                   fr.shot, (double)dof_used.focus_z, (double)dof_used.band, (double)dof_used.max_radius,
                   dof_used.levels, dof_st.px, dof_st.px_frame,
                   100.0 * (double)dof_st.px / (double)dof_st.px_frame,
                   (double)dof_st.coc_mean, (double)dof_st.coc_max);
            focus_printed = fr.shot;
        }
#else
        (void)focus_printed;   /* the control never prints, so the latch is deliberately unused there */
#endif

        /* Colour match to the target shot's measured mean. A colourist does exactly this against a reference: measure the
           mean of the plate, measure the mean of the reference, correct. It is applied AFTER the grade and BEFORE the
           caption so the type stays white. Without --ref there is no profile and nothing happens. */
        /* Only when the shot is rendered in the set the profile was MEASURED on. Set to magenta, the first woodland sequence
           matched a blue-sky plate to a warm interior shot's mean, channel by channel: red up, blue down, and the sky came
           out purple with a pink shirt. A mean match across different sets is not a grade, it is a colour cast. */

        rendered++;

        film_exr_frame(&f, k, exr_frame, W, H);

        double tw = now_ms();
        int wrote = y4m_frame(&yw, &f);
        t_write += now_ms() - tw;
        if (!wrote) { printf("frame %d failed\n", k); break; }
    }
    double dt = now_ms() - t0;
    y4m_close(&yw);

    if (!film_cues_to_wav(fl, 48000.0f, wav)) printf("soundtrack failed\n");

    /* render cost and write cost separated: a held frame costs nothing to RENDER, but it still has to be written,
       because y4m has no way to say "same as last" — so the saving is exactly held × render_cost, and claiming
       otherwise would be arithmetic dressed up as a win. */
    printf("film_cut: %d drawn, %d held%s\n", rendered, held, skip_hold ? "" : " (hold disabled)");
    printf("film_cut: total %.0f ms = render %.0f ms + write %.0f ms; %.2f ms per drawn frame\n",
           dt, dt - t_write, t_write, rendered ? (dt - t_write) / rendered : 0.0);
    /* `frames` is the FILM's length, not what this run wrote: a 240-frame range printed "2020 frames", which is the number
       of frames the whole 28-shot record would produce. A log line that reports a different quantity from the one it names
       is worse than no log line. */
    printf("film_cut: wrote %s (%d frames written) and %s\n", out, rendered + held, wav);
    cast_free(cast);
    rig_free(rig);
    free(lin);
    frame_release(&f);
    film_free(fl);
    return 0;
}
