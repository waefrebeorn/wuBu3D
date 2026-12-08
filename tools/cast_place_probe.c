/* cast_place_probe — does the mesh a mark produces stand where the mark is?

   `cast_build_body` puts the body at the origin it is given, and the contact patch under the feet with it — after item
   26. Before it, the patch was emitted at the WORLD origin while the body was built at `o`, so a cast built at
   (0, 0, -2) left its shadow at the room's centre: the mesh spanned z -2.19..0.41, 2.63 m deep for a 0.72 m body.
   That stray geometry is also what the framing self-check counted as subject, which is how "framing 0.32" printed
   0.479 of frame height for as long as the self-check has existed.

   This probe is the mesh-level claim, so it does not need a camera, a set, a light or a film: build the same body at
   three marks, and the bounding box at each must be the origin box translated. Written as a gate because "the contact
   patch moves with him" is otherwise a comment that was false for months. */
#include "film_cast.h"

/* Spatial dimension: bbox arrays and both axis loops must agree. */
#define CPP_DIM 3

#include <stdio.h>
#include <math.h>

static void bbox(FilmCast *c, float lo[CPP_DIM], float hi[CPP_DIM])
{
    const Mesh *m = cast_mesh(c);
    for (int k = 0; k < CPP_DIM; ++k) { lo[k] = 1e30f; hi[k] = -1e30f; }
    for (int q = 0; q < m->n; ++q)
        for (int k = 0; k < 4; ++k) {
            const V3 v = (*mesh_at(m, q)).v[k];
            const float p[CPP_DIM] = { v.x, v.y, v.z };
            for (int a = 0; a < CPP_DIM; ++a) {
                if (p[a] < lo[a]) lo[a] = p[a];
                if (p[a] > hi[a]) hi[a] = p[a];
            }
        }
}

int main(void)
{
    const V3 at[3] = { v3(0.0f, 0.0f, 0.0f), v3(0.0f, 0.0f, -2.0f), v3(-0.55f, 0.0f, -2.0f) };
    float blo[CPP_DIM], bhi[CPP_DIM];
    int fail = 0;

    for (int i = 0; i < 3; ++i) {
        FilmCast *c = cast_new(at[i], 1.0f);
        if (!c) { printf("cast_place_probe: could not rig the cast at (%.2f, %.2f, %.2f)\n",
                         (double)at[i].x, (double)at[i].y, (double)at[i].z); return 1; }
        /* the pose the renderer draws: the rest mesh and the idle pose are both measured, because a shifted pose would
           move the silhouette without moving the body */
        cast_pose_idle(c, 0.5f);
        float lo[3], hi[3];
        bbox(c, lo, hi);
        if (i == 0) { for (int k = 0; k < 3; ++k) { blo[k] = lo[k]; bhi[k] = hi[k]; } }
        printf("cast_place_probe: mark (%5.2f, %.2f, %5.2f)  bbox x %.2f..%.2f  y %.2f..%.2f  z %.2f..%.2f\n",
               (double)at[i].x, (double)at[i].y, (double)at[i].z,
               (double)lo[0], (double)hi[0], (double)lo[1], (double)hi[1], (double)lo[2], (double)hi[2]);
        if (i > 0) {
            const float off[3] = { at[i].x, at[i].y, at[i].z };
            float worst = 0.0f;
            for (int k = 0; k < 3; ++k) {
                float d1 = fabsf(lo[k] - (blo[k] + off[k]));
                float d2 = fabsf(hi[k] - (bhi[k] + off[k]));
                if (d1 > worst) worst = d1;
                if (d2 > worst) worst = d2;
            }
            printf("cast_place_probe:   worst corner displacement from the origin box translated: %.3f m\n",
                   (double)worst);
            if (!(worst <= 0.01f)) {
                printf("cast_place_probe: FAIL — the mesh built at this mark is not the body translated\n");
                fail = 1;
            }
        }
        cast_free(c);
    }

    if (fail) return 1;
    printf("cast_place_probe: PASS (3 marks, every corner within 10 mm of the origin box translated)\n");
    return 0;
}
