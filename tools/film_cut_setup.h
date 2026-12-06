#ifndef FILM_CUT_SETUP_H
#define FILM_CUT_SETUP_H
/* film_cut_setup.h -- the startup blocks film_cut.c's main used to carry inline (dust system, LUT/accumulator,
   cast rig): extracted by the size gate so main reads as parse -> setup -> loop -> finish. Return conventions
   match the inline code they replaced: setup_dust returns have_dust (0/1), the other two report failure the
   way the inline returns did (nonzero / NULL) with the same messages printed. */
#include "../src/wu_render.h"      /* Frame */
#include "../src/wu_lut.h"         /* Lut3D */
#include "../src/wu_particles.h"   /* ParticleSystem */
#include "film_cast.h"             /* FilmCast */

int film_cut_setup_dust(ParticleSystem *dust, int dust_cap);
int film_cut_setup_grade_accum(Frame *f, float grade, float spec, float rough, int blur, int W, int H,
                               Lut3D **lut_out, double **acc_out, int *ns_out);
FilmCast *film_cut_rig_cast(int want, FilmCast **cast2_out);

#endif
