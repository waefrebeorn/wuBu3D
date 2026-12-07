/* film_clutter.c -- what is standing behind the subject, measured on the graded frame.

This was 150 of film_cast.c's lines and the last thing there to depend on the frame's COLOUR rather than its depth:
cast_visibility answers "is he seen", this answers "is something standing where he reads". film_cast.c went over the
600-line gate again (637) when the outline measure landed, so the composition half moved here -- the same split item
24 made for the HUD.

Item 29's history lives here: the probe read scene_rgb before shade_pass had run for six attempts and got a constant
luma of 37.0 on every frame of every film, because the actor's pixels still held the set's background. It is called on
the graded buffer now (toon_vis.c owns the ordering), and the actor's mean luma varies from 79 to 131 across ./toon's
shots, which is what a body looks like.
*/
#include "film_cast.h"

/* Clutter-probe constants (values unchanged). */
#define CLUTTER_TOP_N           6     /* brightest behind-outline candidates kept */
#define CLUT_FAR_Z            1e29f /* depth-buffer "nothing drawn" value */
#define CLUT_CH 3
#define CLUTTER_BRIGHT_MARGIN   45.0f /* luma above the actor's that counts as bright */

static float clutter_luma(const uint8_t *p)
{
    return 0.299f * (float)p[0] + 0.587f * (float)p[1] + 0.114f * (float)p[2];
}

#include "../src/wu_render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* COMPOSITION, NOT JUST OCCLUSION.

   Visibility says whether the subject is seen; it says nothing about whether something is standing where he reads. The rail
   shot measured 0.98 visible and still had a lit green signal aspect directly behind the character's head, which reads as a
   box balanced on his hat. That is not occlusion -- he is fully visible -- it is a strong-edged object sharing his
   silhouette boundary at nearly the same depth.

   This walks the boundary of the cast mask and asks, for each pixel: is there something within 1.5 m BEHIND the actor here
   whose brightness jumps by more than 60 levels against him? Returns the fraction of boundary pixels that qualify. A clean
   frame sits near zero; a lamp behind a head is a spike. */
int cast_boundary_clutter(FilmCast *c, Cam *cam, int w, int h, V3 place, float yaw, const Frame *scene,
                          const uint8_t *scene_rgb, float *frac)
{
    if (!c || !cam || !scene || !scene_rgb || w < 4 || h < 4) return 0;
    /* THE MASK MUST BE THE BODY THE LENS DREW (item 29). This rasterised at yaw 0 while the host drew the cast at
       sh->ayaw / sh->byaw, so on a turned character the outline it walked was a pose no frame contained -- and the
       brightest thing "behind" it was the character's own shirt, 28 cm in front of the phantom surface. */
    if (getenv("WU_CAST_YAW0")) yaw = 0.0f;
    Frame m;
    if (!frame_alloc(&m, w, h, 1)) return 0;
    frame_clear(&m, 0, 0, 0);
    draw_mesh_deferred(&m, cam, (Mesh *)cast_mesh(c), m4_trs(place, yaw, 1.0f), 0);

    /* THE QUESTION IS NOT "WHAT TOUCHES HIS OUTLINE". An edge walk answered that and returned zero on a frame with a lit
       signal aspect reading as a box balanced on the character's hat, because the lamp was inside the screen area of his
       silhouette -- showing through the notch between head and shoulders -- not beside it. What matters is the holes:
       non-cast pixels enclosed by the body inside its own bounding box. Flood from the bbox border across everything that
       is not the body; whatever the flood cannot reach is a hole, and a hole filled with something much brighter than the
       actor is scenery wearing him as a frame. */
    int x0 = w, x1 = -1, y0 = h, y1 = -1;
    long body = 0;
    double luma_sum = 0.0;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        int i = y * w + x;
        if (m.zb[i] >= CLUT_FAR_Z) continue;
        body++;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
        int b = i * CLUT_CH;
        luma_sum += 0.299 * scene_rgb[b] + 0.587 * scene_rgb[b + 1] + 0.114 * scene_rgb[b + 2];
    }
    if (body == 0 || x1 < x0) { frame_release(&m); return 0; }
    float actor_luma = (float)(luma_sum / (double)body);

    size_t n = (size_t)w * (size_t)h;
    unsigned char *seen = (unsigned char *)calloc(n, 1);
    if (!seen) { frame_release(&m); return 0; }
    /* flood the outside of the body from the bbox border */
    int *stack = (int *)malloc(n * sizeof(int));
    if (!stack) { free(seen); frame_release(&m); return 0; }
    long sp = 0;
    for (int x = x0; x <= x1; ++x) {
        int a = y0 * w + x, b = y1 * w + x;
        if (m.zb[a] >= CLUT_FAR_Z && !seen[a]) { seen[a] = 1; stack[sp++] = a; }
        if (m.zb[b] >= CLUT_FAR_Z && !seen[b]) { seen[b] = 1; stack[sp++] = b; }
    }
    for (int y = y0; y <= y1; ++y) {
        int a = y * w + x0, b = y * w + x1;
        if (m.zb[a] >= CLUT_FAR_Z && !seen[a]) { seen[a] = 1; stack[sp++] = a; }
        if (m.zb[b] >= CLUT_FAR_Z && !seen[b]) { seen[b] = 1; stack[sp++] = b; }
    }
    while (sp > 0) {
        int i = stack[--sp];
        int x = i % w, y = i / w;
        const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; ++k) {
            int nx = x + dx[k], ny = y + dy[k];
            if (nx < x0 || nx > x1 || ny < y0 || ny > y1) continue;
            int j = ny * w + nx;
            if (seen[j] || m.zb[j] < CLUT_FAR_Z) continue;
            seen[j] = 1;
            stack[sp++] = j;
        }
    }
    /* BRIGHT THINGS TOUCHING THE OUTLINE FROM BEHIND. The crop of rail frame 1340 settles the geometry: the lit green aspect
       is not enclosed by the silhouette at all, it sits just above the character's hair with the purple wall behind, which is
       why every hole-based test returned zero while the frame plainly reads as a lamp balanced on his hat. So the test is
       adjacency plus brightness: a boundary pixel whose OUTSIDE neighbour is much brighter than the actor and near enough to
       be an object rather than sky. With the colour buffer fixed (the actor's luma reads 79-131 across ./toon's shots, not
       the constant 37 of the six earlier attempts) this can finally separate a lit lamp from a dusk wall. */
    long edge = 0, bright_edge = 0;
    float top_sl[CLUTTER_TOP_N] = { 0 }, top_dz[CLUTTER_TOP_N] = { 0 };
    int top_x[CLUTTER_TOP_N] = { 0 }, top_y[CLUTTER_TOP_N] = { 0 }, top_n = 0;
    {
        const int off[4][2] = { { -2, 0 }, { 2, 0 }, { 0, -2 }, { 0, 2 } };
        for (int y = 1; y < h - 1; ++y) for (int x = 1; x < w - 1; ++x) {
            int i = y * w + x;
            if (m.zb[i] >= CLUT_FAR_Z) continue;
            float cz = m.zb[i];
            for (int k = 0; k < 4; ++k) {
                int nx = x + off[k][0], ny = y + off[k][1];
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                int j = ny * w + nx;
                if (m.zb[j] < CLUT_FAR_Z) continue;                 /* neighbour is body: not an outline pixel */
                edge++;
                float sz = scene->zb[j];
                if (sz < cz - 0.3f || sz > cz + 5.0f) break;    /* in front (occlusion) or far sky */
                int b = j * CLUT_CH;
                float sl = clutter_luma(scene_rgb + b);
                if (sl > actor_luma + CLUTTER_BRIGHT_MARGIN) bright_edge++;
                /* the six brightest things standing behind the outline, kept so a number can be argued with a
                   pixel instead of a hedge. Contrast is what a viewer sees; the position names where to look. */
                if (top_n < CLUTTER_TOP_N || sl > top_sl[CLUTTER_TOP_N - 1]) {
                    int q = (top_n < CLUTTER_TOP_N) ? top_n++ : CLUTTER_TOP_N - 1;
                    while (q > 0 && top_sl[q - 1] < sl) {
                        top_sl[q] = top_sl[q - 1]; top_dz[q] = top_dz[q - 1];
                        top_x[q] = top_x[q - 1]; top_y[q] = top_y[q - 1];
                        --q;
                    }
                    top_sl[q] = sl; top_dz[q] = sz - cz; top_x[q] = nx; top_y[q] = ny;
                }
                break;
            }
        }
    }

    /* holes: inside the bbox, not body, not reachable from the border */
    long hole = 0, hot = 0;
    for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) {
        int i = y * w + x;
        if (m.zb[i] < CLUT_FAR_Z || seen[i]) continue;
        hole++;
        int b = i * CLUT_CH;
        float sl = clutter_luma(scene_rgb + b);
        if (sl > actor_luma + CLUTTER_BRIGHT_MARGIN) hot++;
    }
    free(stack);
    free(seen);
    frame_release(&m);
    if (getenv("WU_CLUTTER_DEBUG"))
        printf("clutter-dbg: body %ld, bbox %d..%d x %d..%d, holes %ld hot %ld, outline %ld bright %ld, actor luma %.0f\n",
               body, x0, x1, y0, y1, hole, hot, edge, bright_edge, (double)actor_luma);
    if (getenv("WU_CLUTTER_TOP"))
        for (int q = 0; q < top_n; ++q)
            printf("clutter-top: (%d,%d) scene luma %.0f vs actor %.0f (contrast %+.0f) depth %+.2f m\n",
                   top_x[q], top_y[q], (double)top_sl[q], (double)actor_luma,
                   (double)(top_sl[q] - actor_luma), (double)top_dz[q]);
    /* NO OUTLINE IS NOT NO CLUTTER, and it is not a zero either. The hole measure returns nothing on a body that
       touches the frame edge -- rail shot 14 is one -- and the old `if (hole == 0) return 0;` made the probe fall
       silent on exactly the frame it was written for: a lit signal aspect above the head read as clean because
       nothing was printed. The outline is the primary measure now and is reported whenever the mask drew a body. */
    if (body == 0 || edge == 0) return 0;
    if (frac) *frac = (float)bright_edge / (float)edge;
    return 1;
}

