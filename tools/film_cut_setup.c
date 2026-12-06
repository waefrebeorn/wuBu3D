/* film_cut_setup -- startup blocks extracted from film_cut.c main by the size gate (623 lines). The
   bodies are verbatim; only the locals became parameters/out-params. */
#include "film_cut_setup.h"
#include "film_cast2.h"
#include "../src/wu_shutter.h"   /* shutter_samples, for the accumulator setup */
#include "../src/wu_math.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int film_cut_setup_dust(ParticleSystem *dust, int dust_cap)
{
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
        have_dust = (ps_init(dust, dust_cap, e, dust_ramp, 4, 0x5eed1234u) == 0);
        /* ps_init zeroes the system, so this has to come after it. Lit dust: the key in this room is the only thing that
           makes a mote visible, and a mote 6 m from it should be nearly gone. */
        if (have_dust) { dust->light_scale = 1.0f; dust->additive = 1; }
    }
    return have_dust;
}

int film_cut_setup_grade_accum(Frame *f, float grade, float spec, float rough, int blur, int W, int H,
                               Lut3D **lut_out, double **acc_out, int *ns_out)
{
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
    f->spec_gain = spec;
    f->spec_rough = rough;

    const int NS = blur ? shutter_samples(180.0f, 20) : 1;
    double *acc = blur ? (double *)calloc((size_t)W * H * 3, sizeof(double)) : NULL;
    if (blur && !acc) { printf("no accumulator\n"); return 1; }
    *lut_out = lut; *acc_out = acc; *ns_out = NS;
    return 0;
}

FilmCast *film_cut_rig_cast(int want, FilmCast **cast2_out)
{
    FilmCast *cast = NULL;
    *cast2_out = NULL;
    if (want) {
        cast = cast_new(v3(0.0f, 0.0f, 0.0f), 1.0f);
        if (!cast) { printf("film_cut: could not rig the cast\n"); return NULL; }
        printf("film_cut: cast rigged from %d joints\n", cast_joints(cast));
        /* No second body can be requested by this record: FilmShot (wu_film.h) has no pose_b field - that is
           ToonShot staging, and this loop is the WuFilm host. film_cast2_new(0) rigs nobody, as its header promises. */
        *cast2_out = film_cast2_new(0);
    }
    return cast;
}
