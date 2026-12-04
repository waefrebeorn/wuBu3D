/* film_street.c — WU_SET_RAIL, WU_SET_CITY and WU_SET_WORKSHOP: the lane the repo did not have.

   Imported from the box's film lane and split out of film_sets.c, which had reached 914 lines against a
   600-line size gate (WORKQUEUE item 19). The split is a MOVE, not a rewrite: every branch body is the same
   text that ran before, in the same order, which is why street_gate compares rendered frames byte for byte
   against the unsplit build instead of trusting the diff.

   Shared, and therefore here: `film_street_box_quads` (six textured quads, the primitive every prop is made
   of), the two street-sign tiles, the per-shot rail switches (lamp state, train position) and the car mesh
   allocation. Not shared, and therefore still in film_sets.c: the ground strips, the room shell, the woodland,
   the sign board and the boxes. film_sets.c owns the ground and calls this lane once per shot, after it.

   Three splits, each one a size gate that came back:
     * item 19 moved the lane out of film_sets.c;
     * item 22 moved the bus and the crossing to film_street_props.c at 610 lines;
     * item 23 moved the city branch to film_street_city.c at 637. That branch was the largest thing left in
       this file (200 lines of towers, road, pavement, stand, sign, hydrant, covers, crowd, car and cast
       shadow), and it is a set of its own — a shot either draws the city or does not. The per-shot switches
       the branch reads (stand, cover, sign shape, hydrant colours, centre line, crossing, bus, car position)
       moved with it, because they are only meaningful to that branch; the rail switches stayed, because the
       rail branch still reads them. This file now keeps the two shared primitives, the lane's init/free, the
       rail branch and the three-way dispatch.

   Nothing here learns about FilmShot beyond `set`: the switches are globals a host sets before
   film_build_set, because a railway's lamp is a property of a shot but not of every shot.
*/

#include "film_sets_priv.h"

#include "../src/wu_math.h"
#include "../src/wu_tex.h"
#include "../src/wu_text.h"
#include "../src/wu_mesh.h"
#include "../src/wu_shadow.h"
#include "../src/wu_render.h"    /* draw_mesh_deferred */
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
    float su = s.x * 0.55f, sv = s.y * 0.55f;
    tex_quad_uv(f, cam, t, front, v3(0, 0, 1), tint, two_sided, 0, 0, su, sv);
    tex_quad_uv(f, cam, t, back,  v3(0, 0, -1), tint, two_sided, 0, 0, su, sv);
    tex_quad_uv(f, cam, t, left,  v3(-1, 0, 0), tint, two_sided, 0, 0, sv, sv);
    tex_quad_uv(f, cam, t, right, v3(1, 0, 0), tint, two_sided, 0, 0, sv, sv);
    tex_quad_uv(f, cam, t, top,   v3(0, 1, 0), tint, two_sided, 0, 0, su, s.z * 0.55f);
}

static void build_street_sign(uint8_t *px, int flip)
{
    /* The reference's street sign is the film's title card as much as its location, so it is a legible plate and not a
       coloured bar. Green board, white type, both at full value: a sign is a surface with its own light. */
    for (int p = 0; p < 512 * 128; ++p) { px[p * 3] = 26; px[p * 3 + 1] = 96; px[p * 3 + 2] = 58; }
    const uint8_t white[3] = { 244, 246, 240 }, edge[3] = { 10, 40, 22 };
    /* 76 px on a 128 px tile: at 40 px on 64 the outline alone ran past the end of the buffer, which ASAN caught as a
       heap overflow on the first frame of the first street shot. A texture tile is a buffer like any other. */
    text_face_to_buffer(px, 512, 128, "MAIN ST", 0.16f, 76.0f, white, edge, 2);
    /* tex_quad_uv samples u left-to-right from the RIGHT edge, so every plate was shipping mirrored ("TS NIAM").
       Flipping the tile once, here, fixes every surface that uses it instead of flipping each quad in the set. */
    /* Two surfaces sample this tile with opposite axes — the stand card reads correctly with u mirrored, the street
       plate with v mirrored — so build both variants instead of arguing with the sampler. */
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 256; ++x) {
            uint8_t *a;
            uint8_t *b;
            if (flip == 1)      { a = px + ((size_t)y * 512 + x) * 3;       b = px + ((size_t)y * 512 + (511 - x)) * 3; }
            else if (flip == 2) { a = px + ((size_t)y * 512 + x) * 3;       b = px + ((size_t)(127 - y) * 512 + (511 - x)) * 3; }
            else                { a = px + ((size_t)y * 512 + x) * 3;       b = px + ((size_t)(127 - y) * 512 + x) * 3; }
            for (int k = 0; k < 3; ++k) { uint8_t t = a[k]; a[k] = b[k]; b[k] = t; }
        }
}


void film_street_init(FilmSets *s)
{
    build_street_sign(s->st_px, 1);
    build_street_sign(s->st_px2, 2);
    s->st_tex.px = s->st_px;  s->st_tex.w = 512;  s->st_tex.h = 128;
    s->st_tex2.px = s->st_px2; s->st_tex2.w = 512; s->st_tex2.h = 128;

    /* One car, reused by every street shot. Its own mesh so the street can be busy without a second animation system:
       the set draws it at a position derived from the shot clock, which is the same clock the rest of the cut uses. */
    mesh_init(&s->car);
    /* THE CAR WAS A RED SLAB ON THE GROUND. Body, cabin and a dark box that was supposed to be a windscreen, sitting
       with its underside at y = 0: at close range in shot 22 it read as a red wedge lying on the road, which is what
       "the chest shirt is transparent or bad z face" was sitting next to. No wheels of any kind. Now: body lifted to
       clear four wheels, a glazing band that reads as windows from the side, and a headlight and tail light. Wheels are
       rounded boxes rather than cylinders because the mesh kit has no X-axis cylinder and a lathe is Y-axis; at film
       scale the rounded square reads as a tyre, and it is the difference between a car and a slab. */
    /* MEASURED, NOT DRAWN BY EYE. The old car was 1.84 x 1.08 x 4.10 with the cabin sitting on the body like a second box and
       one huge glazing slab for windows, so at close range the side read as a red rectangle with a dark square in it. These are
       the numbers of a small hatchback next to a 1.9 m character: 1.72 wide, 4.00 long, 1.30 to the roof, a 0.50 tall glass
       band, wheels of 0.62 diameter sitting on the axle line at 0.31, 1.05 of bonnet ahead of the screen and 0.75 of boot
       behind it. Every part is a separate solid so a missing one shows up as a missing part and not as a different shape. */
    mk_rbox(&s->car, v3(0.00f, 0.56f, 0.00f), v3(0.86f, 0.25f, 2.00f), 0.12f, 6, 168, 40, 36);   /* body, sits on the axles */
    mk_rbox(&s->car, v3(0.00f, 1.05f, -0.15f), v3(0.79f, 0.25f, 1.10f), 0.10f, 6, 168, 40, 36);  /* cabin, set back */
    mk_box(&s->car, v3(0.795f, 1.06f, -0.15f), v3(0.010f, 0.16f, 0.92f), 38, 44, 56);            /* side glass, near */
    mk_box(&s->car, v3(-0.795f, 1.06f, -0.15f), v3(0.010f, 0.16f, 0.92f), 38, 44, 56);           /* side glass, far */
    mk_box(&s->car, v3(0.00f, 1.06f, 0.951f), v3(0.68f, 0.15f, 0.010f), 38, 44, 56);             /* windscreen */
    mk_box(&s->car, v3(0.00f, 1.06f, -1.251f), v3(0.62f, 0.14f, 0.010f), 38, 44, 56);            /* backlight */
    mk_box(&s->car, v3(0.00f, 0.46f, 2.010f), v3(0.86f, 0.10f, 0.05f), 44, 46, 52);              /* front bumper */
    mk_box(&s->car, v3(0.00f, 0.46f, -2.010f), v3(0.86f, 0.10f, 0.05f), 44, 46, 52);             /* rear bumper */
    mk_box(&s->car, v3(0.62f, 0.62f, 2.020f), v3(0.16f, 0.07f, 0.02f), 250, 236, 190);           /* headlight, near */
    mk_box(&s->car, v3(-0.62f, 0.62f, 2.020f), v3(0.16f, 0.07f, 0.02f), 250, 236, 190);          /* headlight, far */
    mk_box(&s->car, v3(0.62f, 0.66f, -2.020f), v3(0.13f, 0.08f, 0.02f), 170, 30, 28);            /* tail light, near */
    mk_box(&s->car, v3(-0.62f, 0.66f, -2.020f), v3(0.13f, 0.08f, 0.02f), 170, 30, 28);           /* tail light, far */
    for (int wx = -1; wx <= 1; wx += 2)
        for (int wz = -1; wz <= 1; wz += 2) {
            mk_rbox(&s->car, v3((float)wx * 0.80f, 0.31f, (float)wz * 1.30f),
                    v3(0.10f, 0.31f, 0.31f), 0.10f, 8, 26, 26, 30);      /* tyre, 0.62 across, on the axles */
            mk_rbox(&s->car, v3((float)wx * 0.93f, 0.31f, (float)wz * 1.30f),
                    v3(0.03f, 0.13f, 0.13f), 0.05f, 8, 196, 198, 204);   /* 0.93, not 0.87: the hub's outer face was exactly
                                                                              coplanar with the tyre's at 0.90 and the two fought. */   /* hub, and it catches the key */
            mk_box(&s->car, v3((float)wx * 0.795f, 0.36f, (float)wz * 1.30f),
                   v3(0.012f, 0.30f, 0.36f), 96, 22, 22);                /* arch shadow, so the tyre reads against the body */    }
}

void film_street_free(FilmSets *s)
{
    mesh_free(&s->car);
}

/* ---- WU_SET_RAIL state: per-shot, not per-record -------------------------------------------------- */
static int g_rail_lamp = 0;
static int g_rail_train_x10 = 0;
static int g_rail_two = 0;

void film_set_lamp(int state)          { g_rail_lamp = state; }
void film_set_train(int x10, int two)  { g_rail_train_x10 = x10; g_rail_two = two;
    if (getenv("WU_DRAW_LOG")) fprintf(stderr, "rail: train_x10 %d two %d\n", x10, two); }
static int g_wet = 0;
void film_set_wet(int wet) { g_wet = wet; }   /* rain makes the ground a mirror, not just a surface */

/* WU_NO_EMIT=1 skips every emissive draw in this file. Counting warm-yellow pixels with and without it says which of the
   six emitters is the loose square on screen -- a bisect over the draw list instead of another guess. */
static int emit_off(int line)
{
    const char *e = getenv("WU_NO_EMIT");
    if (!e || !e[0]) return 0;
    return atoi(e) == line;
}

static void disc_emit(Frame *f, Cam *cam, const Tex *t, V3 c, float r, V3 n, const float *tint, int segs)
{
    for (int i = 0; i < segs; ++i) {
        float a0 = 6.28318531f * (float)i / (float)segs;
        float a1 = 6.28318531f * (float)(i + 1) / (float)segs;
        V3 q[4];
        q[0] = c;
        q[1] = v3(c.x + cosf(a0) * r, c.y + sinf(a0) * r, c.z);
        q[2] = v3(c.x + cosf(a1) * r, c.y + sinf(a1) * r, c.z);
        q[3] = q[2];
        if (!emit_off(__LINE__)) tex_quad_emit(f, cam, t, q, n, tint, 0);
    }
}

void film_street_disc_v(Frame *f, Cam *cam, const Tex *t, V3 c, float r, V3 n, const float *tint, int segs);

static void rail_lamp(Frame *f, Cam *cam, const Tex *t, float x, float y, float z, float r, float g, float b)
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
    film_street_disc_v(f, cam, t, v3(x, y, z - 0.008f), 0.118f, n, (const float[3]){ 0.05f, 0.05f, 0.055f }, 12);
    if (lit > 0.55f) {
        /* A LIT LENS IS EMISSIVE, and emission accumulates per triangle, so the aperture is ONE quad -- a 12-segment
           fan stacked twelve additions on the centre pixel and blew out to white. The round silhouette comes from
           the shaded socket ring behind it, and the aperture is a 45-degree diamond so it does not read as a square
           pasted on a disc. */
        /* A CIRCLE, BUILT FROM WEDGES. A diamond reads as a rotated square pasted on a disc. The
           buffer adds emission per triangle, so the fan is safe as long as each wedge carries
           1/12 of the intensity: twelve wedges sum to the intended brightness at the centre and
           the silhouette is round. Verified on the encoded frame, not on the intent. */
        const int NW = 12;
        float rr = 0.088f;
        for (int i = 0; i < NW; ++i) {
            float a0 = 6.2831853f * (float)i / (float)NW;
            float a1 = 6.2831853f * (float)(i + 1) / (float)NW;
            V3 wq[4] = { v3(x, y, z + 0.002f),
                         v3(x + rr * cosf(a0), y + rr * sinf(a0), z + 0.002f),
                         v3(x + rr * cosf(a1), y + rr * sinf(a1), z + 0.002f),
                         v3(x, y, z + 0.002f) };
            float wt[3] = { tint[0] / (float)NW, tint[1] / (float)NW, tint[2] / (float)NW };
            if (!emit_off(__LINE__)) tex_quad_emit(f, cam, t, wq, n, wt, 0);
        }
        /* the filament hot spot stays a small quad: it is meant to read as a point of white */
        const float hot[3] = { r * 0.45f + 0.55f, g * 0.45f + 0.55f, b * 0.45f + 0.55f };
        float hd2 = 0.026f;
        V3 hq[4] = { v3(x - 0.010f, y + 0.020f + hd2, z + 0.006f), v3(x - 0.010f + hd2, y + 0.020f, z + 0.006f),
                     v3(x - 0.010f, y + 0.020f - hd2, z + 0.006f), v3(x - 0.010f - hd2, y + 0.020f, z + 0.006f) };
        if (!emit_off(__LINE__)) tex_quad_emit(f, cam, t, hq, n, hot, 0);
    } else {
        film_street_disc_v(f, cam, t, v3(x, y, z + 0.002f), 0.090f, n, (const float[3]){ 0.09f, 0.09f, 0.10f }, 12);
    }
    {
        V3 hd[4] = { v3(x - 0.125f, y + 0.105f, z - 0.005f), v3(x + 0.125f, y + 0.105f, z - 0.005f),
                     v3(x + 0.135f, y + 0.150f, z + 0.085f), v3(x - 0.135f, y + 0.150f, z + 0.085f) };
        tex_quad(f, cam, t, hd, v3(0, -0.4f, 0.9f), (const float[3]){ 0.55f, 0.57f, 0.62f }, 1);
    }
}

/* the locomotive: boiler, cab, chimney, wheels, a lit headlamp */
static float g_train_z = 0.0f;   /* depth offset: a background train belongs on the far road */

static void rail_train(Frame *f, Cam *cam, const Tex *t, float cx, float dir)
{
    film_street_box_quads(f, cam, t, v3(cx, 1.10f, g_train_z), v3(4.60f, 0.95f, 1.30f), (const float[3]){ 0.66f, 0.62f, 0.56f }, 1);
    /* A LIT LOWER EDGE. From a platform the eye is level with a train's skirt, so the body's shaded side is all that shows
       and it reads as a black mass beside the actor -- measured 1,349 pixels below luma 25 in rows 908-984, unchanged with
       the actor hidden, i.e. it is the train, not his shadow. A pale cantrail line at the body's bottom edge gives the eye
       an edge to read and says "vehicle" instead of "wall". */
    film_street_box_quads(f, cam, t, v3(cx, 0.645f, g_train_z + 0.655f), v3(4.60f, 0.05f, 0.02f), (const float[3]){ 0.78f, 0.74f, 0.62f }, 1);
    film_street_box_quads(f, cam, t, v3(cx - 1.70f * dir, 2.05f, g_train_z), v3(1.40f, 1.30f, 1.40f), (const float[3]){ 0.62f, 0.40f, 0.28f }, 1);
    film_street_box_quads(f, cam, t, v3(cx + 2.05f * dir, 1.95f, g_train_z), v3(0.44f, 1.10f, 0.44f), (const float[3]){ 0.16f, 0.15f, 0.15f }, 1);
    /* CAB WINDOWS. Without them the cab is a brown slab, and at this camera it lands directly behind the
       actor's head -- the "unidentified dark mass" that four suppressed-geometry renders failed to name
       because the gate that would have caught it only covered the two-train branch. Two dim lit windows
       and a cream waist stripe make it read as a locomotive at a platform. */
    for (int w = 0; w < 3; ++w) {
        float wx = cx - 1.70f * dir + (-0.46f + 0.46f * (float)w) * dir;
        V3 q[4] = { v3(wx - 0.17f, 1.74f, g_train_z + 0.705f), v3(wx + 0.17f, 1.74f, g_train_z + 0.705f),
                    v3(wx + 0.17f, 2.00f, g_train_z + 0.705f), v3(wx - 0.17f, 2.00f, g_train_z + 0.705f) };
        /* SHADED glass, not emissive: an emissive quad at any tint renders as a glaring panel, and a train
           window at night is dim warm glass, not a light source. */
        tex_quad(f, cam, t, q, v3(0, 0, 1), (const float[3]){ 0.44f, 0.40f, 0.30f }, 1);
    }
    film_street_box_quads(f, cam, t, v3(cx, 1.44f, g_train_z + 0.66f), v3(4.55f, 0.07f, 0.03f), (const float[3]){ 0.92f, 0.86f, 0.70f }, 1);

    for (int w = 0; w < 4; ++w) {
        float wx = cx + (-1.60f + 1.05f * (float)w) * dir;
        film_street_box_quads(f, cam, t, v3(wx, 0.44f, g_train_z + 0.62f), v3(0.66f, 0.62f, 0.16f), (const float[3]){ 0.24f, 0.24f, 0.26f }, 1);
        film_street_box_quads(f, cam, t, v3(wx, 0.44f, g_train_z - 0.62f), v3(0.66f, 0.62f, 0.16f), (const float[3]){ 0.24f, 0.24f, 0.26f }, 1);
    }
    /* A HEADLAMP ONLY IF THE TRAIN IS THERE. Measured: with the body's stripe tinted green it writes 18 pixels at rows
       497-500, i.e. the train is effectively out of frame, while its 0.24 m emissive lamp still drew -- a bright yellow
       square floating at shoulder height with nothing around it. The lamp is a child of the body, so it is drawn only
       when the body's own centre projects inside the frame. */
    {
        float bx, by, bz;
        cam_project(cam, cam_view(cam, v3(cx, 1.44f, g_train_z + 0.66f)), &bx, &by, &bz);
        if (bz > 0.2f && bx > -120.0f && bx < (float)f->w + 120.0f && by > -120.0f && by < (float)f->h + 120.0f) {
            /* ON THE NOSE, NOT INSIDE THE BODY. The body spans z g_train_z +- 0.65 (4.60 long, 1.30 deep) and the lamp
               sat at z = 0.10 -- inside the 0.66-tint body -- yet it printed as a bright square, because emission is
               added without a depth test. Measured: body tinted green gives 7,941 pixels at rows 484-648, so the train
               is squarely in frame and the lamp was painting through it. */
            V3 hl[4] = { v3(cx + 2.24f * dir - 0.12f, 1.62f, g_train_z + 0.68f), v3(cx + 2.24f * dir + 0.12f, 1.62f, g_train_z + 0.68f),
                         v3(cx + 2.24f * dir + 0.12f, 1.86f, g_train_z + 0.68f), v3(cx + 2.24f * dir - 0.12f, 1.86f, g_train_z + 0.68f) };
            if (!emit_off(__LINE__)) tex_quad_emit(f, cam, t, hl, v3(0, 0, 1), (const float[3]){ 1.0f, 0.92f, 0.62f }, 0);
        }
    }
}

/* The same disc, stood on edge: a sign face, a wheel, a clock. The fan is built in the XY plane so the
   normal is +-z; disc_quads builds in XZ, which is right for a cover on the ground and wrong for a plate
   on a post (that mistake shipped one frame of an octagonal mushroom cap). */
void film_street_disc_v(Frame *f, Cam *cam, const Tex *t, V3 c, float r, V3 n, const float *tint, int segs)
{
    for (int i = 0; i < segs; ++i) {
        float a0 = 6.28318531f * (float)i / (float)segs;
        float a1 = 6.28318531f * (float)(i + 1) / (float)segs;
        V3 q[4];
        q[0] = c;
        q[1] = v3(c.x + cosf(a0) * r, c.y + sinf(a0) * r, c.z);
        q[2] = v3(c.x + cosf(a1) * r, c.y + sinf(a1) * r, c.z);
        q[3] = q[2];
        tex_quad(f, cam, t, q, n, tint, 1);
    }
}

void film_street_draw(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                      float local, float dur, const Mesh *extra, V3 extra_pos)
{
    (void)dur;
    /* WU_HIDE_ALL: bisect first, guess later. Four sequential guesses at the dark mass behind the
       actor failed; with the whole rail set suppressed in one render we learn whether the mass is this
       file's geometry at all before spending another render on a candidate. */
    if (getenv("WU_HIDE_ALL") && shot->set == WU_SET_RAIL) return;

    if (shot->set == WU_SET_RAIL) {
        /* ---- a railway at dusk ------------------------------------------------------------------
           Three lenses is the whole film: the 1830s rule was red for STOP and WHITE for GO, the 1914
           incident was a red lens falling out of its holder and leaving the white lamp showing, and
           Potts's 1920 head added amber between them. A set that can only draw one signal cannot show
           that change, so the lamp state is per-shot (film_set_lamp) and the train is per-shot too. */
        const float ballast[3] = { 0.30f, 0.31f, 0.34f };   /* darker than the ground: the bed has to be a shape, not a wash */
        const float sleeper[3] = { 0.17f, 0.13f, 0.10f };
        const float steel[3]   = { 0.82f, 0.84f, 0.88f };   /* polished rail head: at 0.52 the rails sank into the ballast and the set read as a dark room */
        const float mastc[3]   = { 0.17f, 0.17f, 0.18f };
        const float headc[3]   = { 0.09f, 0.09f, 0.10f };

        /* 1 cm above the generic strips for the same reason as the city road: at y=0 the strips are drawn first
           and win the depth test, so the ballast never appeared and the rail ground rendered as their white tile. */
        /* A FLOOR THE SIZE OF THE SET IS DROPPED, NOT CLIPPED. tex_tri returns the moment any vertex is behind the near
           plane, and it says so: "no near clipping: a card, not a wall". A 32x9 m bed whose corners straddle the camera
           on every shot standing on it therefore rasterises to nothing. Measured three ways: tinted pure green it gave
           0 green-dominant pixels in a whole 720x1280 frame; raised to eye height, still 0; and a 6.7x change to its UV
           repeat changed 0 bytes. Tiling it fixes that without touching the rasteriser -- each 4 x 2.25 m tile behind the
           lens is dropped on its own and the ones in front still draw. */
        /* A BALLAST TEXTURE OF ITS OWN. The set's floor tile is 16x16 and shared with every interior, so the bed was
           carrying a room floor stretched over 32 m -- smooth, and no repeat value can add detail a 16-texel source does
           not contain. 64x64 of deterministic stone grain costs 12 KB and gives the ground something to show. */
        static uint8_t bp[64 * 64 * 3];
        static int bp_built = 0;
        if (!bp_built) {
            for (int by = 0; by < 64; ++by)
                for (int bx2 = 0; bx2 < 64; ++bx2) {
                    int i2 = (by * 64 + bx2);
                    /* CONTRAST HAS TO SURVIVE THE TONEMAP. The researched failure is well known: an ACES-style curve
                       washes low-contrast patterns out, which is why +-16/255 of grain (6%) vanished on screen while the
                       same source measured fine off-screen. Real ballast is a mix of pale and dark stone, not a 6%
                       ripple, so the grain is +-64 here. */
                    /* CHUNKY STONES, NOT FILM GRAIN. A 64x64 tile tiled 14 times across a 4 m slab is sub-pixel detail at
                       any shooting distance, and this renderer has no mip pyramid, so the first attempt came back as a
                       herringbone moire -- the texture was being read, just aliasing. Stones are drawn in 8x8 blocks of
                       the tile, which at a 1 m repeat puts a stone near 12 cm: big, but it reads, and the repeat is set
                       for the shot rather than for the material spec until the sampler gets mipmapping. */
                    /* A hash of the STONE's own coordinates. The first attempt hashed a linear block index, and the
                       high bits of that product alternate with x -- which rendered as a checkerboard, i.e. a pattern
                       claiming to be stones. Mixing x and y into the hash separately, then an xor-shift, decorrelates
                       neighbours; the sub-texel jitter keeps each stone from being one flat value. */
                    /* A REAL avalanche, and smaller stones. The previous mix hadhed a linear block index and the top bits
                       came out periodic -- the render was a checkerboard, and replacing the texture with one flat grey
                       made it vanish, proving the pattern was the hash and not the shadow map, the tiles or the PCF.
                       4-texel stones over a 1 m repeat read as aggregate; a two-multiply avalanche plus an xor-shift
                       decorrelates every neighbour, and the per-texel jitter stops each stone being one value. */
                    /* FOUR BLOCKS ACROSS THE WHOLE TILE IS A CHECKERBOARD. With a 16-texel stone the 64x64 source holds
                       only 4x4 distinct stones, so the ground could show at most sixteen tones and neighbours alternated --
                       which is exactly what the render showed: ~0.5 m squares in a chess pattern, on a railway platform.
                       4-texel stones give 16x16 = 256 tones, so the same simple hash can no longer be periodic. */
                    uint32_t hx = (uint32_t)(bx2 >> 2), hy = (uint32_t)(by >> 2);
                    uint32_t h = hx * 0x27d4eb2du ^ hy * 0x165667b1u;
                    h ^= h >> 15;
                    h *= 0x2545f491u;
                    h ^= h >> 13;
                    /* LOW FREQUENCY ON PURPOSE. Fine grain cannot be rendered without mipmapping: at a grazing angle the
                       texel footprint exceeds a pixel and the pattern turns into a moire checkerboard -- measured three
                       times, and flat-grey in the same slot removed it entirely, so it was the sampling, not the shadow
                       map or the tiles. Until the sampler gets a mip pyramid, the ground carries large soft blotches
                       instead of stones: nothing above the pixel scale, nothing to alias. */
                    int v = (int)(h & 31u) - 16;
                    bp[i2 * 3 + 0] = (uint8_t)(104 + v);
                    bp[i2 * 3 + 1] = (uint8_t)(108 + v);
                    bp[i2 * 3 + 2] = (uint8_t)(118 + v);
                }
            bp_built = 1;
        }
        Tex btex; btex.px = bp; btex.w = 64; btex.h = 64;
        int bedw = 0;
        for (int bz = 0; bz < 4; ++bz)
            for (int bx = 0; bx < 8; ++bx) {
                float x0 = -16.0f + (float)bx * 4.0f, z0 = 3.0f - (float)bz * 2.25f;
                /* AT THE WALKING PLANE, NOT UNDER IT. Bisected the bed's height against an emissive green tint:
                   y 0.01 -> 0 green pixels, y 0.30 -> 24,943, y 0.60 -> 11,758, y 1.00 -> 3,373. So a surface covers the
                   ground somewhere between 1 cm and 30 cm, and the ballast has been buried under it in every frame of
                   every film. The actor stands at 0.226 (film_street's own stand_y), so the bed belongs at 0.226:
                   measured, the ground under him goes from a flat 43 mean to 69.2 mean (std 4.86) and the void under his
                   feet closes. */
                V3 tile[4] = { v3(x0, 0.226f, z0), v3(x0 + 4.0f, 0.226f, z0),
                               v3(x0 + 4.0f, 0.226f, z0 - 2.25f), v3(x0, 0.226f, z0 - 2.25f) };
                if (getenv("WU_BED_DEBUG") && bz == 0) {
                    float z0v = cam_view(cam, tile[0]).z, z1v = cam_view(cam, tile[1]).z;
                    float z2v = cam_view(cam, tile[2]).z, z3v = cam_view(cam, tile[3]).z;
                    float sx0, sy0, sz0, sx2, sy2, sz2;
                    cam_project(cam, cam_view(cam, tile[0]), &sx0, &sy0, &sz0);
                    cam_project(cam, cam_view(cam, tile[2]), &sx2, &sy2, &sz2);
                    fprintf(stderr, "tile x%+.0f z%+.2f viewz %.2f %.2f %.2f %.2f screen (%.0f,%.0f)-(%.0f,%.0f)\n",
                            x0, z0, z0v, z1v, z2v, z3v, sx0, sy0, sx2, sy2);
                }
                bedw += tex_quad_uv(f, cam, &btex, tile, v3(0, 1, 0), ballast, 1,
                                    (float)bx * 2.2f, (float)bz * 1.2f, 2.2f, 1.2f);
            }
        if (getenv("WU_BED_DEBUG")) fprintf(stderr, "bed tiles drawn %d of 32  tex %dx%d\n", bedw,
                                            s->floor_tex.w, s->floor_tex.h);
        for (int i = 0; i < 26; ++i) {
            float x = -9.0f + 0.72f * (float)i;
            film_street_box_quads(f, cam, &s->floor_tex, v3(x, 0.07f, -0.30f), v3(0.20f, 0.14f, 2.10f), sleeper, 1);
        }
        film_street_box_quads(f, cam, &s->floor_tex, v3(0.0f, 0.21f, 0.72f), v3(20.0f, 0.14f, 0.14f), steel, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(0.0f, 0.21f, -0.72f), v3(20.0f, 0.14f, 0.14f), steel, 1);

        film_street_box_quads(f, cam, &s->floor_tex, v3(3.40f, 1.55f, -1.85f), v3(0.13f, 3.10f, 0.13f), mastc, 1);
        film_street_box_quads(f, cam, &s->wall_tex, v3(3.40f, 2.75f, -1.80f), v3(0.62f, 1.45f, 0.24f), headc, 1);
        {
            /* the face plate: 2 cm proud and a step lighter than the sides, so the head reads as a box with a front
               instead of a silhouette. Both alternatives were worse -- a flush dark front kept it a slab, and a
               bright plate fought the lens for attention. */
            V3 q[4] = { v3(3.14f, 2.09f, -1.672f), v3(3.66f, 2.09f, -1.672f),
                        v3(3.66f, 3.41f, -1.672f), v3(3.14f, 3.41f, -1.672f) };
            tex_quad(f, cam, &s->road_tex, q, v3(0, 0, 1), (const float[3]){ 1.05f, 1.08f, 1.16f }, 1);
            V3 rim[4] = { v3(3.12f, 3.43f, -1.660f), v3(3.68f, 3.43f, -1.660f),
                          v3(3.68f, 3.47f, -1.660f), v3(3.12f, 3.47f, -1.660f) };
            tex_quad(f, cam, &s->road_tex, rim, v3(0, 0, 1), (const float[3]){ 1.45f, 1.50f, 1.60f }, 1);
        }
        {
            if (getenv("WU_HIDE_A_SIG")) return;
            /* ONE ASPECT AT A TIME. The previous block lit two or three lenses together depending on the shot -- a signal
               showing red AND yellow AND green is the single most obvious impossible object in the rail clip, and it was
               visible in every frame of it. A colour-light head displays exactly one aspect; the lenses that are not
               displaying are dark glass. Verified by eye on nine frames, not by a metric. */
            /* -1.66, and both alternatives are recorded because both were worse: at +5.20 the mast moved behind his head
               as a green box, and at -4.20 the backing board grew into a black slab beside it. The crowding is the least
               bad of the three and the only one that reads as a real signal. */
            float zz = -1.66f;
            const float *d = (const float[3]){ 0.09f, 0.09f, 0.10f };      /* unlit lens */
            const float *red   = (const float[3]){ 1.00f, 0.16f, 0.12f };
            const float *amber = (const float[3]){ 1.00f, 0.72f, 0.14f };
            const float *grn   = (const float[3]){ 0.22f, 1.00f, 0.34f };
            const float *white = (const float[3]){ 1.00f, 0.98f, 0.92f };
            const float *top = d, *mid = d, *bot = d;
            if (g_rail_lamp == 3)      { top = white; }                   /* the incident: red lens gone, lamp behind showing */
            else if (g_rail_lamp == 2) { mid = amber; }
            else if (g_rail_lamp == 1) { bot = grn; }
            else                       { top = red; }
            if (!getenv("WU_HIDE_A_LAMPS")) {
            rail_lamp(f, cam, &s->road_tex, 3.40f, 3.22f, zz, top[0], top[1], top[2]);
            rail_lamp(f, cam, &s->road_tex, 3.40f, 2.75f, zz, mid[0], mid[1], mid[2]);
            rail_lamp(f, cam, &s->road_tex, 3.40f, 2.28f, zz, bot[0], bot[1], bot[2]);
            }
        }

        /* ---- PLATFORM FURNITURE ---------------------------------------------------------------
           The reference shorts never leave ground empty: every frame has objects at human scale
           beside the character -- a torch, a banner, a boat, a wet ladder. This set had a signal
           and a shelter and 20 m of nothing, which is why the walks read as a figure moving
           through a void. Everything here is a box or a quad, so it costs almost nothing. */
        {
            const float wood[3]  = { 0.54f, 0.41f, 0.28f };
            const float iron[3]  = { 0.26f, 0.27f, 0.29f };
            const float boards[3] = { 0.50f, 0.44f, 0.34f };
            /* bench, facing the track */
            film_street_box_quads(f, cam, &s->wall_tex, v3(-4.10f, 0.22f, 1.92f), v3(0.07f, 0.44f, 0.30f), iron, 1);
            film_street_box_quads(f, cam, &s->wall_tex, v3(-1.86f, 0.22f, 1.92f), v3(0.07f, 0.44f, 0.30f), iron, 1);
            /* bench, facing the track. A solid backrest panel read as a heavy dark slab beside the
               figure in every wide; three slats and two arms give it a silhouette that says "bench"
               at thumbnail size, which is the size that matters. */
            film_street_box_quads(f, cam, &s->wall_tex, v3(-3.60f, 0.45f, 1.92f), v3(1.10f, 0.06f, 0.34f), wood, 1);
            for (int bi = 0; bi < 3; ++bi)
                film_street_box_quads(f, cam, &s->wall_tex,
                    v3(-3.60f, 0.62f + 0.17f * (float)bi, 1.75f), v3(1.10f, 0.11f, 0.05f), wood, 1);
            film_street_box_quads(f, cam, &s->wall_tex, v3(-4.10f, 0.74f, 1.92f), v3(0.05f, 0.05f, 0.30f), iron, 1);
            film_street_box_quads(f, cam, &s->wall_tex, v3(-3.10f, 0.74f, 1.92f), v3(0.05f, 0.05f, 0.30f), iron, 1);
            /* timetable board on two posts, angled toward the platform */
            if (!getenv("WU_HIDE_BOARD")) film_street_box_quads(f, cam, &s->wall_tex, v3(1.05f, 1.02f, 1.86f), v3(1.30f, 0.86f, 0.06f), boards, 1);
            film_street_box_quads(f, cam, &s->wall_tex, v3(0.50f, 0.55f, 1.86f), v3(0.06f, 1.10f, 0.06f), iron, 1);
            film_street_box_quads(f, cam, &s->wall_tex, v3(1.60f, 0.55f, 1.86f), v3(0.06f, 1.10f, 0.06f), iron, 1);
            {
                /* a paper timetable on the board: a pale panel with dark rules */
                V3 tp[4] = { v3(0.62f, 1.20f, 1.815f), v3(1.48f, 1.20f, 1.815f),
                             v3(1.48f, 1.62f, 1.815f), v3(0.62f, 1.62f, 1.815f) };
                tex_quad(f, cam, &s->road_tex, tp, v3(0, 0, 1), (const float[3]){ 0.70f, 0.68f, 0.60f }, 1);
                for (int r = 0; r < 5; ++r) {
                    float y = 1.28f + 0.062f * (float)r;
                    V3 ln[4] = { v3(0.70f, y, 1.812f), v3(1.40f, y, 1.812f),
                                 v3(1.40f, y + 0.016f, 1.812f), v3(0.70f, y + 0.016f, 1.812f) };
                    tex_quad(f, cam, &s->road_tex, ln, v3(0, 0, 1), (const float[3]){ 0.30f, 0.30f, 0.34f }, 1);
                }
            }
            /* luggage: two cases and a bag, at the foot of the board */
            film_street_box_quads(f, cam, &s->wall_tex, v3(1.95f, 0.19f, 2.16f), v3(0.52f, 0.38f, 0.26f), (const float[3]){ 0.34f, 0.26f, 0.20f }, 1);
            film_street_box_quads(f, cam, &s->wall_tex, v3(2.02f, 0.52f, 2.16f), v3(0.42f, 0.28f, 0.22f), (const float[3]){ 0.40f, 0.31f, 0.22f }, 1);
            film_street_box_quads(f, cam, &s->wall_tex, v3(-2.05f, 0.16f, 2.06f), v3(0.34f, 0.32f, 0.28f), (const float[3]){ 0.22f, 0.26f, 0.34f }, 1);
            /* THE FENCE WAS IN FRONT OF THE CAST. It sat at z 1.34 while every mark stands at z 1.55, and the lens works
               from the platform side, so the rail crossed the actor at hip height and cut his legs off in every shot of the
               set -- the thing that reads as "he is standing behind a fence" is exactly that. A fence belongs behind the
               waiting position, not between it and the camera: moved to 1.85, still on the platform, no longer in the way. */
            for (int i = 0; i < 9; ++i) {
                float fx = -6.40f + 1.02f * (float)i;
                film_street_box_quads(f, cam, &s->wall_tex, v3(fx, 0.48f, 1.85f), v3(0.08f, 0.96f, 0.08f), iron, 1);
            }
            film_street_box_quads(f, cam, &s->wall_tex, v3(-2.30f, 0.92f, 1.85f), v3(8.30f, 0.05f, 0.05f), iron, 1);
            film_street_box_quads(f, cam, &s->wall_tex, v3(-2.30f, 0.52f, 1.85f), v3(8.30f, 0.05f, 0.05f), iron, 1);
            if (getenv("WU_HIDE_A_PROPS")) return;
            /* PUDDLES. Rain drawn on the lens but not on the ground reads as scratches over a dry
               shot. These are flat pale quads on the ballast -- they catch the key and the practicals
               and read as standing water, which is the cheapest honest wet ground this renderer can
               do. Shaded, not emissive: a puddle is a reflection of the sky, not a lamp. */
            if (g_wet) {
                const float water[3] = { 0.62f, 0.68f, 0.80f };
                struct { float x, z, w, d; } pud[] = {
                    { -1.90f, 2.55f, 1.30f, 0.70f }, { -0.20f, 2.20f, 0.95f, 0.55f },
                    {  1.35f, 2.60f, 0.80f, 0.45f }, { -3.10f, 2.35f, 1.10f, 0.60f },
                    {  0.60f, 3.05f, 0.70f, 0.40f }, { -2.65f, 3.15f, 0.60f, 0.34f },
                };
                for (int i = 0; i < (int)(sizeof pud / sizeof pud[0]); ++i) {
                    V3 q[4] = { v3(pud[i].x - pud[i].w, 0.015f, pud[i].z - pud[i].d),
                                v3(pud[i].x + pud[i].w, 0.015f, pud[i].z - pud[i].d),
                                v3(pud[i].x + pud[i].w, 0.015f, pud[i].z + pud[i].d),
                                v3(pud[i].x - pud[i].w, 0.015f, pud[i].z + pud[i].d) };
                    tex_quad(f, cam, &s->road_tex, q, v3(0, 1, 0), water, 1);
                }
                /* WET-GROUND LIGHT STREAKS. A puddle is a mirror, and the thing a phone viewer reads as
                   "wet" is the smear of every light source running from its base toward the lens. These are
                   flat quads on the ground plane, one per emitter, dim and warm; the alternative (a real
                   planar reflection pass) costs a second set draw on seven shots for a cue that reads at
                   thumbnail size from this alone. */
                struct { float x, z0, z1, w; float r, g, b; } streak[] = {
                    { 2.60f, 1.60f, 4.20f, 0.30f, 0.55f, 0.40f, 0.18f },   /* standard lamp */
                    { 3.40f, -1.60f, 0.90f, 0.22f, 0.30f, 0.48f, 0.26f },  /* signal lens, green */
                    { -3.85f, -1.55f, 0.90f, 0.26f, 0.52f, 0.34f, 0.16f }, /* canopy pendant */
                };
                for (int i = 0; i < (int)(sizeof streak / sizeof streak[0]); ++i) {
                    V3 q[4] = { v3(streak[i].x - streak[i].w, 0.018f, streak[i].z0),
                                v3(streak[i].x + streak[i].w, 0.018f, streak[i].z0),
                                v3(streak[i].x + streak[i].w * 1.9f, 0.018f, streak[i].z1),
                                v3(streak[i].x - streak[i].w * 1.9f, 0.018f, streak[i].z1) };
                    if (!emit_off(__LINE__)) tex_quad_emit(f, cam, &s->road_tex, q, v3(0, 1, 0),
                                  (const float[3]){ streak[i].r, streak[i].g, streak[i].b }, 0);
                }
                /* a lit ripple under the standard lamp: one small bright ring folded into a quad */
                V3 rq[4] = { v3(2.28f, 0.017f, 1.46f), v3(2.92f, 0.017f, 1.46f),
                             v3(2.92f, 0.017f, 1.98f), v3(2.28f, 0.017f, 1.98f) };
                tex_quad(f, cam, &s->road_tex, rq, v3(0, 1, 0), (const float[3]){ 0.90f, 0.86f, 0.72f }, 1);
            }

            if (getenv("WU_HIDE_A_FIX")) goto after_practicals;
            /* the two practicals whose light the rig emits: a canopy pendant over the bench and a
               standard lamp by the board. The glass is an emissive quad so the source is in shot. */
            film_street_box_quads(f, cam, &s->wall_tex, v3(-3.85f, 2.62f, -1.55f), v3(0.05f, 0.36f, 0.05f), iron, 1);
            {
                /* a visible source, not a light box: at insert distance 2.4 clips to a flat orange panel */
                float gc[3] = { 0.30f, 0.21f, 0.11f };
                V3 g[4] = { v3(-3.72f, 2.40f, -1.68f), v3(-3.98f, 2.40f, -1.68f),
                            v3(-3.98f, 2.40f, -1.42f), v3(-3.72f, 2.40f, -1.42f) };
                tex_quad(f, cam, &s->road_tex, g, v3(0, -1, 0), gc, 1);
            }
            film_street_box_quads(f, cam, &s->wall_tex, v3(2.60f, 1.42f, 1.60f), v3(0.09f, 2.84f, 0.09f), iron, 1);
            film_street_box_quads(f, cam, &s->wall_tex, v3(2.60f, 2.92f, 1.60f), v3(0.34f, 0.10f, 0.34f), iron, 1);
            /* THE STANDARD LAMP HAD NO LAMP. Bisected on the frame with WU_PICK: the tall silhouette at the left is this
               column -- world (2.46, 2.92, 1.77) is its own cap -- and the cap was a plain iron box, so the thing lighting
               the platform was invisible in the shot it lights. A lens under the cap, emissive, plus a wider dim halo. */
            {
                static uint8_t w2[12];
                if (!w2[0]) for (int i = 0; i < 12; ++i) w2[i] = 255;
                Tex wt = { w2, 2, 2 };
                V3 lens[4] = { v3(2.60f - 0.26f, 2.855f, 1.60f - 0.26f), v3(2.60f + 0.26f, 2.855f, 1.60f - 0.26f),
                               v3(2.60f + 0.26f, 2.855f, 1.60f + 0.26f), v3(2.60f - 0.26f, 2.855f, 1.60f + 0.26f) };
                const float warm[3] = { 1.00f, 0.85f, 0.55f };
                tex_quad_emit(f, cam, &wt, lens, v3(0, -1, 0), warm, 1);
                V3 halo[4] = { v3(2.60f - 0.62f, 2.845f, 1.60f - 0.62f), v3(2.60f + 0.62f, 2.845f, 1.60f - 0.62f),
                               v3(2.60f + 0.62f, 2.845f, 1.60f + 0.62f), v3(2.60f - 0.62f, 2.845f, 1.60f + 0.62f) };
                const float soft[3] = { 0.18f, 0.15f, 0.10f };
                tex_quad_emit(f, cam, &wt, halo, v3(0, -1, 0), soft, 1);
            }
            {
                float gc[3] = { 0.34f, 0.25f, 0.13f };
                V3 g[4] = { v3(2.46f, 2.86f, 1.46f), v3(2.74f, 2.86f, 1.46f),
                            v3(2.74f, 2.86f, 1.74f), v3(2.46f, 2.86f, 1.74f) };
                tex_quad(f, cam, &s->road_tex, g, v3(0, -1, 0), gc, 1);
            }
            /* a litter bin, and the catenary wire over the track so the sky is not empty either */
            film_street_box_quads(f, cam, &s->wall_tex, v3(-0.55f, 0.36f, 2.12f), v3(0.30f, 0.72f, 0.30f), iron, 1);
            {
                V3 w1[4] = { v3(-9.0f, 4.60f, -0.72f), v3(9.0f, 4.55f, -0.72f),
                             v3(9.0f, 4.51f, -0.72f), v3(-9.0f, 4.56f, -0.72f) };
                tex_quad(f, cam, &s->road_tex, w1, v3(0, 1, 0), (const float[3]){ 0.55f, 0.55f, 0.60f }, 1);
                film_street_box_quads(f, cam, &s->wall_tex, v3(5.20f, 2.30f, -1.86f), v3(0.10f, 4.60f, 0.10f), iron, 1);
            }
        }

            after_practicals:
            if (!getenv("WU_HIDE_SHELTER")) film_street_box_quads(f, cam, &s->wall_tex, v3(-5.40f, 1.35f, -3.20f), v3(2.60f, 2.70f, 2.10f), (const float[3]){ 0.30f, 0.19f, 0.15f }, 1);
            if (!getenv("WU_HIDE_SHELTER")) film_street_box_quads(f, cam, &s->wall_tex, v3(-5.40f, 2.85f, -3.20f), v3(2.90f, 0.30f, 2.40f), (const float[3]){ 0.12f, 0.12f, 0.13f }, 1);
        {
            V3 win[4] = { v3(-6.10f, 1.55f, -2.14f), v3(-5.30f, 1.55f, -2.14f), v3(-5.30f, 2.20f, -2.14f), v3(-6.10f, 2.20f, -2.14f) };
            /* A LIT WINDOW IS NOT A LAMP. At 1.00/0.82/0.48 this quad clipped and, because the shelter wall covers most
               of it, the visible remainder was an L-shaped sliver of pure yellow beside the actor's shoulder -- which
               reads as a selection box, not a window. Dimmed to an amber glow behind glass. */
            /* A LIT WINDOW IS A SURFACE, NOT AN EMITTER. This was `tex_quad_emit`, which draws into the emissive
               accumulation buffer only -- so the window never appeared as a window, it appeared as a saturated
               yellow bloom slab (measured (255,204,0), 77 px, gone with WU_NO_GLOW=1 and gone with the quad
               hidden). Shaded quad now: warm glass you can actually see. */
            if (!getenv("WU_HIDE_A_WIN"))
            tex_quad(f, cam, &s->floor_tex, win, v3(0, 0, 1), (const float[3]){ 0.62f, 0.50f, 0.30f }, 1);
        }

        {
            float tx = (float)g_rail_train_x10 * 0.1f;
            if (g_rail_two) {
                if (!getenv("WU_HIDE_TRAIN")) {
                    g_train_z = 0.0f;
                    rail_train(f, cam, &s->floor_tex, 1.10f, -1.0f);
                    rail_train(f, cam, &s->floor_tex, -2.12f, 1.0f);
                }
            } else if (!getenv("WU_HIDE_TRAIN")) {
                /* THE SHIFT IS FOR BACKGROUND TRAINS ONLY. Moving the locomotive 2.2 m clears the cab from
                   behind the actor's head in the wides, but the four "train" inserts author an explicit
                   position (`train: +/-30` tenths) and aim at it -- shifting those moved the train out of
                   its own shot and left four inserts pointed at empty air over the track. */
                g_train_z = (g_rail_train_x10 == 0) ? -1.30f : 0.0f;
                rail_train(f, cam, &s->floor_tex, tx, 1.0f);
            }
        }
        (void)local;
    }
    /* MAIN STREET: in film_street_city.c since item 23. The branch moved whole, with the switches it reads, so
       the call is the only thing this file still says about the city. */
    if (shot->set == WU_SET_CITY)
        film_street_city(f, cam, shot, s, local, extra, extra_pos);

    if (shot->set == WU_SET_WORKSHOP) {
        /* THE RENDER FARM. The joke of the film is a character who answers "one cartoon" with four hundred
           passes, so the set has to BE the four hundred: a wall of crates where the back wall used to be, plus
           a spill across the floor. Heights, depth and yaw come from index tables, never rand(), because a
           cartoon has to render the same pixels on every machine and every re-take. */
        static const float col_x[9] = { -2.12f, -2.45f, -1.60f, -0.75f, 0.10f, 0.95f, 1.80f, 2.65f, 3.50f };
        static const int   col_h[9] = { 1, 2, 2, 1, 2, 2, 1, 2, 1 };
        /* Two rows deep and no taller than the 3 m ceiling: the first version stacked six crates and the pile
           grew through the roof, which reads as a broken set rather than as a hoard. */
        for (int row = 0; row < 3; ++row) {
            float z = -2.55f - 0.72f * (float)row;
            for (int i = 0; i < 9; ++i) {
                int h = col_h[(i + row) % 9];
                for (int k = 0; k < h; ++k) {
                    float ang = 0.07f * (float)((i * 3 + k + row) % 5) - 0.14f;
                    float c = cosf(ang) * 0.85f, sn = sinf(ang) * 0.85f;
                    M4 m = m4_identity();
                    m.m[0] = c; m.m[2] = sn; m.m[5] = 0.85f; m.m[8] = -sn; m.m[10] = c;
                    m.m[3] = col_x[i] + 0.03f * (float)((i + k) % 3) - 0.05f * (float)row;
                    m.m[7] = 0.47f + 0.94f * (float)k;
                    m.m[11] = z;
                    draw_mesh_deferred(f, cam, &s->box, m, 0);
                }
            }
        }
        /* the spill: three crates out in the room where a person would walk, so the floor reads as occupied */
        static const float spill[3][3] = { { -2.05f, 0.0f, -1.45f }, { 1.95f, 0.0f, -2.05f }, { 2.35f, 0.55f, -2.05f } };
        for (int i = 0; i < 3; ++i) {
            M4 m = m4_identity();
            m.m[3] = spill[i][0]; m.m[7] = 0.55f + spill[i][1]; m.m[11] = spill[i][2];
            draw_mesh_deferred(f, cam, &s->box, m, 0);
        }
        /* the crates cast, or the pile floats: same engine pass the props shot uses, with a taller scene */
        Scene sh;
        sh.root = node_new("root", v3(0, 0, 0));
        sh.count = 0;
        if (sh.root) {
            for (int row = 0; row < 3; ++row) {
                float z = -2.55f - 0.72f * (float)row;
                for (int i = 0; i < 9; ++i) {
                    int h = col_h[(i + row) % 9];
                    for (int k = 0; k < h; ++k) {
                        Node *n = node_new("crate", v3(col_x[i] - 0.05f * (float)row, 0.47f + 0.94f * (float)k, z));
                        if (!n) continue;
                        n->has_mesh = 1;
                        mesh_init(&n->mesh);
                        mk_box(&n->mesh, v3(0, 0, 0), v3(0.47f, 0.47f, 0.47f), 92, 120, 96);
                        node_add(sh.root, n);
                    }
                }
            }
            if (extra && extra->n > 0) {
                Node *n = node_new("cast", extra_pos);
                if (n) {
                    n->has_mesh = 1;
                    mesh_init(&n->mesh);
                    for (int i = 0; i < extra->n; ++i) mesh_push(&n->mesh, extra->q[i]);
                    node_add(sh.root, n);
                }
            }
            scene_update(&sh);
            f->shadow.pcf = 2;
            f->shadow.pcf_texels = 1.0f;
            f->shadow_radius = 0.45f;
            shadow_build(f, &sh, f->lights[0], v3(0.0f, 1.5f, -2.0f), 1024, 40.0f, 0.060f);   /* 0.35 tested: still 0 green pixels on the floor, so acne is not the cause -- reverted */
            node_free(sh.root);
        }
    }
}