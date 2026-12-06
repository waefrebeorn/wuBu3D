/* film_street_city.c — MAIN STREET: the city branch of the street lane, out of film_street.c.

   Split out by WORKQUEUE item 23, the third time this lane outgrew the 600-line size gate: the live session's
   road-strip rewrite (a single 40 x 18 m quad was rejected as degenerate at shallow angles, which is what film
   9's "white ground" hole was), the asphalt tint and the cast-shadow pass took film_street.c from 586 to 637.
   This branch was 200 of those lines and it is the one part of the lane that is a whole set by itself, so it
   moved whole: the towers, the dressed world, the road strips and pavements, the kerb, the centre line, the
   crossing call, the sign and its plate, the traffic light, the stand, the stop sign, the bus call, the
   manhole covers, the street furniture, the crowd, the car and the cast's shadow map.

   A MOVE, not a rewrite: every coordinate, tint, draw order and comment below is the text that ran inline
   inside film_street_draw, and street_gate renders the same nine reels and five props-probe frames from this
   build and from the unsplit build of the same sources, byte for byte.

   The per-shot switches moved with the branch (stand, cover, sign shape, hydrant colours, centre line,
   crossing/beacons, bus mode, car position) because nothing else reads them. The two primitives every prop is
   made of — film_street_box_quads and film_street_disc_v — did not move: they are shared with the rail branch
   and with film_street_props.c, so they stay defined in film_street.c and declared in film_sets_priv.h. A
   second copy of "one box, six textured quads" is exactly what a split must not do.
*/
#include "film_sets_priv.h"

#include "../src/wu_math.h"
#include "../src/wu_tex.h"
#include "../src/wu_mesh.h"
#include "../src/wu_shadow.h"
#include "../src/wu_render.h"    /* draw_mesh_deferred */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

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

/* Is this point inside the stand? The stand is a counter, a canopy on two posts, and it sits on the actor's staged side
   of the street, so a camera pulled toward the subject can end up INSIDE it -- which is what filled a third of frame
   1090 with a cream card and an earlier render with the yellow canopy. The derived-framing pass asks this before it
   accepts a position, and the staging loop asks it before it keeps one.

   THE BOXES ARE THE GEOMETRY, plus ten centimetres. The first version of this test was ONE box, 5.8 m by 4.2 m and
   unbounded below (`x -4.85..0.95, z -2.85..1.35, y < 3.35`) -- "the geometry plus a metre" written from memory rather
   than from the box() calls further down this file, and a metre and a half too big on every side. The actor's own
   standing marks, (-0.62,-1.75) and (0.78,-1.90), are inside it, so every camera that framed him was "in the stand",
   and the guard that was supposed to walk the eye clear had nowhere clear to walk to. Measured on ./toon: the eye sat
   0.27-0.39 m from the subject's head in 9 of the 15 shots. A collision box that contains the subject cannot be asked
   whether the subject is behind scenery. These are the boxes the draw calls below use. */
static int in_box(float x, float y, float z, float x0, float x1, float y0, float y1, float z0, float z1)
{
    return x > x0 && x < x1 && y > y0 && y < y1 && z > z0 && z < z1;
}

int film_set_stand_blocks(int set, float x, float y, float z)
{
    /* THE STAND IS IN ONE SET. This test used to take a point and no set, so a rail, woods or workshop camera near
       (-2, 0.6, -0.8) was "inside the stand" that is not drawn there -- the same class of mistake as the oversized
       box: a test that answers a question about geometry nobody rendered. */
    if (set != WU_SET_CITY || !g_stand_on) return 0;
    const float m = 0.10f;   /* clearance: the camera is not blocked by a wall it is beside */
    /* the counter body: centre (-1.95, 0.63, -0.78), size (1.42, 0.98, 0.62) */
    if (in_box(x, y, z, -2.66f - m, -1.24f + m, 0.14f - m, 1.12f + m, -1.09f - m, -0.47f + m)) return 1;
    /* the canopy and its white stripe: centre (-1.95, 2.15, -0.74), size (1.78, 0.09, 0.98) */
    if (in_box(x, y, z, -2.84f - m, -1.06f + m, 2.105f - m, 2.195f + m, -1.23f - m, -0.25f + m)) return 1;
    /* the two posts: 0.07 square, y 0.09..2.07, at x -2.52 and -1.38 */
    if (in_box(x, y, z, -2.555f - m, -2.485f + m, 0.09f - m, 2.07f + m, -1.055f - m, -0.985f + m)) return 1;
    if (in_box(x, y, z, -1.415f - m, -1.345f + m, 0.09f - m, 2.07f + m, -1.055f - m, -0.985f + m)) return 1;
    /* PARKED CARS ARE OCCLUDERS TOO. Shot 17 put the eye INSIDE the red car at (-3.4, -12.4): the frame filled with a red body
       and a grey wheel, with the lead's shins visible past it. This test only ever knew about the hot dog stand, and a camera
       guard that knows one occluder is a guard that lets the camera into every other one. The three parked cars are constant
       geometry -- 1.78 x 4.20 x 1.52, axis-aligned -- so they belong here, not in a per-shot special case. */
    {
        static const float carx[3] = { -11.8f, -3.4f, 9.4f };
        static const float carz[3] = {  -4.6f, -12.4f, -6.2f };
        for (int ci = 0; ci < 3; ++ci)
            if (in_box(x, y, z, carx[ci] - 0.99f, carx[ci] + 0.99f, 0.0f, 1.62f, carz[ci] - 2.20f, carz[ci] + 2.20f)) return 1;
    }
    return 0;
}
void film_set_cover(int on) { g_cover_on = on; }
void film_set_signmode(int m) { g_signmode = m; }
void film_set_hydrant(int body, int cap) { g_hy_body = body & 3; g_hy_cap = cap & 3; }
void film_set_centre(int mode) { g_centre = mode & 3; }
void film_set_crosswalk(int on, int beacon) { g_crosswalk = on; g_beacon = beacon; }
void film_set_bus(int mode) { g_bus = mode & 3; }

/* THE PROP'S PLACE COMES FROM THE SHOT. The builder used to carry (-6.50,-4.60) inside its own body, so a document
   could switch the bus on and see no change on camera: the vehicle was always parked at one spot, framed or not. */
/* SEVEN METRES BEHIND THE MEN IS STILL IN FRONT OF THE CAMERA when the lens pans. At (-6.50, -4.60) the bus filled the
   upper half of the walking shot as an orange wall with a destination strip - WU_NO_BUS proved it by clearing the frame
   completely - because a camera that pans to hold a walking actor sweeps the background behind him. Pushed back and out to
   (-11.0, -7.5): still a bus at a stop, no longer a wall two metres behind the pavement. */
static float g_bus_x = -11.00f, g_bus_z = -7.50f;
void film_set_bus_place(float x, float z) { g_bus_x = x; g_bus_z = z; }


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
    /* DARKENED, BECAUSE THE SIGN WAS WINNING THE EYE. Critic 3: the first thing a viewer looks at in frame 600 was the
       saturated green plate, not the face -- a background element brighter than the subject. The texture is unchanged; the
       quad is tinted to 0.70/0.76/0.72, which drops it a quarter in value and pulls the saturation back, so the sign still
       reads as a street sign and the face gets the first look. */
    const float plate_tint[3] = { 0.70f, 0.76f, 0.72f };
    tex_quad_uv(f, cam, &s->st_tex2, q, v3(0, 0, front ? 1.0f : -1.0f), plate_tint, 1, 0, 0, 1.0f, 1.0f);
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
                         float za, float zb, float y, int nx, int nz, float dv, int line)
{
    /* dv IS THE PAVEMENT'S GRAIN AND IT USED TO BE DEAD. This leaf took a repeat argument and then threw it away -
       `(void)dv; the step is authored by the caller's grid` - while the UV below hardcoded 0.25 for every tile of every
       ground in the film. Two caller-side changes to that argument therefore did nothing at all, which is exactly what two
       byte-identical renders said, and the hardcoded 0.25 is the paving lattice: 0.25 UV over an 8-texel road texture is
       one texel per half metre, and at that magnification the grain reads as a grid of joints. Honouring the argument makes
       the repeat a property of the surface instead of a fact about this function, and lets the near pavement be finer than
       the far one without a second copy of the leaf. */
    /* THE GROUND HAD NO ADDRESS. Four colour edits went nowhere because this pass emits through tex_quad_uv, which the
       bq draw log never saw, so the plane the whole film stands on could not be named in a frame. Now it says who it is. */
    if (getenv("WU_DRAW_LOG"))
        fprintf(stderr, "ground %d tint %.3f %.3f %.3f  x %g..%g z %g..%g y %g n %dx%d\n",
                line, tint[0], tint[1], tint[2], xa, xb, za, zb, y, nx, nz);
    int px = 0;
    for (int iz = 0; iz < nz; ++iz) {
        float z0 = za + (zb - za) * (float)iz / (float)nz;
        float z1 = za + (zb - za) * (float)(iz + 1) / (float)nz;
        for (int ix = 0; ix < nx; ++ix) {
            float x0 = xa + (xb - xa) * (float)ix / (float)nx;
            float x1 = xa + (xb - xa) * (float)(ix + 1) / (float)nx;
            /* OVERLAP, DO NOT ABUT. These tiles meet edge to edge at one height, and two quads that abut rasterise a
               hairline gap along every shared edge - which draws the pavement as a grid of squares the size of the tile,
               about 1.7 m here. It is not the texture and not the UV: it is the join. Growing each tile 1.5 cm past its
               neighbour closes the seam, and because both tiles sample the same material at the same height the overlap
               is invisible where they share pixels. */
            /* 1.5 cm WAS NOT ENOUGH. The tile overlap was tried at 15 mm and the dark lines survived on a flat magenta
               pavement, which is the proof that they are the ROAD showing through the joins rather than anything in the
               material: with the walk tinted magenta the surface went magenta and the lines stayed dark. At this tile size
               a 15 mm lap is under one per cent of the gap's visible width once perspective spreads it, so the lap is now
               5 cm - still invisible where two tiles share pixels, and wide enough that no seam survives it. */
            /* THE LAP WENT THE WRONG WAY DOWN Z, AND THAT IS THE SKY THROUGH THE PAVEMENT. This call runs za 7.20 to
               zb -1.60 - z DECREASING - while the quad added +0.05 to z1 unconditionally, so on this axis the "overlap"
               SUBTRACTED five centimetres from every tile and opened a 5 cm hole along every row boundary instead of
               closing one. Through those holes the frame's clear colour shows, which is why the bands of sky in the paving
               are the exact colour of the sky, why they are perfect rows parallel to the horizon, and why every albedo
               probe read pavement: there is no surface there at all. It also explains the note above - 15 mm and then
               5 cm of lap "changed nothing" because each one made the gaps wider while looking like a fix. */
            float zlap = (zb >= za) ? 0.05f : -0.05f;
            V3 q[4] = { v3(x0, y, z0), v3(x1 + 0.05f, y, z0), v3(x1 + 0.05f, y, z1 + zlap), v3(x0, y, z1 + zlap) };
            /* ROAD MATERIAL, not the room's floor. `tint` has always been an asphalt colour, but it was multiplying a
               BROWN WOOD material, and brown x asphalt-grey is tan -- the dirt field every city shot stood on. */
            /* TESTED AND REVERTED: sampling a flat white tile here did not remove the lavender patch at the actors'
               feet (so the ground texture is not its source) and it turned the pavement cream by dropping the material
               that darkens it. The road_tex stays; the patch lives in the cast. */
            /* THE GRID WAS A UV RESET, NOT A SEAM. tex_quad_uv takes u0/v0 and this call passed 0,0 for every tile, so each
               tile restarted the texture at its own corner and the grain pattern jumped along every boundary - a grid the
               size of the tile, about 1.7 m, drawn by the texture rather than by the geometry. (Overlapping the tiles by
               1.5 cm first changed nothing, which is what proved the join was not the cause.) The origin now comes from the
               tile's WORLD position, so the texture runs continuously across the whole pavement and the only thing repeating
               is the material itself. */
            int got = tex_quad_uv(f, cam, &s->road_tex, q, v3(0, 1, 0), tint, 1,
                                  x0 * dv, z0 * dv, (x1 - x0) * dv, (z1 - z0) * dv);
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


void film_street_city(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                       float local, const Mesh *extra, V3 extra_pos)
{
    film_street_crowd_lead(extra_pos);   /* the crowd's clearance test runs in film_street_crowd.c */
    if (getenv("WU_CITYDBG")) fprintf(stderr, "citydbg ENTER set %d local %.2f\n", (int)shot->set, (double)local);
    /* MAIN STREET. The reference's street is the film's whole world, so it has to survive being shot from six
       different angles: a road that recedes, a sidewalk with a step you can see, glass towers with a window
       grid, a legible street sign, a stand, a traffic light, and a car that keeps passing. Everything is the
       floor tile or the wall tile under a tint — no new art, one new set. */
    /* Albedo is in LINEAR units against a daylight rig that delivers ~8 units of irradiance to an upward face, so
       0.12 asphalt rendered at 240/255 (white). 0.017 renders at ~90 — the value a sunlit road actually reads.
       This is why every city frame looked washed: the palette was calibrated for the interior rig. */
    /* (there was an `asphalt` constant here; the compiler warned it was unused, and it was: the road is the generic
       strip pass, not this file. Deleting it rather than leaving a plausible-looking albedo that does nothing.) */
    /* WARM, not neutral. The pavement is the largest surface in these shots and it was (0.30, 0.295, 0.285): a chroma of
       0.05, which is a grey card. The alphas of the reference films are not grey -- the concrete in them carries a warm
       cast and the sky a cool one, and that split is most of what makes the palette read at all. 0.31/0.29/0.235 is 0.24
       chroma at the same luminance. */
    /* CONCRETE, not warm tan. The pavement material is grey asphalt now, and a warm 0.31 tint multiplied it into the olive
       mud that covered the bottom half of every city frame -- the ground was not dark, it was the wrong colour entirely.
       Pavement is a neutral surface; the sunlight supplies the warmth. */
    /* COOL, not neutral. The key light is warm, so a neutral 0.52 grey renders as the beige field that filled the bottom
       of every city frame -- the surface was never the wrong material by then, it was the right material under a warm
       sun with nothing to push it back to grey. A cool tint cancels the light's warmth and lands on asphalt. */
    /* CONCRETE, NOT BLUE. 0.30/0.32/0.38 is a strongly cool tint; on a surface that now actually covers the standing line
       it read as pale blue flagstone. Near-neutral, a touch warm, darker than the sky it used to be confused with. */
    const float walk[3]    = { 0.345f, 0.335f, 0.305f };   /* 0.95 was TRIED against the dark ground and changed nothing:
                                                           this tint does not reach the pixels a mid shot stands on, so the
                                                           ground there is drawn by film_street.c's own 18 m of road and
                                                           pavement (film_sets.c says the street sets draw their own). */   /* was 0.30: at 0.68 exposure a sunlit pavement
                                                          rendered at 240/255 and read as a white field */
    const float glass[3]   = { 0.30f, 0.44f, 0.62f };
    const float white[3]   = { 0.92f, 0.92f, 0.88f };
    const float yellow[3]  = { 0.96f, 0.80f, 0.24f };
    const float u4 = 0.25f;
    film_street_sky(f, cam, &s->floor_tex);   /* the clouds live in film_street_sky.c */

    /* ONE PLANE UNDER THE WHOLE STREET. The generic ground strips reach 14 m from the camera and the set is now a
       corridor closed on both sides (the near row at z 17.5), so the ground between the road and that row was outside
       every strip and rendered as sky -- a man walking on light blue water, seen in one frame of eleven and in nothing
       the gates print. 70 x 70 m at y 0.004 sits under the road (0.01) and the pavements and only shows where nothing
       else was drawn. */
    {
        /* IN TILES, for the reason the road is: one 70 x 70 m quad seen from a camera whose eye is over it projects a
           triangle with the eye plane through it and the rasteriser rejects it WHOLE, so the first version of this
           plane drew nothing at all and the ground stayed sky. 10 m tiles keep every projected triangle big. */
        const float pt[3] = { 0.26f, 0.27f, 0.31f };
        for (float gz = -35.0f; gz < 35.0f; gz += 10.0f)
            for (float gx = -35.0f; gx < 35.0f; gx += 10.0f) {
                V3 g[4] = { v3(gx, 0.004f, gz), v3(gx + 10.0f, 0.004f, gz),
                            v3(gx + 10.0f, 0.004f, gz + 10.0f), v3(gx, 0.004f, gz + 10.0f) };
                /* THE PAVEMENT QUAD IS NEUTRAL, AND THAT IS THE MEASURED FACT. Rendering this call three ways - the
                   room's board texture at 2 repeats, the same at 1 repeat, and the road's asphalt at 6 - gives the same
                   crop size to the byte, so whatever this call draws is not visible in the street shot at all. A magenta
                   probe on floor_px then settled where the lattice DOES come from: the paving stayed brown and the joint
                   lines turned magenta, so floor_tex paints the grid and this quad does not. Left on the road texture
                   because it is the honest material for a pavement; the neutral result is recorded so the next pass does
                   not spend three builds rediscovering it. */
                if (!getenv("WU_NO_GQUAD")) tex_quad_uv(f, cam, &s->road_tex, g, v3(0, 1, 0), pt, 1, 0, 0, 6.0f, 6.0f);
                /* THREE PROBES, THREE IDENTICAL FRAMES. This quad as asphalt, the kerb below, and the centre dash were each
                   tinted magenta in turn and each came back at 136330, so none of them is the paving seen in the street
                   shot. The one probe that MOVED was floor_px itself: the paving stayed brown and thin bright lines turned
                   magenta, and the only floor_tex users left in this file are the lamp post and its head at :414-423, which
                   a bottom-third crop cannot show.
                   What that leaves: the paving comes from the ground STRIPS in film_sets.c - asphalt tint 0.26,0.27,0.31
                   over road_tex, an 8x8 grain stretched across 10 m quads. That is 1.25 m per texel, exactly the size of
                   the squares on screen, so the grid is a MAGNIFIED TEXTURE and not a seam or a tessellation. Tint
                   road_tex's own pixels next, not a material that borrows it. */
            }
    }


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

    /* THE ENDS OF THE STREET. Closing the far side and the near side still left the two ends open, so a lens looking
       down the street axis (the SIDE beats again) framed a lead on a large paved lot with sky where a city block should
       be -- the second thing eleven looked-at frames found and no gate prints. Three blocks at each end, fronts facing
       the street, so every azimuth inside +-130 degrees now ends on a building instead of a horizon. */
    {
    static const float end_facade[3][3] = { { 0.46f, 0.38f, 0.36f }, { 0.52f, 0.48f, 0.40f }, { 0.38f, 0.36f, 0.40f } };
    for (int e = 0; e < 2; ++e) {
        float ex = e ? 31.0f : -31.0f, nx = e ? -1.0f : 1.0f;
        for (int k = 0; k < 3; ++k) {
            float z0 = -15.0f + 10.0f * (float)k, w = 9.0f, h = (float)(9 + ((k * 7 + e * 3) % 4));
            const float *fc = end_facade[(k + e) % 3];
            V3 front[4] = { v3(ex, 0, z0), v3(ex, 0, z0 + w), v3(ex, h, z0 + w), v3(ex, h, z0) };
            tex_quad_uv(f, cam, &s->wall_tex, front, v3(nx, 0, 0), fc, 0, 0, 0, w * u4, h * u4);
            /* A face with no window rows is a colour field, not a building: the first version of these blocks was one
               9 x 11 m flat blue plane filling a third of the frame, which is what looking at the frame said and what
               a "blocks exist" check would have called closed. Same window and trim recipe as the terrace. */
            for (int row = 0; row < 3; ++row) {
                float wy = 2.3f + 2.1f * (float)row, wh = 1.25f, ww2 = 1.2f;
                if (wy + wh > h - 0.6f) break;
                for (int col = 0; col < 4; ++col) {
                    float wz = z0 + 1.15f + 2.15f * (float)col;
                    V3 win[4] = { v3(ex + nx * 0.04f, wy, wz), v3(ex + nx * 0.04f, wy, wz + ww2),
                                  v3(ex + nx * 0.04f, wy + wh, wz + ww2), v3(ex + nx * 0.04f, wy + wh, wz) };
                    tex_quad_uv(f, cam, &s->wall_tex, win, v3(nx, 0, 0), glass, 0, 0, 0, 1.0f, 1.0f);
                }
            }
            V3 lid[4] = { v3(ex, h, z0), v3(ex, h, z0 + w), v3(ex - nx * 4.0f, h, z0 + w), v3(ex - nx * 4.0f, h, z0) };
            tex_quad_uv(f, cam, &s->wall_tex, lid, v3(0, 1, 0), (const float[3]){ 0.22f, 0.24f, 0.28f }, 0, 0, 0, w * u4, 1.0f);
        }
    }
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
    /* THE ROAD WAS BEHIND THE CAMERA. This counted zero for the whole film because the road, its kerb and its gutter were
       all built at z +7.28 and +7.52 - that is 3.2 m IN FRONT of a lens standing at z 10.53, on the near side of the
       pavement, so the only thing beyond the two men at z 2.72 was empty clear colour. A bus stop with no road is a
       bench, and that is why every street frame read as a plaza. The road now lies on the far side of the men, z -1.60 to
       -16, at the height the far pavement sits at, so there is road in the shot the bus arrives on and a surface under the
       kerb they wait at. Tint is darker than the pavement on purpose: the two surfaces have to separate or the edge reads
       as one plane with a line drawn on it. */
    const float asphalt[3] = { 0.30f, 0.31f, 0.34f };
    /* 5x3 WAS A TEST AND IT IS BACK TO 12x8. Changing the road's tile count left frame 30 BYTE-IDENTICAL (170550), which
       proves the road is not in that crop - so the near ground under the two men is drawn by something else in this file
       even though WU_NO_SET does change the frame. The road's own count is a real property: 12x8 over 24x16 m is 2 m
       tiles, the size a road is laid in. */
    int road_px = street_ground(f, cam, s, asphalt, -12.0f, 12.0f, -1.60f, -16.0f, 0.02f, 12, 8, 2.0f, __LINE__);
    /* the near pavement starts at the camera, not behind it: a row that straddles the eye plane is rejected whole and
       takes the entire pavement with it */
    float nz0 = cam->eye.z + 0.60f > 3.20f ? 3.20f : cam->eye.z + 0.60f;
    /* THE CAST STOOD ON A HOLE. This pavement spanned z -1.6..-0.5 while the two-hander is played at z = 2.72, so every
       pixel under both men was the sky's clear colour (219,255,255 at the feet and at the zenith, identical) - the "pale
       ice ground" chased through four tint constants was not a tint, it was nothing at all. The walk now runs out to the
       kerb where the men actually stand. */
    if (getenv("WU_CITYDBG")) fprintf(stderr, "citydbg AT-WALK before ground\n");
    {
        static const uint8_t kw[3] = { 255, 255, 255 };
        static const Tex kwhite = { kw, 1, 1 };
        /* THE KERB. A 9 cm upstand at this distance is three pixels and vanished; the magenta test at 0.60 tall drew
           plainly, so the edge of the street had to be built at a size the lens can actually see. Concrete upstand
           0.17 m proud, a darker gutter strip in front of it, and the road beyond - the first edge this pavement has
           had, which is why every earlier frame read as figures standing on an endless plane. */
        const float kerb[3] = { 0.315f, 0.310f, 0.300f };
        const float gut[3]  = { 0.175f, 0.172f, 0.166f };
        film_street_box_quads(f, cam, &kwhite, v3(0.0f, 0.085f, 7.28f), v3(24.0f, 0.17f, 0.22f), kerb, 0);
        film_street_box_quads(f, cam, &kwhite, v3(0.0f, 0.020f, 7.52f), v3(24.0f, 0.04f, 0.28f), gut, 0);
    }
    /* THE NEAR PAVEMENT, AND THE 0.06 WAS A METRE PER TEXEL. This call is the ground the two-hander stands on - the walk at
       :410 is a far strip twenty metres behind and is not in shot, which is why editing that one's repeat changed nothing.
       Here a 0.06 UV over a 16-texel floor texture puts roughly one texel per metre, and at that magnification the seam
       rows in floor_px read as a grid of paving joints a metre apart, which is the lattice in every street wide. 0.5 gives
       a repeat every two metres and a texel near twelve centimetres, so the same texture reads as aggregate instead of as
       graph paper. */
    /* dv 0.0 ENDED THE TEXTURE HUNT, and the answer was in the NEXT paragraph the whole time. The lines are PAVING
       JOINTS, drawn on purpose twelve lines below this call so the largest, emptiest area in the frame carries a unit the
       eye can measure the figures against. They survived every elimination because they were never a fault: not the
       texture, not the joins between tiles, not the UV origin, not the shadow map, not the planar pass, not the
       tessellation, not the road, not the props, not the crowd, not the crosswalk - each test was correct and each
       returned the same frame for the honest reason that the feature is deliberate. LESSON: before bisecting a feature,
       read the drawing code that comes AFTER the call being edited. Half a session went to a grid that was designed. */
    int walk_px = street_ground(f, cam, s, walk, -12.0f, 12.0f, 7.20f, -1.60f, 0.22f, 14, 7, 2.0f, __LINE__);
    /* PAVING JOINTS. The pavement is one 4 m texture tile stretched over 24 x 3 m, so at 540 px it renders as a single flat
       lavender field with no scale cue at all -- the largest area in the frame and the emptiest. Slab joints every 1.2 m give
       the surface a unit the eye can measure the figures against, which is the same job the window grid does on the facades. */
    {
        /* LIGHTER AND THINNER. At 0.20 against a 0.30 pavement the joints were a 1:1.5 step, and the lines that run away
           from the lens converge at grazing angles -- 21 of them in the foreground read as scratches drawn on the ground, not
           as slabs. 0.255 is a shade under the pavement, which is what a joint in a wet slab actually is, and 0.022 wide
           instead of 0.030 keeps the ones that survive perspective from becoming hard dark bars. */
        /* THE JOINT WAS BLUER THAN THE PAVEMENT, WHICH IS WHY IT READ AS TAPE. 0.255/0.275/0.325 runs blue-up while the
           walk tint is 0.345/0.335/0.305, warm - so every joint was a cold line laid on a warm surface, and at phone size the
           eye reads that as something painted on rather than a gap between slabs. A joint is the SLAB, darker: this is the
           walk tint at 74 %, which keeps whatever warmth the pavement has and cannot drift from it again. */
        const float joint[3] = { walk[0] * 0.74f, walk[1] * 0.74f, walk[2] * 0.74f };
        /* THE JOINTS ONLY COVERED A BAND. They ran from z -1.85 to +0.3 while the pavement reaches z 3.2, so the bottom
           third of frame -- the largest empty area in every shot -- was the un-jointed near field. Joints now run the whole
           depth the pavement occupies, which is what gives the foreground its scale. */
        for (int i = -10; i <= 10; ++i) {
            float jx = (float)i * 1.2f;
            film_street_box_quads(f, cam, &s->floor_tex, v3(jx, 0.2225f, 0.70f), v3(0.022f, 0.002f, 5.00f), joint, 1);
        }
        for (int k = 0; k < 5; ++k) {
            float jz = -1.60f + (float)k * 1.20f;
            film_street_box_quads(f, cam, &s->floor_tex, v3(0.0f, 0.2226f, jz), v3(24.0f, 0.002f, 0.022f), joint, 1);
        }
        /* and a kerb along the pavement edge, so the near field has one strong leading line instead of a grey field */
        film_street_box_quads(f, cam, &s->floor_tex, v3(0.0f, 0.245f, -1.66f), v3(24.0f, 0.055f, 0.16f),
                              /* THE GUTTER WAS THE LAST BLUE LINE. 0.42/0.42/0.44 is blue-up against a warm pavement, so the
                                 one horizontal line in the foreground read as cool tape while the joints around it had
                                 already been made warm. Kerb stone is the pavement's own stone, lighter: 1.22x the walk
                                 tint keeps the warmth and cannot drift from the surface it borders. */
                              (const float[3]){ walk[0] * 1.22f, walk[1] * 1.22f, walk[2] * 1.22f }, 1);
    }
    V3 curb[4] = { v3(-12, 0.00f, -1.60f), v3(12, 0.00f, -1.60f), v3(12, 0.14f, -1.60f), v3(-12, 0.14f, -1.60f) };
    /* Same rule one surface over: the kerb face is the pavement's stone again, lighter still at 1.33x, instead of a
       typed 0.46/0.45/0.43 that happened to be near it. */
    tex_quad_uv(f, cam, &s->floor_tex, curb, v3(0, 0, 1),
                /* 1.33 MADE THE KERB GLOW. In sunlight a light strip reads as kerb stone; on the shaded side of the
                   same street the identical value reads as neon - and with a blue fill on it, as CYAN neon. The strip is 24 m
                   long, so it is the loudest line in every wide shot. The kerb is the pavement's stone a little lighter: 1.12
                   is enough to separate it from the slabs and not enough to out-shine the men standing on it. */
                (const float[3]){ walk[0] * 1.12f, walk[1] * 1.12f, walk[2] * 1.12f }, 1, 0, 0, 9.0f, 0.2f);
    /* 0.25 BACK, AND THE ROAD IS THE STORY HERE. WU_ROAD_DEBUG on frame 30 prints
       "road 0/96  walkN 20/48  eye=(-0.16,2.19,10.53)": NOT ONE of the road's 96 tiles is drawn, so every square metre
       of ground in a street shot is pavement, and the lattice is that pavement's tile. Changing this repeat to 2.0 was
       tried and built and came back byte-identical (136330), which means the walk is not in that crop either, which
       means the counter is the only instrument that has told the truth in this whole pass. The road drawing zero tiles
       is a bigger fault than the pattern on the paving and it explains why the street reads as a plaza. */
    street_ground(f, cam, s, walk, -12.0f, 12.0f, -20.0f, -22.0f, 0.14f, 8, 4, 0.25f, __LINE__);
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
    if (!getenv("WU_NO_CROSS")) film_street_crossing(f, cam, s, g_crosswalk, g_beacon);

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
    /* THE CANOPY WAS AT 1.24 m. That is chest height on a standing figure, so the yellow stripe hung across the actor's
       face from any camera between it and the subject, and it filled the lens when the derived framing pulled the eye to
       z = -0.04 (inside the canopy's own box). A canopy is a roof: 2.15 m clears a 2.11 m figure with 4 cm to spare, and
       the posts grow to reach it. */
    film_street_box_quads(f, cam, &s->floor_tex, v3(-1.95f, 2.15f, -0.74f), v3(1.78f, 0.09f, 0.98f), yellow, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(-1.95f, 2.06f, -0.74f), v3(1.62f, 0.12f, 0.86f), white, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(-2.52f, 1.08f, -1.02f), v3(0.07f, 1.98f, 0.07f), steel, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(-1.38f, 1.08f, -1.02f), v3(0.07f, 1.98f, 0.07f), steel, 1);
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
    if (getenv("WU_NO_BUS") == NULL) film_street_bus(f, cam, s, g_bus, g_bus_x, g_bus_z);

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
    /* THE BIN, WITH A LID, A BASE AND A CONTACT PATCH. It was one 1.0 x 1.72 x 1.0 box -- taller and wider than a person's
       shoulders at this camera -- and read as a shipping container standing in the lane. The probe named it: albedo 24 38 30
       at world (-5.59, 0.68, -0.90), which is this line and not the lamp-post bin in the dress module, where I had just
       added a lid for nothing. Body 0.86 wide, lid proud of it, dark plinth, shadow on the pavement. */
    film_street_box_quads(f, cam, &s->floor_tex, v3(-5.60f, 0.58f, -1.15f), v3(0.40f, 0.78f, 0.40f), (const float[3]){ 0.18f, 0.30f, 0.22f }, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(-5.60f, 1.40f, -1.15f), v3(0.45f, 0.06f, 0.45f), (const float[3]){ 0.12f, 0.21f, 0.16f }, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(-5.60f, 0.06f, -1.15f), v3(0.36f, 0.06f, 0.36f), (const float[3]){ 0.10f, 0.11f, 0.10f }, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(-5.60f, 0.232f, -1.15f), v3(0.62f, 0.004f, 0.62f), (const float[3]){ 0.10f, 0.095f, 0.09f }, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(3.02f, 0.42f, -1.12f), v3(0.24f, 0.52f, 0.24f), HY_BODY[g_hy_body], 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(3.02f, 0.70f, -1.12f), v3(0.30f, 0.08f, 0.30f), HY_CAP[g_hy_cap], 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(-4.62f, 0.52f, -1.40f), v3(1.30f, 0.09f, 0.44f), (const float[3]){ 0.50f, 0.34f, 0.22f }, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(-5.10f, 0.30f, -1.40f), v3(0.09f, 0.45f, 0.40f), (const float[3]){ 0.34f, 0.22f, 0.14f }, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(-4.14f, 0.30f, -1.40f), v3(0.09f, 0.45f, 0.40f), (const float[3]){ 0.34f, 0.22f, 0.14f }, 1);

    /* THE SIDEWALK ITSELF. Citizens were raised to 0.22 to stand on the pavement, but the pavement was only a paint pass --
       no slab, no kerb -- so they read as hovering 22 cm above the road. This is the geometry that makes the step real. */
    /* ...and it must sit BEHIND the walking line. Centred at -1.35 with a 3.3 m depth, its front edge reached z=+0.30 --
       in front of citizens standing at z=-0.95 -- so a 22 cm kerb cut across every pair of legs at the knee and the whole
       crowd read as hovering. The step belongs behind them: z -4.0..-1.6, which is still a pavement and no longer a wall. */
    film_street_box_quads(f, cam, &s->wall_tex, v3(0.0f, 0.11f, -2.80f), v3(24.0f, 0.22f, 2.40f),
                          (const float[3]){ 0.46f, 0.45f, 0.43f }, 1);

    /* the sidewalk top is 0.22; every citizen stands on it rather than inside it */
    /* 0.14, the height of the highest ground pass that actually gets drawn. At 0.22 the citizens stood on a slab that the
       near ground strips cover, so every one of them hovered 8 cm with a shadow band under the feet -- which reads, in a
       still, as legs ending in mid-air. */
    /* 0.22 IS THE WALK SURFACE. street_ground is called with h=0.22 for the near pavement, so feet placed at y=0 were
       22 cm UNDER it -- the legs were not hovering, they were cut off at the knee by the ground plane, which looks exactly
       like hovering in a still. */
    const float GY = 0.22f;
    film_street_crowd(f, cam, &s->wall_tex, local, GY);   /* crowd, walkers, bench: film_street_crowd.c */

    /* WINDOWS WITH A FLOOR LINE. Pale panels on a bare facade read as rectangles floating on a slab: they had no
       structure to belong to. A spandrel band under each row ties them into storeys, and the glass is now dark with a
       lit frame, which is what makes it read as glass rather than as paint. */
    for (int row = 0; row < 6; ++row) {
        float ybase = 1.4f + 1.55f * (float)row;
        V3 band[4] = { v3(-13.72f, ybase - 0.20f, -27.84f), v3(-10.28f, ybase - 0.20f, -27.84f),
                       v3(-10.28f, ybase - 0.04f, -27.84f), v3(-13.72f, ybase - 0.04f, -27.84f) };
        tex_quad_emit(f, cam, &s->floor_tex, band, v3(0, 0, 1), (const float[3]){ 0.42f, 0.40f, 0.37f }, 1);
        for (int col = 0; col < 6; ++col) {
            float x = -13.6f + 0.52f * (float)col, y = ybase;
            V3 fr[4] = { v3(x - 0.05f, y - 0.05f, -27.85f), v3(x + 0.39f, y - 0.05f, -27.85f),
                         v3(x + 0.39f, y + 1.00f, -27.85f), v3(x - 0.05f, y + 1.00f, -27.85f) };
            tex_quad_emit(f, cam, &s->floor_tex, fr, v3(0, 0, 1), (const float[3]){ 0.62f, 0.62f, 0.60f }, 1);
            V3 w[4] = { v3(x, y, -27.86f), v3(x + 0.34f, y, -27.86f), v3(x + 0.34f, y + 0.95f, -27.86f), v3(x, y + 0.95f, -27.86f) };
            tex_quad_emit(f, cam, &s->floor_tex, w, v3(0, 0, 1), (const float[3]){ 0.16f, 0.21f, 0.28f }, 1);
        }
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
        /* SOFT EDGES, BUT ONLY 2.5 CM OF THEM. A PCF radius on this map used to turn flat box faces into a screen-door
           checkerboard, so it was pinned to 0 and every shadow in the film became a stencil -- the cap's shadow on the chest
           was a hard-edged rectangle that read as a shirt panel. The radius is world-space: the map is 1024 over 14 m, so
           one texel is 13.7 mm and 0.025 m is less than two texels. Enough to break the stencil, too little to open the
           gaps that made the checkerboard. Trial, not settled: frames 100, 600 and 1300 are the check. */
        f->shadow.pcf = 4;
        f->shadow.pcf_texels = 1.5f;
        f->shadow_radius = 0.025f;
        shadow_build(f, &sh, f->lights[0], v3(0.0f, 1.2f, 0.0f), 1024, 14.0f, 0.090f);   /* bias is NOT the chest band: 0.130 changed nothing, and the band survives a sun at 96 degrees of
                elevation, so it is not a shadow at all -- sampling a column of the shirt shows the toon ramp stepping
                230 -> 188 -> 167 -> 100 in four flat bands. That is the shading ramp quantising across the rounded box's
                front face, not a defect to fix with bias.
                0.300 was TRIED for the dark ground and put back: the theory was that a plane seen at a grazing angle
                shadows itself, and raising the bias 0.090 -> 0.300 changed the frame not at all -- the ground stayed
                (60,66,96) in the same pixels. Bias is not what is eating the ground; the ambient/AO/albedo chain is,
                and that is the next thing to chase. Recorded because a plausible theory that was tested and did
                nothing is worth more than the same theory tested again next run. */
        node_free(sh.root);
    } else if (sh.root) {
        node_free(sh.root);
    }
}
