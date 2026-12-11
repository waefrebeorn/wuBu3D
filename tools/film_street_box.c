/* film_street_box -- the two box-quad primitives every street prop is built from, moved out of film_street.c
   by the size gate (film_street.c was 646 lines; the draw path below it is the film itself). Declarations live
   in film_sets_priv.h next to the other street internals; the debug globals (g_bq/bq_lo/bq_hi, WU_SKIP_LO/HI
   bisect) moved with the function that owns them -- nothing else in film_street.c referenced them. */
#include "film_sets_priv.h"
#include "../src/wu_math.h"
#include "../src/wu_tex.h"
#include "../src/wu_text.h"
#include "../src/wu_mesh.h"
#include "../src/wu_shadow.h"
#include "../src/wu_render.h"    /* draw_mesh_deferred */

/* Box-face UV scale in metres (all faces share it; value unchanged). */
#define SB_UV_SCALE 0.55f
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* One box, six textured quads, no mesh allocation: every prop in the street is made of these, and a prop that is
   a real box has a lit side and a dark side, which is the whole difference between a street and a collage. */
static int g_bq = 0;             /* draw index, for bisecting "what is that big thing in frame" */
static int bq_lo = -2, bq_hi = -1;   /* -2 = unset */

void film_street_box_quads(Frame *f, Cam *cam, const Tex *t, V3 c, V3 s, const float tint[3], int two_sided)
{
    if (bq_lo == -2) {
        const char *l = getenv("WU_SKIP_LO"), *h = getenv("WU_SKIP_HI");
        bq_lo = l ? atoi(l) : -1;
        bq_hi = h ? atoi(h) : -1;
    }
    int idx = g_bq++;
    if (getenv("WU_DRAW_LOG"))
        fprintf(stderr, "bq %3d  c %7.2f %6.2f %7.2f  s %6.2f %6.2f %6.2f\n", idx, c.x, c.y, c.z, s.x, s.y, s.z);
    if (bq_lo >= 0 && idx >= bq_lo && idx <= bq_hi) return;
    float x0 = c.x - s.x * 0.5f, x1 = c.x + s.x * 0.5f;
    float y0 = c.y - s.y * 0.5f, y1 = c.y + s.y * 0.5f;
    float z0 = c.z - s.z * 0.5f, z1 = c.z + s.z * 0.5f;
    V3 front[4] = { v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1) };
    V3 back[4]  = { v3(x1, y0, z0), v3(x0, y0, z0), v3(x0, y1, z0), v3(x1, y1, z0) };
    V3 left[4]  = { v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0) };
    V3 right[4] = { v3(x1, y0, z1), v3(x1, y0, z0), v3(x1, y1, z0), v3(x1, y1, z1) };
    V3 top[4]   = { v3(x0, y1, z1), v3(x1, y1, z1), v3(x1, y1, z0), v3(x0, y1, z0) };
    float su = s.x * SB_UV_SCALE, sv = s.y * SB_UV_SCALE;
    tex_quad_uv(f, cam, t, front, v3(0, 0, 1), tint, two_sided, 0, 0, su, sv);
    tex_quad_uv(f, cam, t, back,  v3(0, 0, -1), tint, two_sided, 0, 0, su, sv);
    tex_quad_uv(f, cam, t, left,  v3(-1, 0, 0), tint, two_sided, 0, 0, sv, sv);
    tex_quad_uv(f, cam, t, right, v3(1, 0, 0), tint, two_sided, 0, 0, sv, sv);
    tex_quad_uv(f, cam, t, top,   v3(0, 1, 0), tint, two_sided, 0, 0, su, s.z * SB_UV_SCALE);
}

/* FLAT COLOUR FOR PROPS. Every street prop took &floor_tex and had its colour multiplied by the pavement's brick, so
   a school-bus-yellow shell rendered maroon-brown at every distance and no arrangement of the vehicle ever read as a
   bus. Dropping the texture (NULL) renders black instead of the tint, because the sampler multiplies a real buffer.
   One white 1x1 tile is the honest fix: tint * 1.0 is the colour the caller asked for. */
void film_prop_box_quads(Frame *f, Cam *cam, V3 c, V3 s, const float col[3])
{
    /* UNLIT. The tint reached the quad correctly (WU_TINTDBG: 0.920 0.680 0.100 against a white 1x1 texel) and the
       bus still rendered pale pink, so the displacement is in the shade path, not in the colour: lit surfaces are
       multiplied by a light that is far above 1 on these shots. tex_quad_emit is the unlit path -- the colour lands as
       asked. A painted vehicle is the right thing to leave unlit anyway; a bus is not a shaded wall. */
    static const uint8_t w1[3] = { 255, 255, 255 };
    static const Tex flat = { w1, 1, 1 };
    /* THE UNLIT PROP PATH HAD NO LOG, so the bus - every part of which is drawn here - could not be found in a frame. Three
       colour edits to its front went in blind. It logs now, with its colour, because "what is painting that white panel"
       is a question the tint answers and the size does not. */
    if (getenv("WU_DRAW_LOG"))
        fprintf(stderr, "pq c %7.2f %6.2f %7.2f  s %6.2f %6.2f %6.2f  col %.2f %.2f %.2f\n",
                c.x, c.y, c.z, s.x, s.y, s.z, col[0], col[1], col[2]);
    /* INDEX TINT. Every vehicle quad in a unique flat colour, so a surface that will not answer to its own colour can be
       named in ONE render by the colour it comes out. WU_INDEX_TINT=1, render, look: the colour IS the index. */
    static const float pal[13][3] = { {1,0,0},{0,1,0},{0,0,1},{1,1,0},{1,0,1},{0,1,1},{1,1,1},
                                      {1,.5f,0},{.5f,0,1},{.5f,.5f,.5f},{1,.75f,.8f},{.5f,1,0},{0,.5f,.5f} };
    static int pq_idx = 0;
    float idx_col[3];
    const float *use = col;
    /* GREY-LADDER ID. Thirteen palette colours identify a surface only if you can tell magenta from crimson at a glance;
       a grey ladder can be READ BACK from the albedo buffer, because a pixel carries a number and no projection is
       needed to ask "which prop is this". Each quad gets grey 0.06 + 0.92*k/13, so the albedo red channel recovers k. */
    if (getenv("WU_INDEX_GREY")) {
        int k = pq_idx % 14;
        float gg = 0.06f + 0.92f * (float)k / 13.0f;
        idx_col[0] = gg; idx_col[1] = gg; idx_col[2] = gg;
        use = idx_col;
        if (getenv("WU_DRAW_LOG")) fprintf(stderr, "pq grey %d %.3f c %.2f %.2f %.2f s %.2f %.2f %.2f\n", k, (double)gg,
                                            (double)c.x, (double)c.y, (double)c.z, (double)s.x, (double)s.y, (double)s.z);
        pq_idx++;
    } else if (getenv("WU_INDEX_TINT")) {
        int k = pq_idx % 13;
        idx_col[0] = pal[k][0]; idx_col[1] = pal[k][1]; idx_col[2] = pal[k][2];
        use = idx_col;
        if (getenv("WU_DRAW_LOG")) fprintf(stderr, "pq idx %d\n", k);
        pq_idx++;
    }
    float x0 = c.x - s.x * 0.5f, x1 = c.x + s.x * 0.5f;
    float y0 = c.y - s.y * 0.5f, y1 = c.y + s.y * 0.5f;
    float z0 = c.z - s.z * 0.5f, z1 = c.z + s.z * 0.5f;
    V3 front[4] = { v3(x0, y0, z1), v3(x1, y0, z1), v3(x1, y1, z1), v3(x0, y1, z1) };
    V3 back[4]  = { v3(x1, y0, z0), v3(x0, y0, z0), v3(x0, y1, z0), v3(x1, y1, z0) };
    V3 left[4]  = { v3(x0, y0, z0), v3(x0, y0, z1), v3(x0, y1, z1), v3(x0, y1, z0) };
    V3 right[4] = { v3(x1, y0, z1), v3(x1, y0, z0), v3(x1, y1, z0), v3(x1, y1, z1) };
    V3 top[4]   = { v3(x0, y1, z1), v3(x1, y1, z1), v3(x1, y1, z0), v3(x0, y1, z0) };
    /* CULL BACK FACES (two_sided=0): these boxes are convex and opaque and the camera is never inside one, so a
       far face can never win a depth test it was drawn into -- it only paid the full tex_tri scan over the same
       pixels the near faces cover (measured: the bus chunk halved on twobit 557, frames byte-identical). The
       old two_sided=1 also flipped gnrm for drawn back faces; with the cull, winning pixels keep the front
       face's normal, which is the same value. If a shot ever puts the camera inside a prop box, this is the
       line to revisit -- street_gate byte-compares the street frames and would catch the difference. */
    tex_quad(f, cam, &flat, front, v3(0, 0, 1), use, 0);
    tex_quad(f, cam, &flat, back,  v3(0, 0, -1), use, 0);
    tex_quad(f, cam, &flat, left,  v3(-1, 0, 0), use, 0);
    tex_quad(f, cam, &flat, right, v3(1, 0, 0), use, 0);
    tex_quad(f, cam, &flat, top,   v3(0, 1, 0), use, 0);
}

