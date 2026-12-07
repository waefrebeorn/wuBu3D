/* The rail furniture of the street set: the signal head and the locomotive.

   Split out of film_street.c at 690 lines -- ninety past the 600-line limit this tree holds itself to, and the part that
   grew was the props: the lamp went from one quad to a socket, a twelve-wedge lens and a hood when a flat red square was
   measured reading as a square, and the train grew a cantrail line, cab windows and a frame-gated headlamp. None of it
   shares state with the ground, the walkway or the actor's marks, so it moves whole.

   The three cross-file names are in film_sets_priv.h rather than repeated here. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "film_sets_priv.h"

/* Shared rail constants (values unchanged): the full-circle angle for the wedge/disc
   fans, and the headlamp frame margin (px past the edge the lamp still draws). */
#define RAIL_TAU          6.2831853f
#define RAIL_LAMP_MARGIN  120.0f

void film_street_disc_v(Frame *f, Cam *cam, const Tex *t, V3 c, float r, V3 n, const float *tint, int segs);

void film_street_rail_lamp(Frame *f, Cam *cam, const Tex *t, float x, float y, float z, float r, float g, float b)
{
    /* A LENS IS A ROUND THING WITH A HOOD OVER IT. A flat 0.26 m quad lit red reads as a red square painted on a
       black board -- which is what every frame of this set looked like. Three parts instead: a dark backing disc
       that gives the lens a socket, the lens itself as a 12-segment disc, and a hood quad that leans out over it
       so the housing has a face and not a silhouette. Lit lenses also get a dimmer ring at 1.2x radius, which is
       the flare the eye expects from a lamp and the flat quad could not give. */
    /* a signal lens is the brightest thing in its own frame: the dusk rig is almost dark, so an albedo of
       (1.00,0.16,0.12) still renders maroon. The tint is scaled past 1.0 so red saturates instead. */
    const float tint[3] = { r, g, b };
    float mx = r > g ? r : g;
    const float lit = mx > b ? mx : b;
    V3 n = v3(0, 0, 1);
    const int NW = 12;   /* lens wedges: 12 additions sum to the intended centre brightness */
    film_street_disc_v(f, cam, t, v3(x, y, z - 0.008f), 0.118f, n, (const float[3]){ 0.05f, 0.05f, 0.055f }, NW);
    if (lit > 0.55f) {
        /* A LIT LENS IS EMISSIVE, and emission accumulates per triangle, so the aperture is ONE quad -- a 12-segment
           fan stacked twelve additions on the centre pixel and blew out to white. The round silhouette comes from
           the shaded socket ring behind it, and the aperture is a 45-degree diamond so it does not read as a square
           pasted on a disc. */
        /* A CIRCLE, BUILT FROM WEDGES. A diamond reads as a rotated square pasted on a disc. The
           buffer adds emission per triangle, so the fan is safe as long as each wedge carries
           1/12 of the intensity: twelve wedges sum to the intended brightness at the centre and
           the silhouette is round. Verified on the encoded frame, not on the intent. */
        float rr = 0.088f;
        for (int i = 0; i < NW; ++i) {
            float a0 = RAIL_TAU * (float)i / (float)NW;
            float a1 = RAIL_TAU * (float)(i + 1) / (float)NW;
            V3 wq[4] = { v3(x, y, z + 0.002f),
                         v3(x + rr * cosf(a0), y + rr * sinf(a0), z + 0.002f),
                         v3(x + rr * cosf(a1), y + rr * sinf(a1), z + 0.002f),
                         v3(x, y, z + 0.002f) };
            float wt[3] = { tint[0] / (float)NW, tint[1] / (float)NW, tint[2] / (float)NW };
            if (!film_street_emit_off(__LINE__)) tex_quad_emit(f, cam, t, wq, n, wt, 0);
        }
        /* the filament hot spot stays a small quad: it is meant to read as a point of white */
        const float hot[3] = { r * 0.45f + 0.55f, g * 0.45f + 0.55f, b * 0.45f + 0.55f };
        float hd2 = 0.026f;
        const float hq_cx = x - 0.010f, hq_cy = y + 0.020f, hq_z = z + 0.006f; /* filament diamond */
        V3 hq[4] = { v3(hq_cx, hq_cy + hd2, hq_z), v3(hq_cx + hd2, hq_cy, hq_z),
                     v3(hq_cx, hq_cy - hd2, hq_z), v3(hq_cx - hd2, hq_cy, hq_z) };
        if (!film_street_emit_off(__LINE__)) tex_quad_emit(f, cam, t, hq, n, hot, 0);
    } else {
        film_street_disc_v(f, cam, t, v3(x, y, z + 0.002f), 0.090f, n, (const float[3]){ 0.09f, 0.09f, 0.10f }, NW);
    }
    {
        const float hd_y0 = y + 0.105f, hd_y1 = y + 0.150f, hd_z0 = z - 0.005f, hd_z1 = z + 0.085f;
        V3 hd[4] = { v3(x - 0.125f, hd_y0, hd_z0), v3(x + 0.125f, hd_y0, hd_z0),
                     v3(x + 0.135f, hd_y1, hd_z1), v3(x - 0.135f, hd_y1, hd_z1) };
        tex_quad(f, cam, t, hd, v3(0, -0.4f, 0.9f), (const float[3]){ 0.55f, 0.57f, 0.62f }, 1);
    }
}

/* the locomotive: boiler, cab, chimney, wheels, a lit headlamp */
float film_street_train_z = 0.0f;   /* depth offset: a background train belongs on the far road */

void film_street_rail_train(Frame *f, Cam *cam, const Tex *t, float cx, float dir)
{
    film_street_box_quads(f, cam, t, v3(cx, 1.10f, film_street_train_z), v3(4.60f, 0.95f, 1.30f), (const float[3]){ 0.66f, 0.62f, 0.56f }, 1);
    /* A LIT LOWER EDGE. From a platform the eye is level with a train's skirt, so the body's shaded side is all that shows
       and it reads as a black mass beside the actor -- measured 1,349 pixels below luma 25 in rows 908-984, unchanged with
       the actor hidden, i.e. it is the train, not his shadow. A pale cantrail line at the body's bottom edge gives the eye
       an edge to read and says "vehicle" instead of "wall". */
    film_street_box_quads(f, cam, t, v3(cx, 0.645f, film_street_train_z + 0.655f), v3(4.60f, 0.05f, 0.02f), (const float[3]){ 0.78f, 0.74f, 0.62f }, 1);
    film_street_box_quads(f, cam, t, v3(cx - 1.70f * dir, 2.05f, film_street_train_z), v3(1.40f, 1.30f, 1.40f), (const float[3]){ 0.62f, 0.40f, 0.28f }, 1);
    film_street_box_quads(f, cam, t, v3(cx + 2.05f * dir, 1.95f, film_street_train_z), v3(0.44f, 1.10f, 0.44f), (const float[3]){ 0.16f, 0.15f, 0.15f }, 1);
    /* CAB WINDOWS. Without them the cab is a brown slab, and at this camera it lands directly behind the
       actor's head -- the "unidentified dark mass" that four suppressed-geometry renders failed to name
       because the gate that would have caught it only covered the two-train branch. Two dim lit windows
       and a cream waist stripe make it read as a locomotive at a platform. */
    for (int w = 0; w < 3; ++w) {
        float wx = cx - 1.70f * dir + (-0.46f + 0.46f * (float)w) * dir;
        const float win_y0 = 1.74f, win_y1 = 2.00f, win_hw = 0.17f, win_z = film_street_train_z + 0.705f;
        V3 q[4] = { v3(wx - win_hw, win_y0, win_z), v3(wx + win_hw, win_y0, win_z),
                    v3(wx + win_hw, win_y1, win_z), v3(wx - win_hw, win_y1, win_z) };
        /* SHADED glass, not emissive: an emissive quad at any tint renders as a glaring panel, and a train
           window at night is dim warm glass, not a light source. */
        tex_quad(f, cam, t, q, v3(0, 0, 1), (const float[3]){ 0.44f, 0.40f, 0.30f }, 1);
    }
    const V3 body_c = v3(cx, 1.44f, film_street_train_z + 0.66f); /* stripe + lamp-projection centre */
    film_street_box_quads(f, cam, t, body_c, v3(4.55f, 0.07f, 0.03f), (const float[3]){ 0.92f, 0.86f, 0.70f }, 1);

    const float wheelc[3] = { 0.24f, 0.24f, 0.26f };
    for (int w = 0; w < 4; ++w) {
        float wx = cx + (-1.60f + 1.05f * (float)w) * dir;
        const float wheel_y = 0.44f, wheel_off = 0.62f; const V3 wheel_sz = v3(0.66f, 0.62f, 0.16f); /* wheel pair */
        film_street_box_quads(f, cam, t, v3(wx, wheel_y, film_street_train_z + wheel_off), wheel_sz, wheelc, 1);
        film_street_box_quads(f, cam, t, v3(wx, wheel_y, film_street_train_z - wheel_off), wheel_sz, wheelc, 1);
    }
    /* A HEADLAMP ONLY IF THE TRAIN IS THERE. Measured: with the body's stripe tinted green it writes 18 pixels at rows
       497-500, i.e. the train is effectively out of frame, while its 0.24 m emissive lamp still drew -- a bright yellow
       square floating at shoulder height with nothing around it. The lamp is a child of the body, so it is drawn only
       when the body's own centre projects inside the frame. */
    {
        float bx, by, bz;
        cam_project(cam, cam_view(cam, body_c), &bx, &by, &bz);
        if (bz > 0.2f && bx > -RAIL_LAMP_MARGIN && bx < (float)f->w + RAIL_LAMP_MARGIN && by > -RAIL_LAMP_MARGIN && by < (float)f->h + RAIL_LAMP_MARGIN) {
            /* ON THE NOSE, NOT INSIDE THE BODY. The body spans z film_street_train_z +- 0.65 (4.60 long, 1.30 deep) and the lamp
               sat at z = 0.10 -- inside the 0.66-tint body -- yet it printed as a bright square, because emission is
               added without a depth test. Measured: body tinted green gives 7,941 pixels at rows 484-648, so the train
               is squarely in frame and the lamp was painting through it. */
            const float hl_x = cx + 2.24f * dir, hl_hw = 0.12f, hl_y0 = 1.62f, hl_y1 = 1.86f, hl_z = film_street_train_z + 0.68f;
            V3 hl[4] = { v3(hl_x - hl_hw, hl_y0, hl_z), v3(hl_x + hl_hw, hl_y0, hl_z),
                         v3(hl_x + hl_hw, hl_y1, hl_z), v3(hl_x - hl_hw, hl_y1, hl_z) };
            if (!film_street_emit_off(__LINE__)) tex_quad_emit(f, cam, t, hl, v3(0, 0, 1), (const float[3]){ 1.0f, 0.92f, 0.62f }, 0);
        }
    }
}

/* The same disc, stood on edge: a sign face, a wheel, a clock. The fan is built in the XY plane so the
   normal is +-z; disc_quads builds in XZ, which is right for a cover on the ground and wrong for a plate
   on a post (that mistake shipped one frame of an octagonal mushroom cap). */
void film_street_disc_v(Frame *f, Cam *cam, const Tex *t, V3 c, float r, V3 n, const float *tint, int segs)
{
    /* THE DISC PASS HAD NO LOG. It draws every wheel, lamp and street contact disc through floor_tex, and a pale lavender
       patch with two dark discs at the teal man's shoe could not be found in either the box or the prop log because it is
       neither. Colours and centres now, same as the other two. */
    if (getenv("WU_DRAW_LOG"))
        fprintf(stderr, "dc c %7.2f %6.2f %7.2f  r %5.2f  col %.2f %.2f %.2f\n",
                c.x, c.y, c.z, r, tint[0], tint[1], tint[2]);
    for (int i = 0; i < segs; ++i) {
        float a0 = RAIL_TAU * (float)i / (float)segs;
        float a1 = RAIL_TAU * (float)(i + 1) / (float)segs;
        V3 q[4];
        q[0] = c;
        q[1] = v3(c.x + cosf(a0) * r, c.y + sinf(a0) * r, c.z);
        q[2] = v3(c.x + cosf(a1) * r, c.y + sinf(a1) * r, c.z);
        q[3] = q[2];
        tex_quad(f, cam, t, q, n, tint, 1);
    }
}
