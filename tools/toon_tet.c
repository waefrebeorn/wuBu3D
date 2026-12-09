/* toon_tet.c -- the F17 volumetric tet body (src/wu_tet) staged in the film pipeline as an
   env-gated prop (WU_TET_TEST): a Stable-Neo-Hookean tet cube dropped from a height beside
   the lead and left to settle on the ground -- the volumetric sibling of the cloth banner.
   Fixed 1/300 catch-up from absolute film time, so the state is a pure function of t (two
   renders are bit-identical); re-initialises only on a shot-level anchor jump. Kept in its
   own TU so toon_props.c stays under the size gate. */
#include "toon_props.h"
#include "../src/wu_tet.h"
#include "../src/wu_mesh.h"   /* mesh_init */
#include "../src/wu_render.h" /* draw_mesh_deferred, m4_trs */
#include <math.h>
#include <stdlib.h>
#include <stdio.h>

/* Named physical params (the proven F17 config: the same mu/lambda/spacing/dt the scale
   benchmark and the standing gate use, so the prop and the benchmark cannot drift). */
#define TET_CELLS 5          /* 5x5x5 lattice -> 216 points */
#define TET_SPACING 0.12f
#define TET_MU 60.0f
#define TET_LAMBDA 240.0f
#define TET_DT (1.0f / 300.0f)
#define TET_GRAV -9.81f
#define TET_ITERS 25
#define TET_OFFSET 1.25f     /* beside the lead, along the camera-right */
#define TET_DROP 1.00f       /* release height */
#define TET_JUMP 1.5f        /* re-anchor threshold: a shot-level move, not a walk */
#define TET_EPS 0.0001f
#define TET_BIG 1e9f
#define TET_COL_R 224
#define TET_COL_G 150
#define TET_COL_B 48

void toon_tet_prop(ToonStageCtx *x, const ToonShot *sh, float t)
{
    (void)sh;
    if (!getenv("WU_TET_TEST")) return;   /* staged only; env-gated like the other props */
    static TetBody tb; static Mesh tm; static int tb_init = 0;
    static float tb_t = 0.0f; static V3 tb_anchor;
    const float fx = sinf(x->ayaw), fz = cosf(x->ayaw);
    V3 anchor = v3(x->pa.x + fx * TET_OFFSET, TET_DROP, x->pa.z + fz * TET_OFFSET);  /* out + up */
    float jump = vlen(v3(anchor.x - tb_anchor.x, 0.0f, anchor.z - tb_anchor.z));
    if (!tb_init || t < tb_t - TET_EPS || jump > TET_JUMP) {
        if (tb_init) tet_body_free(&tb);
        tet_body_init(&tb, TET_CELLS, TET_CELLS, TET_CELLS, TET_SPACING, TET_MU, TET_LAMBDA);
        tb.ground_on = 1; tb.ground_y = 0.0f;
        /* rigid offset like tet_scale's drop -- per-point reseating desyncs the 216-point
           lattice and the body collapses on impact; zero velocity via prev = x */
        for (int i = 0; i < tb.n; ++i) {
            tb.p[i].x.x += anchor.x; tb.p[i].x.y += anchor.y; tb.p[i].x.z += anchor.z;
            tb.p[i].prev = tb.p[i].x;
        }
        if (!tm.head) mesh_init(&tm);
        tb_anchor = anchor; tb_t = 0.0f; tb_init = 1;
    }
    while (tb_t < t - TET_EPS) {
        tet_body_step(&tb, TET_DT, (V3){0.0f, TET_GRAV, 0.0f}, 1.0f, TET_ITERS);
        tb_t += TET_DT;
    }
    tm.n = 0;
    tet_to_mesh(&tb, &tm, TET_COL_R, TET_COL_G, TET_COL_B);   /* amber, distinct from the lead */
    draw_mesh_deferred(x->f, &x->c, &tm, m4_trs(v3(0.0f, 0.0f, 0.0f), 0.0f, 1.0f), 1);
    float tby = TET_BIG; for (int i = 0; i < tb.n; ++i) if (tb.p[i].x.y < tby) tby = tb.p[i].x.y;
    fprintf(stderr, "TETSTATE t=%.3f miny=%.4f vol=%.4f qn=%d\n", t, tby, tet_body_volume(&tb), tm.n);
}
