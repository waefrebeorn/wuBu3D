/* film_street.c — WU_SET_RAIL, WU_SET_CITY and WU_SET_WORKSHOP: the lane the repo did not have.

   Imported from the box's film lane and split out of film_sets.c, which had reached 914 lines against a
   600-line size gate (WORKQUEUE item 19). The split is a MOVE, not a rewrite: every branch body below is
   the same text that ran before, in the same order, which is why the gate compares rendered frames byte
   for byte against a baseline taken from the unsplit build instead of trusting the diff.

   Shared, and therefore here: `box_quads` (six textured quads, the primitive every prop is made of), the
   two street-sign tiles, the per-shot switches (lamp state, train position, car position, stand, cover,
   sign shape, hydrant colours) and the car mesh. Not shared, and therefore still in film_sets.c: the
   ground strips, the room shell, the woodland, the sign board and the boxes. film_sets.c owns the ground
   and calls this lane once per shot, after it.

   Nothing here learns about FilmShot beyond `set`: the switches are globals a host sets before
   film_build_set, because a railway's lamp is a property of a shot but not of every shot.

   Item 22: the bus and the crossing moved to film_street_props.c (this file had reached 610 lines). The two
   primitives they are made of — film_street_box_quads, film_street_disc_v — stayed here and are declared in
   film_sets_priv.h, because every other prop in the lane is made of them too.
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
void film_street_box_quads(Frame *f, Cam *cam, const Tex *t, V3 c, V3 s, const float tint[3], int two_sided)
{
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
    mk_box(&s->car, v3(0.00f, 0.34f, 0.00f), v3(0.92f, 0.34f, 2.05f), 168, 40, 36);
    mk_box(&s->car, v3(0.00f, 0.72f, -0.10f), v3(0.76f, 0.26f, 1.02f), 148, 34, 32);
    mk_box(&s->car, v3(0.00f, 0.74f, -0.10f), v3(0.70f, 0.18f, 0.92f), 38, 44, 56);
    mk_box(&s->car, v3(0.86f, 0.34f, 0.60f), v3(0.10f, 0.10f, 0.14f), 250, 236, 190);   /* headlight */
}

void film_street_free(FilmSets *s)
{
    mesh_free(&s->car);
}


/* ---- WU_SET_RAIL state: per-shot, not per-record -------------------------------------------------- */
static int g_rail_lamp = 0;
static float g_car_x = -999.0f;
static int g_stand_on = 1;
static int g_cover_on = 0;   /* 0 none, 1 round cover, 2 square cover, 3 both */
static int g_signmode = 0;   /* 0 none, 1 octagon red, 2 octagon yellow, 3 square, 4 circle */
/* film 7: a hydrant carries two colour codes — the body says who owns the water, the caps say how much
   flows. Presets follow NFPA 291 Table 5.1 and §5.2.1.1 (see docs/FILM7_HYDRANT.md). */
static const float HY_BODY[4][3] = { { 0.80f, 0.64f, 0.12f },   /* 0 chrome yellow: municipal */
                                     { 0.72f, 0.16f, 0.14f },   /* 1 red: private main */
                                     { 0.44f, 0.26f, 0.64f },   /* 2 violet: non-potable */
                                     { 0.60f, 0.60f, 0.60f } }; /* 3 bare */
static const float HY_CAP[4][3]  = { { 0.22f, 0.44f, 0.80f },   /* 0 blue  AA >= 1500 gpm */
                                     { 0.20f, 0.60f, 0.30f },   /* 1 green A  1000-1499 */
                                     { 0.84f, 0.48f, 0.12f },   /* 2 orange B 500-999 */
                                     { 0.72f, 0.16f, 0.14f } }; /* 3 red   C  < 500 */
static int g_hy_body = 1, g_hy_cap = 3;
/* film 8: the centre line, which is the subject of that film. 0 none, 1 white, 2 black, 3 yellow (default) */
static int g_centre = 3;
static int g_crosswalk = 0;   /* film 10: stripes on/off, and the 1934 beacons. Default OFF: while this
                                 defaulted to 1 every city film that did not define TOON_HAS_CROSSWALK drew a
                                 pale crossing patch over its road (film 9's "white ground" was that patch). */
static int g_beacon = 0;
/* film 9: a school bus can be painted any colour, because the film's test is that only the yellow one reads
   with black lettering in half-dark. 0 none, 1 yellow, 2 red, 3 green. */
static int g_bus = 0;

/* MAIN STREET: a car that can be parked, and a stand that can be missing. Both are the plot of film 2, and both
   are properties of the shot rather than of the record. */
void film_set_car(float x)  { g_car_x = x; }
void film_set_stand(int on) { g_stand_on = on; }
void film_set_cover(int on) { g_cover_on = on; }
void film_set_signmode(int m) { g_signmode = m; }
void film_set_hydrant(int body, int cap) { g_hy_body = body & 3; g_hy_cap = cap & 3; }
void film_set_centre(int mode) { g_centre = mode & 3; }
void film_set_crosswalk(int on, int beacon) { g_crosswalk = on; g_beacon = beacon; }
void film_set_bus(int mode) { g_bus = mode & 3; }
static int g_rail_train_x10 = 0;
static int g_rail_two = 0;

void film_set_lamp(int state)          { g_rail_lamp = state; }
void film_set_train(int x10, int two)  { g_rail_train_x10 = x10; g_rail_two = two; }

static void rail_lamp(Frame *f, Cam *cam, const Tex *t, float x, float y, float z, float r, float g, float b)
{
    const float tint[3] = { r, g, b };
    V3 q[4] = { v3(x - 0.13f, y - 0.13f, z), v3(x + 0.13f, y - 0.13f, z),
                v3(x + 0.13f, y + 0.13f, z), v3(x - 0.13f, y + 0.13f, z) };
    tex_quad_emit(f, cam, t, q, v3(0, 0, 1), tint, 0);
}

/* the locomotive: boiler, cab, chimney, wheels, a lit headlamp */
static void rail_train(Frame *f, Cam *cam, const Tex *t, float cx, float dir)
{
    film_street_box_quads(f, cam, t, v3(cx, 1.10f, 0.0f), v3(4.60f, 0.95f, 1.30f), (const float[3]){ 0.52f, 0.48f, 0.44f }, 1);
    film_street_box_quads(f, cam, t, v3(cx - 1.70f * dir, 2.05f, 0.0f), v3(1.40f, 1.30f, 1.40f), (const float[3]){ 0.56f, 0.40f, 0.28f }, 1);
    film_street_box_quads(f, cam, t, v3(cx + 2.05f * dir, 1.95f, 0.0f), v3(0.44f, 1.10f, 0.44f), (const float[3]){ 0.16f, 0.15f, 0.15f }, 1);
    for (int w = 0; w < 4; ++w) {
        float wx = cx + (-1.60f + 1.05f * (float)w) * dir;
        film_street_box_quads(f, cam, t, v3(wx, 0.44f, 0.62f), v3(0.66f, 0.62f, 0.16f), (const float[3]){ 0.11f, 0.11f, 0.12f }, 1);
        film_street_box_quads(f, cam, t, v3(wx, 0.44f, -0.62f), v3(0.66f, 0.62f, 0.16f), (const float[3]){ 0.11f, 0.11f, 0.12f }, 1);
    }
    {
        V3 hl[4] = { v3(cx + 2.24f * dir - 0.12f, 1.62f, 0.10f), v3(cx + 2.24f * dir + 0.12f, 1.62f, 0.10f),
                     v3(cx + 2.24f * dir + 0.12f, 1.86f, 0.10f), v3(cx + 2.24f * dir - 0.12f, 1.86f, 0.10f) };
        tex_quad_emit(f, cam, t, hl, v3(0, 0, 1), (const float[3]){ 1.0f, 0.92f, 0.62f }, 0);
    }
}


/* A background citizen: six boxes and a face plate. Not rigged, not animated — a crowd in this renderer is set
   dressing, and the film's eight NPCs have to be visible in a wide or the line is a lie. */
static void npc(Frame *f, Cam *cam, const Tex *t, float x, float z, float yaw, const float shirt[3])
{
    float cy = cosf(yaw), sy = sinf(yaw);
    #define NP(ox, oy, oz, sx, sy2, sz, tint) do { \
        float wx = x + (ox) * cy + (oz) * sy; \
        float wz = z - (ox) * sy + (oz) * cy; \
        film_street_box_quads(f, cam, t, v3(wx, (oy), wz), v3((sx), (sy2), (sz)), (tint), 1); \
    } while (0)
    const float skin[3] = { 0.72f, 0.58f, 0.44f };
    const float dark[3] = { 0.16f, 0.16f, 0.18f };
    NP(0.0f, 0.42f, 0.0f, 0.30f, 0.84f, 0.22f, dark);              /* legs */
    NP(0.0f, 1.14f, 0.0f, 0.62f, 0.62f, 0.30f, shirt);             /* torso */
    NP(-0.40f, 1.12f, 0.0f, 0.16f, 0.58f, 0.20f, shirt);           /* arms */
    NP(0.40f, 1.12f, 0.0f, 0.16f, 0.58f, 0.20f, shirt);
    NP(0.0f, 1.62f, 0.0f, 0.42f, 0.40f, 0.36f, skin);              /* head */
    NP(0.0f, 1.83f, 0.02f, 0.44f, 0.10f, 0.38f, dark);             /* hair */
    #undef NP
}


/* A sign that reads correctly from whichever side the camera is on.

   tex_quad_uv does not cull back faces, so drawing "both windings" does not give two faced signs — it gives one
   sign whose painter's order is fixed, and the last one drawn wins from every angle. That is why the stand card
   read "TS NIAM" from the left and correctly from the right no matter which way the quad was wound. So pick ONE
   winding from the camera's side of the plane, and give it the tile variant that reads from that side. */
static void plate_quad(Frame *f, Cam *cam, FilmSets *s, V3 c, float w, float h)
{
    float z = c.z + (cam->eye.z > c.z ? 0.004f : -0.004f);
    int front = cam->eye.z > c.z;
    V3 q[4];
    if (front) {
        q[0] = v3(c.x + w * 0.5f, c.y - h * 0.5f, z); q[1] = v3(c.x - w * 0.5f, c.y - h * 0.5f, z);
        q[2] = v3(c.x - w * 0.5f, c.y + h * 0.5f, z); q[3] = v3(c.x + w * 0.5f, c.y + h * 0.5f, z);
    } else {
        q[0] = v3(c.x - w * 0.5f, c.y - h * 0.5f, z); q[1] = v3(c.x + w * 0.5f, c.y - h * 0.5f, z);
        q[2] = v3(c.x + w * 0.5f, c.y + h * 0.5f, z); q[3] = v3(c.x - w * 0.5f, c.y + h * 0.5f, z);
    }
    tex_quad_uv(f, cam, &s->st_tex2, q, v3(0, 0, front ? 1.0f : -1.0f), s->one, 1, 0, 0, 1.0f, 1.0f);
}


/* A disc, built from the existing quad primitive: each wedge is a quad whose last two vertices are the same
   point, so tex_quad's second triangle is degenerate and tex_tri rejects it on zero area, leaving one clean
   triangle per segment. 24 segments reads as a circle at 540 px; 8 reads as an octagon.
   This is the engine's first round prop: wheels, coins, gauges, covers. */
static void disc_quads(Frame *f, Cam *cam, const Tex *t, V3 c, float r, V3 n, const float *tint, int segs)
{
    for (int i = 0; i < segs; ++i) {
        float a0 = 6.28318531f * (float)i / (float)segs;
        float a1 = 6.28318531f * (float)(i + 1) / (float)segs;
        V3 q[4];
        q[0] = c;
        q[1] = v3(c.x + cosf(a0) * r, c.y, c.z + sinf(a0) * r);
        q[2] = v3(c.x + cosf(a1) * r, c.y, c.z + sinf(a1) * r);
        q[3] = q[2];
        tex_quad(f, cam, t, q, n, tint, 1);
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

/* A ring of radius r and half-width w — the lip of a hole, seen from above. */
static void ring_quads(Frame *f, Cam *cam, const Tex *t, V3 c, float r, float w, V3 n, const float *tint, int segs)
{
    for (int i = 0; i < segs; ++i) {
        float a0 = 6.28318531f * (float)i / (float)segs;
        float a1 = 6.28318531f * (float)(i + 1) / (float)segs;
        V3 q[4];
        q[0] = v3(c.x + cosf(a0) * (r - w), c.y, c.z + sinf(a0) * (r - w));
        q[1] = v3(c.x + cosf(a0) * (r + w), c.y, c.z + sinf(a0) * (r + w));
        q[2] = v3(c.x + cosf(a1) * (r + w), c.y, c.z + sinf(a1) * (r + w));
        q[3] = v3(c.x + cosf(a1) * (r - w), c.y, c.z + sinf(a1) * (r - w));
        tex_quad(f, cam, t, q, n, tint, 1);
    }
}


/* A ground plane, tiled in BOTH axes. tex_tri refuses a triangle whose corner sits behind the eye plane — there is no
   near clipping anywhere in this rasteriser — and a ground quad 24 m wide always has a corner behind the view plane
   once the camera is yawed even 15 degrees. That is why the road and both pavements were silently missing from every
   street frame while the yellow centre line (a narrow quad) drew fine: the pavement was not bright, it was absent.
   Columns of ~3 m keep the tile under the lens in front of it — the same 9-column trick the generic floor strips use.
   `zb` may be less than `za`; adjacent tiles share their edge exactly, never overlap (an overlap is coplanar
   z-fighting, which reads as a bright shimmering seam). */
static int street_ground(Frame *f, Cam *cam, FilmSets *s, const float tint[3], float xa, float xb,
                         float za, float zb, float y, int nx, int nz, float dv)
{
    int px = 0;
    for (int iz = 0; iz < nz; ++iz) {
        float z0 = za + (zb - za) * (float)iz / (float)nz;
        float z1 = za + (zb - za) * (float)(iz + 1) / (float)nz;
        for (int ix = 0; ix < nx; ++ix) {
            float x0 = xa + (xb - xa) * (float)ix / (float)nx;
            float x1 = xa + (xb - xa) * (float)(ix + 1) / (float)nx;
            V3 q[4] = { v3(x0, y, z0), v3(x1, y, z0), v3(x1, y, z1), v3(x0, y, z1) };
            int got = tex_quad_uv(f, cam, &s->floor_tex, q, v3(0, 1, 0), tint, 1, 0, 0,
                                  (x1 - x0) * 0.25f, (z0 - z1) * 0.25f);
            if (getenv("WU_GROUND_DEBUG") && iz == 1 && ix == 3) {
                V3 a = cam_view(cam, q[0]), b = cam_view(cam, q[1]), c2 = cam_view(cam, q[2]), d2 = cam_view(cam, q[3]);
                fprintf(stderr, "  tile(%d,%d) y=%.2f z %.2f..%.2f -> %d px  viewz %.2f %.2f %.2f %.2f\n",
                        iz, ix, (double)y, (double)z0, (double)z1, got,
                        (double)a.z, (double)b.z, (double)c2.z, (double)d2.z);
            }
            px += got > 0;
        }
    }
    return px;
}

void film_street_draw(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                      float local, float dur, const Mesh *extra, V3 extra_pos)
{
    (void)dur;
    if (shot->set == WU_SET_RAIL) {
        /* ---- a railway at dusk ------------------------------------------------------------------
           Three lenses is the whole film: the 1830s rule was red for STOP and WHITE for GO, the 1914
           incident was a red lens falling out of its holder and leaving the white lamp showing, and
           Potts's 1920 head added amber between them. A set that can only draw one signal cannot show
           that change, so the lamp state is per-shot (film_set_lamp) and the train is per-shot too. */
        const float ballast[3] = { 0.24f, 0.22f, 0.20f };
        const float sleeper[3] = { 0.17f, 0.13f, 0.10f };
        const float steel[3]   = { 0.52f, 0.53f, 0.56f };
        const float mastc[3]   = { 0.17f, 0.17f, 0.18f };
        const float headc[3]   = { 0.09f, 0.09f, 0.10f };

        /* 1 cm above the generic strips for the same reason as the city road: at y=0 the strips are drawn first
           and win the depth test, so the ballast never appeared and the rail ground rendered as their white tile. */
        V3 bed[4] = { v3(-16, 0.01f, 3.0f), v3(16, 0.01f, 3.0f), v3(16, 0.01f, -6.0f), v3(-16, 0.01f, -6.0f) };
        tex_quad_uv(f, cam, &s->floor_tex, bed, v3(0, 1, 0), ballast, 1, 0, 0, 12.0f, 4.0f);
        for (int i = 0; i < 26; ++i) {
            float x = -9.0f + 0.72f * (float)i;
            film_street_box_quads(f, cam, &s->floor_tex, v3(x, 0.07f, -0.30f), v3(0.20f, 0.14f, 2.10f), sleeper, 1);
        }
        film_street_box_quads(f, cam, &s->floor_tex, v3(0.0f, 0.19f, 0.72f), v3(20.0f, 0.10f, 0.12f), steel, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(0.0f, 0.19f, -0.72f), v3(20.0f, 0.10f, 0.12f), steel, 1);

        film_street_box_quads(f, cam, &s->floor_tex, v3(3.40f, 1.55f, -1.85f), v3(0.13f, 3.10f, 0.13f), mastc, 1);
        film_street_box_quads(f, cam, &s->wall_tex, v3(3.40f, 2.75f, -1.80f), v3(0.62f, 1.45f, 0.24f), headc, 1);
        {
            float zz = -1.66f;
            if (g_rail_lamp == 2) {
                rail_lamp(f, cam, &s->floor_tex, 3.40f, 3.22f, zz, 1.00f, 0.16f, 0.12f);
                rail_lamp(f, cam, &s->floor_tex, 3.40f, 2.75f, zz, 1.00f, 0.72f, 0.14f);
                rail_lamp(f, cam, &s->floor_tex, 3.40f, 2.28f, zz, 0.22f, 1.00f, 0.34f);
            } else if (g_rail_lamp == 1) {
                rail_lamp(f, cam, &s->floor_tex, 3.40f, 3.22f, zz, 1.00f, 0.16f, 0.12f);
                rail_lamp(f, cam, &s->floor_tex, 3.40f, 2.28f, zz, 0.22f, 1.00f, 0.34f);
            } else if (g_rail_lamp == 3) {
                /* the incident: the red lens is GONE, and the white lamp behind it is showing */
                rail_lamp(f, cam, &s->floor_tex, 3.40f, 3.22f, zz, 1.00f, 0.98f, 0.92f);
                rail_lamp(f, cam, &s->floor_tex, 3.40f, 2.28f, zz, 0.20f, 0.20f, 0.20f);
            } else {
                rail_lamp(f, cam, &s->floor_tex, 3.40f, 3.22f, zz, 1.00f, 0.16f, 0.12f);
                rail_lamp(f, cam, &s->floor_tex, 3.40f, 2.28f, zz, 1.00f, 0.97f, 0.90f);
            }
        }

        film_street_box_quads(f, cam, &s->wall_tex, v3(-5.40f, 1.35f, -3.20f), v3(2.60f, 2.70f, 2.10f), (const float[3]){ 0.30f, 0.19f, 0.15f }, 1);
        film_street_box_quads(f, cam, &s->wall_tex, v3(-5.40f, 2.85f, -3.20f), v3(2.90f, 0.30f, 2.40f), (const float[3]){ 0.12f, 0.12f, 0.13f }, 1);
        {
            V3 win[4] = { v3(-6.10f, 1.55f, -2.14f), v3(-5.30f, 1.55f, -2.14f), v3(-5.30f, 2.20f, -2.14f), v3(-6.10f, 2.20f, -2.14f) };
            tex_quad_emit(f, cam, &s->floor_tex, win, v3(0, 0, 1), (const float[3]){ 1.00f, 0.82f, 0.48f }, 0);
        }

        {
            float tx = (float)g_rail_train_x10 * 0.1f;
            if (g_rail_two) {
                rail_train(f, cam, &s->floor_tex, 1.10f, -1.0f);
                rail_train(f, cam, &s->floor_tex, -3.30f, 1.0f);
            } else {
                rail_train(f, cam, &s->floor_tex, tx, 1.0f);
            }
        }
        (void)local;
    }
    if (shot->set == WU_SET_CITY) {
        /* MAIN STREET. The reference's street is the film's whole world, so it has to survive being shot from six
           different angles: a road that recedes, a sidewalk with a step you can see, glass towers with a window
           grid, a legible street sign, a stand, a traffic light, and a car that keeps passing. Everything is the
           floor tile or the wall tile under a tint — no new art, one new set. */
        /* Albedo is in LINEAR units against a daylight rig that delivers ~8 units of irradiance to an upward face, so
           0.12 asphalt rendered at 240/255 (white). 0.017 renders at ~90 — the value a sunlit road actually reads.
           This is why every city frame looked washed: the palette was calibrated for the interior rig. */
        const float asphalt[3] = { 0.016f, 0.017f, 0.019f };
        const float walk[3]    = { 0.30f, 0.295f, 0.285f };   /* was 0.30: at 0.68 exposure a sunlit pavement
                                                              rendered at 240/255 and read as a white field */
        const float glass[3]   = { 0.30f, 0.44f, 0.62f };
        const float white[3]   = { 0.92f, 0.92f, 0.88f };
        const float yellow[3]  = { 0.96f, 0.80f, 0.24f };
        const float u4 = 0.25f;

        /* towers behind everything: a front face and one side, because a single quad reads as a painted flat */
        static const float tw[8][3] = { { -13.5f, 11.0f, -30.0f }, { -9.2f, 15.0f, -26.0f }, { -5.4f, 9.5f, -31.0f },
                                        { -1.2f, 13.0f, -27.0f }, { 3.0f, 10.0f, -30.5f }, { 7.0f, 16.0f, -25.0f },
                                        { 11.0f, 12.0f, -29.0f }, { 15.0f, 9.0f, -24.0f } };
        for (int i = 0; i < 8; ++i) {
            float x = tw[i][0], h = tw[i][1], z = tw[i][2], wdt = 3.4f, dep = 4.2f;
            V3 front[4] = { v3(x - wdt / 2, 0, z + dep / 2), v3(x + wdt / 2, 0, z + dep / 2),
                            v3(x + wdt / 2, h, z + dep / 2), v3(x - wdt / 2, h, z + dep / 2) };
            tex_quad_uv(f, cam, &s->wall_tex, front, v3(0, 0, 1), glass, 0, 0, 0, wdt * u4, h * u4);
            V3 side[4] = { v3(x + wdt / 2, 0, z + dep / 2), v3(x + wdt / 2, 0, z - dep / 2),
                           v3(x + wdt / 2, h, z - dep / 2), v3(x + wdt / 2, h, z + dep / 2) };
            tex_quad_uv(f, cam, &s->wall_tex, side, v3(1, 0, 0), glass, 0, 0, 0, dep * u4, h * u4);
            V3 lid[4] = { v3(x - wdt / 2, h, z + dep / 2), v3(x + wdt / 2, h, z + dep / 2),
                          v3(x + wdt / 2, h, z - dep / 2), v3(x - wdt / 2, h, z - dep / 2) };
            tex_quad_uv(f, cam, &s->wall_tex, lid, v3(0, 1, 0), (const float[3]){ 0.22f, 0.24f, 0.28f }, 0, 0, 0, wdt * u4, dep * u4);
        }

        /* The dressed world: terrace, trees, lamps, parked cars. Drawn after the towers so the terrace sits in
           front of them, and before the road so the road's kerb line still reads on top of the pavement. */
        film_street_dress(f, cam, s, shot);

        /* road, then the two sidewalks and the curb faces that make the step visible */
        /* 1 cm above the generic ground strips: those are drawn first at exactly y=0 and win the depth test,
           so the road was invisible from any lens close enough to be inside the strips' 12 m width — the
           pavement rendered as the strips' white tile (the 'road looks like water' frame). */
        /* the road runs 18 m back, not 8: at the shallow angles these lenses use, the far sidewalk sat on the
           horizon and the generic white ground strips filled the top of the frame — film 9 was framed on a
           white field with a talking head in it. */
        /* In strips, not one quad. A single 40 x 18 m quad viewed at a shallow angle projects to a thin sliver and
           the rasteriser rejects it as degenerate, so the road vanished and the sky showed through — the "white
           ground" in film 9 was a hole, not a bright road. Twelve tiles keep every projected triangle big. */
        int road_px = 0;   /* the road itself is the generic strip pass, tinted asphalt, drawn before the set */
        /* the near pavement starts at the camera, not behind it: a row that straddles the eye plane is rejected whole and
           takes the entire pavement with it */
        float nz0 = cam->eye.z + 0.60f > 3.20f ? 3.20f : cam->eye.z + 0.60f;
        int walk_px = street_ground(f, cam, s, walk, -12.0f, 12.0f, nz0, -1.60f, 0.22f, 8, 3, 0.4f);
        V3 curb[4] = { v3(-12, 0.00f, -1.60f), v3(12, 0.00f, -1.60f), v3(12, 0.14f, -1.60f), v3(-12, 0.14f, -1.60f) };
        tex_quad_uv(f, cam, &s->floor_tex, curb, v3(0, 0, 1), (const float[3]){ 0.46f, 0.45f, 0.43f }, 1, 0, 0, 9.0f, 0.2f);
        street_ground(f, cam, s, walk, -12.0f, 12.0f, -20.0f, -22.0f, 0.14f, 8, 4, 0.25f);
        if (getenv("WU_ROAD_DEBUG"))
            fprintf(stderr, "road %d/96  walkN %d/48  eye=(%.2f,%.2f,%.2f)\n", road_px, walk_px,
                    (double)cam->eye.x, (double)cam->eye.y, (double)cam->eye.z);

        /* centre line and a crosswalk: two cheap marks that make a flat plane read as a road */
        if (g_centre) {
            const float cline[4][3] = { { 0.94f, 0.94f, 0.90f },   /* 0 (unused) */
                                        { 0.94f, 0.94f, 0.90f },   /* 1 white */
                                        { 0.05f, 0.05f, 0.06f },   /* 2 black, as the autobahn standard had it */
                                        { 0.96f, 0.80f, 0.24f } }; /* 3 yellow (default) */
            V3 dash[4] = { v3(-9, 0.012f, -5.75f), v3(9, 0.012f, -5.75f), v3(9, 0.012f, -5.45f), v3(-9, 0.012f, -5.45f) };
            tex_quad_uv(f, cam, &s->floor_tex, dash, v3(0, 1, 0), cline[g_centre], 1, 0, 0, 9.0f, 0.5f);
        }
        /* the crossing and its beacons live in film_street_props.c (item 22); the stripes are drawn here,
           after the centre line, exactly where they were inline */
        film_street_crossing(f, cam, s, g_crosswalk, g_beacon);

        /* the sign on its post: the set's title card */
        V3 post[4] = { v3(3.05f, 0.0f, -2.10f), v3(3.17f, 0.0f, -2.10f), v3(3.17f, 3.30f, -2.10f), v3(3.05f, 3.30f, -2.10f) };
        tex_quad_uv(f, cam, &s->floor_tex, post, v3(0, 0, 1), (const float[3]){ 0.30f, 0.44f, 0.34f }, 1, 0, 0, 0.2f, 1.0f);
        /* x DECREASING, like the stand card: with the tile flipped in build_street_sign, the clockwise order is
           the one whose u axis runs left-to-right on screen. Wound the other way, every plate read "TS NIAM". */
        plate_quad(f, cam, s, v3(3.11f, 2.895f, -2.02f), 2.32f, 0.59f);

        /* a traffic light, because a street without one reads as a car park */
        V3 tl_post[4] = { v3(3.72f, 0.0f, -1.95f), v3(3.82f, 0.0f, -1.95f), v3(3.82f, 3.05f, -1.95f), v3(3.72f, 3.05f, -1.95f) };
        tex_quad_uv(f, cam, &s->floor_tex, tl_post, v3(0, 0, 1), (const float[3]){ 0.22f, 0.23f, 0.24f }, 1, 0, 0, 0.2f, 1.0f);
        V3 tl_head[4] = { v3(3.62f, 2.72f, -1.93f), v3(3.94f, 2.72f, -1.93f), v3(3.94f, 3.22f, -1.93f), v3(3.62f, 3.22f, -1.93f) };
        tex_quad_uv(f, cam, &s->floor_tex, tl_head, v3(0, 0, 1), (const float[3]){ 0.12f, 0.13f, 0.14f }, 1, 0, 0, 0.2f, 0.3f);
        V3 tl_lamp[4] = { v3(3.70f, 2.80f, -1.90f), v3(3.86f, 2.80f, -1.90f), v3(3.86f, 2.96f, -1.90f), v3(3.70f, 2.96f, -1.90f) };
        tex_quad_emit(f, cam, &s->floor_tex, tl_lamp, v3(0, 0, 1), (const float[3]){ 0.30f, 1.00f, 0.42f }, 1);

        /* the stand: a real box, so it has a lit face and a shadowed one, plus a striped canopy overhanging the
           counter. The first pass drew it as a single quad and the insert shot was a grey wall filling half the
           frame — a flat card only works from straight on. */
        const float cream[3] = { 0.86f, 0.82f, 0.70f };
        const float steel[3] = { 0.55f, 0.57f, 0.60f };
        if (g_stand_on) {
        film_street_box_quads(f, cam, &s->wall_tex, v3(-1.95f, 0.63f, -0.78f), v3(1.42f, 0.98f, 0.62f), cream, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(-1.95f, 1.24f, -0.74f), v3(1.78f, 0.09f, 0.98f), yellow, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(-1.95f, 1.15f, -0.74f), v3(1.62f, 0.12f, 0.86f), white, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(-2.52f, 0.72f, -1.02f), v3(0.07f, 1.30f, 0.07f), steel, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(-1.38f, 0.72f, -1.02f), v3(0.07f, 1.30f, 0.07f), steel, 1);
        {
            /* wound so the face turns toward +z. Drawn the other way round, a two-sided quad shows its texture
               MIRRORED — the first cut shipped a stand whose sign read "WNIAM 21" from every camera. */
            plate_quad(f, cam, s, v3(-1.95f, 0.95f, -0.455f), 1.20f, 0.30f);
        }
        }

        /* the stop sign (film 6): the silhouette is the argument, so the shape is a per-shot choice */
        if (g_signmode) {
            const float postc[3]  = { 0.30f, 0.31f, 0.30f };
            const float face[3]   = { 1.0f, 1.0f, 1.0f };
            V3 sp = v3(-1.70f, 2.05f, -4.40f);
            film_street_box_quads(f, cam, &s->floor_tex, v3(sp.x, 1.02f, sp.z), v3(0.06f, 2.05f, 0.06f), postc, 1);
            if (g_signmode == 1 || g_signmode == 2) {
                const float red[3]    = { 0.62f, 0.10f, 0.10f };
                const float yellow[3] = { 0.78f, 0.60f, 0.10f };
                film_street_disc_v(f, cam, &s->floor_tex, sp, 0.46f, v3(0, 0, 1), g_signmode == 1 ? red : yellow, 8);
            } else if (g_signmode == 3) {
                V3 q[4];
                q[0] = v3(sp.x - 0.40f, sp.y - 0.40f, sp.z); q[1] = v3(sp.x + 0.40f, sp.y - 0.40f, sp.z);
                q[2] = v3(sp.x + 0.40f, sp.y + 0.40f, sp.z); q[3] = v3(sp.x - 0.40f, sp.y + 0.40f, sp.z);
                tex_quad(f, cam, &s->floor_tex, q, v3(0, 0, 1), face, 1);
            } else {
                film_street_disc_v(f, cam, &s->floor_tex, sp, 0.42f, v3(0, 0, 1), face, 24);
            }
        }

        /* the school bus, in film_street_props.c since item 22: the film can repaint it, and a body that
           is the subject of its own film is a prop, not architecture */
        if (getenv("WU_NO_BUS") == NULL) film_street_bus(f, cam, s, g_bus);

        /* manhole covers (film 5): a dark disc for the open hole, then the cover on top of it */
        if (g_cover_on) {
            const float iron[3]  = { 0.30f, 0.31f, 0.33f };
            const float lip[3]   = { 0.34f, 0.33f, 0.31f };
            const float dark[3]  = { 0.04f, 0.04f, 0.05f };
            V3 c0 = v3(1.20f, 0.026f, -3.60f);
            ring_quads(f, cam, &s->floor_tex, c0, 0.62f, 0.09f, v3(0, 1, 0), lip, 24);
            disc_quads(f, cam, &s->floor_tex, v3(c0.x, 0.028f, c0.z), 0.53f, v3(0, 1, 0), dark, 24);
            if (g_cover_on != 2)                      /* round cover, lifted 2 cm above the rim */
                disc_quads(f, cam, &s->floor_tex, v3(c0.x, 0.055f, c0.z), 0.60f, v3(0, 1, 0), iron, 24);
            if (g_cover_on != 1) {                    /* square cover beside it, and its square hole */
                V3 c1 = v3(2.60f, 0.026f, -3.60f);
                V3 sq[4];
                sq[0] = v3(c1.x - 0.52f, 0.028f, c1.z - 0.52f);
                sq[1] = v3(c1.x + 0.52f, 0.028f, c1.z - 0.52f);
                sq[2] = v3(c1.x + 0.52f, 0.028f, c1.z + 0.52f);
                sq[3] = v3(c1.x - 0.52f, 0.028f, c1.z + 0.52f);
                tex_quad(f, cam, &s->floor_tex, sq, v3(0, 1, 0), dark, 1);
            }
        }

        /* street furniture. Without it every wide is a person on a white field; with it the sidewalk has depth,
           occlusion and something for the eye to walk along. */
        film_street_box_quads(f, cam, &s->floor_tex, v3(4.40f, 0.90f, -1.05f), v3(0.42f, 1.05f, 0.38f), (const float[3]){ 0.20f, 0.34f, 0.62f }, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(4.40f, 1.47f, -1.05f), v3(0.46f, 0.08f, 0.42f), (const float[3]){ 0.14f, 0.24f, 0.46f }, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(-5.60f, 0.62f, -1.15f), v3(0.50f, 0.86f, 0.50f), (const float[3]){ 0.18f, 0.30f, 0.22f }, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(3.02f, 0.42f, -1.12f), v3(0.24f, 0.52f, 0.24f), HY_BODY[g_hy_body], 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(3.02f, 0.70f, -1.12f), v3(0.30f, 0.08f, 0.30f), HY_CAP[g_hy_cap], 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(-4.62f, 0.52f, -1.40f), v3(1.30f, 0.09f, 0.44f), (const float[3]){ 0.50f, 0.34f, 0.22f }, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(-5.10f, 0.30f, -1.40f), v3(0.09f, 0.45f, 0.40f), (const float[3]){ 0.34f, 0.22f, 0.14f }, 1);
        film_street_box_quads(f, cam, &s->floor_tex, v3(-4.14f, 0.30f, -1.40f), v3(0.09f, 0.45f, 0.40f), (const float[3]){ 0.34f, 0.22f, 0.14f }, 1);

        npc(f, cam, &s->wall_tex, -6.30f, -1.05f,  0.25f, (const float[3]){ 0.80f, 0.22f, 0.24f });
        npc(f, cam, &s->wall_tex, -5.35f, -1.15f, -0.15f, (const float[3]){ 0.18f, 0.44f, 0.70f });
        npc(f, cam, &s->wall_tex,  4.90f, -1.20f, -0.30f, (const float[3]){ 0.86f, 0.66f, 0.18f });
        npc(f, cam, &s->wall_tex,  5.95f, -1.05f,  0.10f, (const float[3]){ 0.26f, 0.52f, 0.30f });

        /* window frames on the nearest tower, so the glass has scale */
        for (int row = 0; row < 6; ++row)
            for (int col = 0; col < 6; ++col) {
                float x = -13.6f + 0.52f * (float)col, y = 1.4f + 1.55f * (float)row;
                V3 w[4] = { v3(x, y, -27.85f), v3(x + 0.34f, y, -27.85f), v3(x + 0.34f, y + 0.95f, -27.85f), v3(x, y + 0.95f, -27.85f) };
                tex_quad_emit(f, cam, &s->floor_tex, w, v3(0, 0, 1), (const float[3]){ 0.86f, 0.90f, 0.78f }, 1);
            }

        /* the car, moving on the same clock as everything else */
        {
            float phase = fmodf(local * 0.34f, 1.0f);
            float carx = (g_car_x > -900.0f) ? g_car_x : (-12.0f + 26.0f * phase);
            draw_mesh_deferred(f, cam, &s->car, m4_trs(v3(carx, 0.0f, -7.10f), 0.0f, 1.0f), 0);
        }

        /* the characters cast on the sidewalk, not at the world origin */
        Scene sh;
        sh.root = node_new("root", v3(0, 0, 0));
        sh.count = 0;
        if (sh.root && extra && extra->n > 0) {
            Node *n = node_new("cast", extra_pos);
            if (n) {
                n->has_mesh = 1;
                mesh_init(&n->mesh);
                for (int i = 0; i < extra->n; ++i) mesh_push(&n->mesh, extra->q[i]);
                node_add(sh.root, n);
            }
            scene_update(&sh);
            f->shadow.pcf = 2;
            f->shadow.pcf_texels = 1.0f;
            f->shadow_radius = 0.0f;   /* hard shadow: a PCF radius on this map turns flat box faces into a screen-door checkerboard */
            shadow_build(f, &sh, f->lights[0], v3(0.0f, 1.2f, 0.0f), 1024, 14.0f, 0.090f);
            node_free(sh.root);
        } else if (sh.root) {
            node_free(sh.root);
        }
    }

    if (shot->set == WU_SET_WORKSHOP) {
        /* THE RENDER FARM. The joke of the film is a character who answers "one cartoon" with four hundred
           passes, so the set has to BE the four hundred: a wall of crates where the back wall used to be, plus
           a spill across the floor. Heights, depth and yaw come from index tables, never rand(), because a
           cartoon has to render the same pixels on every machine and every re-take. */
        static const float col_x[9] = { -3.30f, -2.45f, -1.60f, -0.75f, 0.10f, 0.95f, 1.80f, 2.65f, 3.50f };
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
            shadow_build(f, &sh, f->lights[0], v3(0.0f, 1.5f, -2.0f), 256, 40.0f, 0.060f);
            node_free(sh.root);
        }
    }
}
