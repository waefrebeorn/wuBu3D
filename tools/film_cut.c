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
#include "film_opts.h"
#include "film_desc.h"
#include "film_cast.h"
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

    /* One character, standing in the room: auto-rigged by wu_skin at startup, posed and skinned per frame. */
    FilmCast *cast = NULL;
    if (o.cast) {
        /* On the aim line of the sign shot (look x = -0.35), far enough back to be a figure in a room rather than a
           torso against the lens: the first placement at (0.55, 0, -1.15) filled the right third of the frame. */
        cast = cast_new(v3(-0.55f, 0.0f, -2.0f), 1.0f);
        if (!cast) { printf("film_cut: could not rig the cast\n"); return 1; }
        printf("film_cut: cast rigged from %d joints\n", cast_joints(cast));
    }

    /* A frame range makes a full-resolution comparison possible at all: 1080x1920 is 6.22 MB per frame and the whole
       film is 15.7 GB, which does not fit on this box. Rendering 60-frame chunks keeps each artefact ~370 MB.
       A chunk cannot use the hold — the previous frame's buffer belongs to a chunk that was never rendered — so holds are
       disabled for ranged runs and every frame is drawn. */
    int k0 = o.from < 0 ? 0 : o.from;
    int k1 = (o.to < 0 || o.to >= frames) ? frames - 1 : o.to;
    if (o.to >= 0 || o.from > 0) { skip_hold = 0; }
    if (k0 > k1) { printf("film_cut: empty range %d..%d\n", k0, k1); k0 = k1 = 0; }

    int rendered = 0, held = 0, last_shot = -1;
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
        const int set_now = (o.set_override >= 0) ? o.set_override : sh.set;
        if (set_now == WU_SET_WOODS) {
            /* DAYLIGHT. The room's rig is a dim key plus a grey bounce, which is right for an interior and makes a
               woodland read as night. An exterior gets a sky colour and a sun: one strong, distant, high key so the
               falloff across the ground flattens the way sunlight does. Sky is the clear colour, because there is no
               skybox yet and a bright clear beats a black one. */
            frame_clear(&f, 128, 158, 196);
            glow_clear(&f);
            rig_free(rig);
            rig = rig_new(4);
            if (rig) {
                /* rig_add's falloff is 1/(1+d^2) un-normalised: a light 11 m up at strength 2.2 contributes 0.018 and the
                   frame came out as night. rig_three_point NORMALISES at its working distance, which is the whole reason
                   the preset exists — so the sun is the preset's key at a far distance and a high gain. */
                rig_three_point(rig, v3(3.0f, 7.5f, -3.5f), 9.0f, 2.6f,
                                v3(1.00f, 0.96f, 0.86f),    /* sunlit */
                                v3(0.72f, 0.82f, 1.00f),    /* sky fill */
                                v3(0.90f, 0.88f, 0.80f));
                /* GROUND BOUNCE — the term that was missing, and the reason every canopy underside went to black. It sits
                   below the canopy and above the ground; the ground is not in the shadow map (only the trees and the
                   character are), so this light reaches the leaf undersides, which is what happens outdoors. */
                rig_add(rig, v3(0.0f, -0.6f, -2.5f), 9.0f, v3(0.42f, 0.60f, 0.38f));
            }
            f.fogd = 0.030f; f.fogh = 0.06f; f.fogc = v3(0.55f, 0.66f, 0.80f);        /* 0.010 left the treeline as saturated as the near trees */
            /* Sunlit day under a blue sky over green grass: upward faces see the sky, downward faces see the ground. */
            f.amb_sky    = v3(0.30f, 0.36f, 0.46f);
            f.amb_ground = v3(0.34f, 0.42f, 0.26f);
        }
        rig_apply(rig, &f);
        if (set_now == WU_SET_WOODS) {
            /* Light 0 is the sun: mark it directional and move it far along its own direction, so the treeline is lit by
               the same sun as the foreground instead of by 1/(1+d^2) of it. */
            f.ldir[0] = 1;
            /* A directional light's intensity is a RADIANCE, not the preset's distance-normalised number: the preset's
               value is gain*(1+d^2) (~213 at 9 m) because the shader was going to divide it back down. Marking the light
               directional skips that division, so the value has to be replaced, not inherited — inheriting it blew the
               frame to white. */
            f.lint[0] = 1.15f;
            f.lcol[0] = v3(1.00f, 0.96f, 0.86f);
            /* Behind the camera and high: the first direction put the sun behind the SUBJECT, so his front was lit only
               by sky ambient and read grey. A key from over the camera's shoulder lights the face and throws the shadows
               away from the viewer, which is what the reference shots do. */
            f.lights[0] = vadd(cam.eye, v3(16.0f, 84.0f, 30.0f));
        }
        f.fogd = 0.030f; f.fogh = 0.10f; f.fogc = v3(0.07f, 0.08f, 0.11f);

        /* When a subject is on set, the camera is DERIVED from the framing rather than taken from the shot's hand-tuned
           eye/look: that is the difference between "shot 2 is a close-up" and numbers that happened to look right once. */
        if (cast && o.framing > 0.0f) {
            cam = framing_cam(v3(-0.55f, 0.0f, -2.0f), o.framing, 0.0f, 0.0f, sh.fov_deg, W, H);
            if (k == k0) {
                /* self-check by silhouette: the framing is a claim about how tall the subject is in frame, so measure the
                   object-ID pass rather than trusting the arithmetic that produced the camera. */
                int t = 0, b = 0;
                long px = 0;
                float got = 0.0f;
                if (cast_silhouette(cast, &cam, W, H, &t, &b, &px, &got))
                    printf("film_cut: framing %.2f -> eye (%.2f, %.2f, %.2f); silhouette %d..%d = %.3f of height (%ld px)\n",
                           (double)o.framing, (double)cam.eye.x, (double)cam.eye.y, (double)cam.eye.z,
                           t, b, (double)got, px);
                else
                    printf("film_cut: framing %.2f -> eye (%.2f, %.2f, %.2f); silhouette EMPTY (subject off frame)\n",
                           (double)o.framing, (double)cam.eye.x, (double)cam.eye.y, (double)cam.eye.z);
            }
        }

        FilmShot drawn = sh;
        drawn.set = set_now;                                  /* the override decided above, before the light rig */
        film_build_set(&f, &cam, &drawn, sets, local, dur, glow_gain, cast ? cast_mesh(cast) : NULL);
        /* posed and skinned before shading, so the character is lit and shadowed like the set it stands in */
        if (cast) { cast_pose_idle(cast, t); cast_draw(cast, &f, &cam); }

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
        /* Exteriors are calibrated, not dialled. Sweep after the hemispheric ambient landed (0.39 -> 122.9, 0.22 -> 88.0,
           0.14 -> 65.4) interpolates to 0.217 for the reference median of 87.1. Each time the lighting changed the
           calibration had to be redone, which is why the table lives in docs/METER.md rather than in a comment. */
        pp.exposure = (set_now == WU_SET_WOODS && expo == 0.85f) ? 0.350f : expo;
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
        /* Captions come from the film's own track, asked for by wall-clock time — the same question the picture asks.
           A sentence running across a cut is the format's signature (docs/REF_SHORTS.md), and that is impossible to
           express as a property of a shot. Drawn after the LUT so the grade does not tint the type. */
        {
            float cap_a = 0.0f;
            const char *cap = film_caption_at(fl, t, &cap_a);
            if (cap) {
                static const uint8_t cap_col[3] = { 255, 255, 255 };
                static const uint8_t cap_out[3] = { 6, 6, 10 };
                /* 0.74 of the height: in the lower third, above phone UI chrome, which is where all three references
                   sit their type. Size is fit to length by text_face_fit, whose fractions were measured off them. */
                text_face_fit(&f, cap, 0.74f, 0.082f, 0.90f, cap_col, cap_out, 3, NULL);
            }
        }
        /* Colour match to the target shot's measured mean. A colourist does exactly this against a reference: measure the
           mean of the plate, measure the mean of the reference, correct. It is applied AFTER the grade and BEFORE the
           caption so the type stays white. Without --ref there is no profile and nothing happens. */
        if (o.ref) {
            int ri = film_ref_shot_at(t);
            if (ri >= 0) {
                const unsigned char *tgt = REF_SHOTS[ri].rgb;
                double sum[3] = { 0, 0, 0 };
                int npx = W * H;
                for (int p = 0; p < npx; ++p) {
                    sum[0] += f.rgb[p * 3]; sum[1] += f.rgb[p * 3 + 1]; sum[2] += f.rgb[p * 3 + 2];
                }
                for (int ch = 0; ch < 3; ++ch) {
                    double ours = sum[ch] / npx;
                    double want = (double)tgt[ch];
                    double gain = ours > 1.0 ? want / ours : 1.0;
                    if (gain > 3.0) gain = 3.0;
                    if (gain < 0.2) gain = 0.2;
                    for (int p = 0; p < npx; ++p) {
                        double v = (double)f.rgb[p * 3 + ch] * gain;
                        f.rgb[p * 3 + ch] = (uint8_t)(v > 255.0 ? 255.0 : (v < 0.0 ? 0.0 : v));
                    }
                }
            }
        }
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
    cast_free(cast);
    rig_free(rig);
    free(lin);
    frame_release(&f);
    film_free(fl);
    return 0;
}
