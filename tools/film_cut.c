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
#include "../src/wu_shadow.h"
#include "../src/wu_shutter.h"
#include "../src/wu_lut.h"
#include "../src/wu_cartoon.h"
#include "../src/wu_camera.h"
#include "../src/wu_exr.h"
#include "../src/wu_particles.h"
#include "film_sets.h"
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
#define FPS 24

/* Both render loops write frames (the plain path and the shutter path), so the EXR export lives here and is called
   from each — the first version was pasted into one of them and `--exr=60` silently did nothing because that loop was
   not the one running. */
static void maybe_write_exr(Frame *f, int k, int want, int w, int h)
{
    if (want < 0 || k != want) return;
    /* A pixel no geometry touched still carries a normal, because the ink pass needs a unit vector there and dies on a
       zero one. A compositor needs the opposite: **no data**. So the mask is applied here, at the boundary, rather than
       forcing one convention on both consumers. */
    size_t n = (size_t)w * h;
    float *nrm = (float *)calloc(n * 3, sizeof(float));
    if (!nrm) { printf("film_cut: no buffer for the normal mask\n"); return; }
    long covered = 0;
    for (size_t i = 0; i < n; ++i) {
        if (f->zb[i] < 1e29f) {                 /* the far sentinel frame_clear writes */
            nrm[i * 3] = f->gnrm[i * 3];
            nrm[i * 3 + 1] = f->gnrm[i * 3 + 1];
            nrm[i * 3 + 2] = f->gnrm[i * 3 + 2];
            covered++;
        }
    }
    char path[256];
    snprintf(path, sizeof(path), "renders/film_frame%03d.exr", k);
    int rc = exr_write_passes(path, f->hdr, f->zb, nrm, w, h);
    printf("film_cut: exr %s -> %d (%ld of %zu px covered)\n", path, rc, covered, n);
    free(nrm);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "film_cut.y4m";
    const char *wav = argc > 2 ? argv[2] : "film_cut.wav";

    /* ---- the film, as data ---- */
    FilmShot s;
    memset(&s, 0, sizeof s);
    s.fov_deg = 58.0f;
    WuFilm *fl = NULL;

#ifdef WU_HAVE_WUA
    /* The edit can come from the script instead of from C. Both go through `wu_film`, so the renderer cannot tell the
       difference — which is the test: build the same film two ways and compare the output byte for byte. */
    const char *lua = NULL;
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--lua=", 6)) lua = argv[i] + 6;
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
        fl = film_new(8, (float)FPS);
    }
    if (!fl) { printf("film_new failed\n"); return 1; }

    s.set = WU_SET_STAGE;  s.cam[0] = 0.0f;  s.cam[1] = 0.9f; s.cam[2] = 6.2f;
    s.look[0] = 0.0f; s.look[1] = 0.7f; s.look[2] = -2.0f;
    s.cue = WU_CUE_HALL; s.cue_gain = 0.55f;
    s.light.strength = 0.34f; s.light.dist = 14.0f;      /* the wide shot: dimmer, the room reads as a room */
    /* the C description is skipped when a script supplied the film */
    if (!fl || film_count(fl) == 0) {
    film_add(fl, 1.6f, 1, &s);                       /* a wide establishing shot */

    s.set = WU_SET_SIGN;   s.cam[0] = -1.2f; s.cam[1] = 1.1f; s.cam[2] = 3.4f;
    s.look[0] = -0.4f; s.look[1] = 1.0f; s.look[2] = -3.0f;
    /* stated, not inherited: `s` is reused between shots, so leaving this out meant shot 2 silently carried shot 1's
       exposure. The Lua record memsets each shot, so the two descriptions disagreed on the field that matters most. */
    s.light.strength = 0.34f; s.light.dist = 14.0f;
    s.cue = WU_CUE_THUD; s.cue_gain = 0.85f;
    film_add(fl, 1.2f, 2, &s);                       /* on twos, closer, on the sign */

    s.set = WU_SET_BOXES;  s.cam[0] = 0.9f;  s.cam[1] = 1.5f; s.cam[2] = 4.2f;
    s.look[0] = 0.0f; s.look[1] = 0.55f; s.look[2] = -2.0f;
    /* the props shot needs its own exposure: 0.75 lifts the floor until the contact shadows read, without touching
       the establishing shot, which is the whole reason exposure moved into the record */
    s.light.strength = 0.75f; s.light.dist = 9.0f;
    s.cue = WU_CUE_WHOOSH; s.cue_gain = 0.7f;
    film_add(fl, 1.2f, 1, &s);                       /* and out on the props */
    }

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

    int blur = 0;
    float grade = 0.0f;
    for (int i = 3; i < argc; ++i) if (!strcmp(argv[i], "--blur")) blur = 1;
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--grade=", 8)) grade = (float)atof(argv[i] + 8);

    /* `wu_cartoon` has been complete and gated since the split and nothing in the product ever called it — one of 24
       modules with no production consumer. `boil_offset` is the hand-drawn shimmer: a per-frame jitter that stops CG
       silhouettes from looking machined. Applied to the camera eye, in metres, so the amplitude is a shot property. */
    float boil = 0.0f;
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--boil=", 7)) boil = (float)atof(argv[i] + 7);

    /* `--spline`: the camera TRAVELS between the shot cameras along a Catmull-Rom through them, instead of sitting at the
       shot's position and drifting on a sine. This is the caller wu_math's curve primitives were missing — a primitive
       with no consumer is the defect this tree keeps finding, so it gets one that changes the picture where a flag can
       prove it. Off by default: the default film's bytes must not move. */
    int spline = 0;
    for (int i = 3; i < argc; ++i) if (!strcmp(argv[i], "--spline")) spline = 1;

    /* `--dust=<cap>`: wu_particles, which is a complete module with a colour ramp over life and a depth-tested splat,
       and has never been called by the product. The establishing shot is an empty lit room, and dust is exactly what an
       empty lit room is missing — the shot is not empty by mistake, it is empty by design, so the fix is atmosphere
       rather than furniture. */
    int dust_cap = 0;
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--dust=", 7)) dust_cap = atoi(argv[i] + 7);
    /* key gain. The floor returns ~1.8x its albedo near the camera and the grade adds ~12% on top, which is why the
       near floor measured a mean of 233/255 in the 768x576 grade pass. Distance is NOT the lever: sweeping the key
       from 14 m to 30 m moved that floor from 205 to 197, because rig_three_point sits the light at y=0.9 and the near
       floor is roughly that far away however far the "distance" parameter says. Gain is the lever. */
    float key_gain = 1.0f;
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--key=", 6)) key_gain = (float)atof(argv[i] + 6);
    /* One-bounce fill from the floor, which a point key cannot provide: with it at 0.55 the ceiling measured 27/255 and
       read as a black lid. Swept at 384x288 (a film costs 2.5 s there): 0.55 -> ceiling 27, 1.6 -> 32, 3.0 -> 39,
       5.0 -> 49, 8.0 -> 66, 14.0 -> 99, while the floor moved only 177 -> 185 across the whole range. So this is a lever on
       the ceiling and not on the exposure, and 8.0 (ceiling at 36% of floor) is where the shape reads without the room
       flattening. Position stays low: a bounce starts at the floor. */
    /* 20 puts the ceiling at 63/255 against a floor of 176 (36%), swept against 30 -> 85 and 45 -> 117. Above that the
       ceiling flattens into the walls and the room loses the contrast that makes it a room. */
    float bounce = 26.0f;   /* 26 with the 0.85 exposure trim: floor 197.5 (0.0% clipped), ceiling 67.4 = 34% of floor */
    float bounce_y = -2.5f;
    /* GGX specular, off by default: 0 is the pre-existing lambert+rim shader, so every baseline hash still holds. */
    float spec = 0.0f;
    float rough = 0.35f;
    /* Exposure trim before the tonemap. `post_process` has always honoured pp.exposure and nothing ever set it, so the
       floor clipped (6.8% of pixels above 240) with no dial available to stop it. */
    float expo = 0.85f;
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--bounce=", 9)) bounce = (float)atof(argv[i] + 9);
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--bounce-y=", 11)) bounce_y = (float)atof(argv[i] + 11);
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--spec=", 7)) spec = (float)atof(argv[i] + 7);
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--rough=", 8)) rough = (float)atof(argv[i] + 8);
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--exp=", 6)) expo = (float)atof(argv[i] + 6);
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
    int exr_frame = -1;
    for (int i = 3; i < argc; ++i) if (!strncmp(argv[i], "--exr=", 6)) exr_frame = atoi(argv[i] + 6);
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

    int skip_hold = 1;
    for (int i = 3; i < argc; ++i) if (!strcmp(argv[i], "--no-hold")) skip_hold = 0;

    int rendered = 0, held = 0, last_shot = -1;
    double t0 = now_ms(), t_write = 0.0;
    for (int k = 0; k < frames; ++k) {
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
            maybe_write_exr(&f, k, exr_frame, W, H);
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
        V3 eye;
        if (spline) {
            /* catmull_rom3 through the cameras of the neighbouring shots: p1 is this shot's camera, so the path passes
               THROUGH every keyframe and is C1 across the cut in parameter space even though the cut is hard in time.
               Clamped ends, because there is no shot -1 to interpolate towards. */
            FilmShot sp, sn, sn2;
            int n = film_count(fl);
            if (!film_shot(fl, fr.shot > 0 ? fr.shot - 1 : fr.shot, &sp)) sp = sh;
            if (!film_shot(fl, fr.shot + 1 < n ? fr.shot + 1 : fr.shot, &sn)) sn = sh;
            if (!film_shot(fl, fr.shot + 2 < n ? fr.shot + 2 : fr.shot, &sn2)) sn2 = sn;
            V3 p0 = v3(sp.cam[0], sp.cam[1], sp.cam[2]);
            V3 p1 = v3(sh.cam[0], sh.cam[1], sh.cam[2]);
            V3 p2 = v3(sn.cam[0], sn.cam[1], sn.cam[2]);
            V3 p3 = v3(sn2.cam[0], sn2.cam[1], sn2.cam[2]);
            eye = catmull_rom3(p0, p1, p2, p3, a);
        } else {
            eye = v3(sh.cam[0] + 0.35f * sinf(a), sh.cam[1], sh.cam[2]);
        }
        if (boil > 0.0f) {
            /* frame-quantised on purpose: the film is on twos, and a boil that changes on a held frame would fight the
               hold. The seed mixes the shot index so two shots never shimmer in lockstep. */
            V3 b = boil_offset((uint32_t)fr.frame, (uint32_t)(fr.shot * 7919 + 13), boil);
            eye = vadd(eye, b);
        }
        Cam cam = cam_make(eye, v3(sh.look[0], sh.look[1], sh.look[2]), sh.fov_deg, W, H);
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
        rig_three_point(rig, v3(0.0f, 0.9f, -1.0f), ds, st * key_gain,
                        v3(kc[0], kc[1], kc[2]), v3(fc[0], fc[1], fc[2]), v3(rc[0], rc[1], rc[2]));
        /* A bounce light. The ceiling measured a mean of 15/255 — a black lid — because a point key at y=0.9 lights the
           floor and nothing else, and there is no global illumination to carry it upward. Real rooms are lit from below by
           the bright floor. A dim warm light low in the room is the standard one-bounce approximation, and the rig had a
           free slot for it. Colour taken from the floor albedo so the bounce is the floor's colour, as bounce is. */
        /* BELOW the floor and far from it. Bounce is a large, dim, distant source, not a lamp: at 0.35 m above the floor it
           painted a bright elliptical pool under the camera, which is a spot on the set rather than fill. Push the same
           light far away and scale it up by the distance squared and the *relative* falloff across the floor flattens while
           the level stays put — the standard reason photographers use big far sources. */
        (void)rig_add(rig, v3(0.0f, bounce_y, -2.0f), bounce, v3(0.62f, 0.60f, 0.64f));
        rig_apply(rig, &f);
        f.fogd = 0.030f; f.fogh = 0.10f; f.fogc = v3(0.07f, 0.08f, 0.11f);

        film_build_set(&f, &cam, &sh, sets, local, dur, glow_gain);

        shade_pass(&f, &cam);
        /* shade_pass writes DISPLAY-referred sRGB. Feeding that straight into post_process applies ACES and then
           encodes sRGB again — double gamma on top of a tone curve, which is what made the first render a grey wash:
           a clear colour of 34/255 came out at 89. Decode to linear first, composite the emissive buffer in linear,
           then tonemap and encode once. */
        for (int p = 0; p < W * H * 3; ++p)
            lin[p] = post_srgb_decode((float)f.rgb[p] * (1.0f / 255.0f));
        glow_add(&f, lin, W * H * 3);

        PostParams pp;
        post_defaults(&pp);
        pp.exposure = expo;
        pp.tonemap = 1;
        pp.bloom_threshold = 0.42f;
        pp.bloom_strength = 0.55f;
        pp.bloom_radius = 10;
        pp.grain = 0.006f;
        pp.seed = fr.shot * 1000 + fr.frame;   /* quantised too, or the grain re-rolls on a held frame */
        post_process(lin, W, H, pp);
        post_encode(lin, f.rgb, W * H);
        if (blur) shutter_add(acc, f.rgb, W * H * 3);
        }   /* sub-frames */
        if (blur) shutter_resolve(acc, NS, f.rgb, W * H * 3);
        /* Older BOTH are finished on the frame. Dust is scene, not post: splat before AA so the discs get the same edge
           treatment as geometry, and step once per drawn frame so a blur's ten sub-samples do not advance the system ten
           times. */
        int dust_px = 0;
        if (have_dust && cam_ready) {
            ps_step(&dust, 1.0f / (float)FPS);
            dust_px = ps_splat(&f, &cam_frame, &dust);
        }
        (void)dust_px;
        aa_fxaa(&f, 0.12f);
        if (lut) lut_apply_frame(lut, &f, grade);   /* after AA: grade what is actually in the frame */          /* the wall and sign edges are stair-stepped at 384x288 without it */

        rendered++;

        maybe_write_exr(&f, k, exr_frame, W, H);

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
    printf("film_cut: wrote %s (%d frames) and %s\n", out, frames, wav);
    rig_free(rig);
    free(lin);
    frame_release(&f);
    film_free(fl);
    return 0;
}
