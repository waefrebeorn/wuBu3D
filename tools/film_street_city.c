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

/* A background citizen: six boxes and a face plate. Not rigged, not animated — a crowd in this renderer is set
   dressing, and the film's eight NPCs have to be visible in a wide or the line is a lie. */
static V3 g_lead_pos;
static int g_lead_on;

static void npc_at(Frame *f, Cam *cam, const Tex *t, float x, float z, float yaw, const float shirt[3], float gy, float walk_ph)
{
    /* CLEARANCE AROUND THE LEAD. Crowd figures were placed at fixed coordinates, so a shoulder drawn at x -2.6 could stand
       inside the person the shot is about -- the clipping the user named at the start of this session. Any citizen within
       1.55 m of the lead is not drawn: a crowd is a background, and a background that intersects the subject is a bug. */
    if (g_lead_on && fabsf(x - g_lead_pos.x) < 1.55f && fabsf(z - g_lead_pos.z) < 1.55f) return;
    /* FACE THE LENS. The same bug the lead had: an NPC placed with its yaw turned away renders the back of a blank skull, and
       from the camera that is a faceless slab -- the grey mannequin at frame right. A citizen whose facing disagrees with the
       direction to the eye by more than a right angle is turned to face the camera. */
    {
        float fx = sinf(yaw), fz = cosf(yaw);
        float dx = cam->eye.x - x, dz = cam->eye.z - z;
        if (fx * dx + fz * dz < 0.0f) yaw = atan2f(dx, dz);
    }
    float cy = cosf(yaw), sy = sinf(yaw);
    #define NP(ox, oy, oz, sx, sy2, sz, tint) do { \
        float wx = x + (ox) * cy + (oz) * sy; \
        float wz = z - (ox) * sy + (oz) * cy; \
        film_street_box_quads(f, cam, t, v3(wx, (oy), wz), v3((sx), (sy2), (sz)), (tint), 1); \
    } while (0)
    const float skin[3] = { 0.72f, 0.58f, 0.44f };
    const float dark[3] = { 0.16f, 0.16f, 0.18f };
    /* WHITE EYES WITH PUPILS, because dark eyes disappear. On the shadow side of the face the key light falls off and a
       0.16 grey box against 0.72 skin drops to the same value -- the left eye and brow simply were not there at crowd
       distance. A white sclera keeps its value in shadow and gives the pupil something to sit on. Same construction as the
       hero in film_cast_body.c, so the crowd and the lead finally look like the same species. */
    const float sclera[3] = { 0.93f, 0.91f, 0.87f };
    const float pupil[3]  = { 0.10f, 0.09f, 0.10f };
    /* CONTACT. A figure with no shadow under it reads as hovering no matter how exactly its feet meet the ground, and that
       is what every citizen did -- they were drawn without one. Tight dark blob, flat on the surface, 0.006 above it so it
       cannot z-fight the road. */
    film_street_box_quads(f, cam, t, v3(x, 0.226f, z), v3(0.72f, 0.004f, 0.72f), (const float[3]){ 0.10f, 0.095f, 0.09f }, 1);
    /* PROPORTIONS. Measured against the figure, not against my taste: at 0.40 the head was 21% of a 1.88 m body, which is
       why every citizen read as a bobblehead -- real adult head height is 13-14%. Head 0.30 (17% including hair), legs up
       from 0.84 to 0.92, torso narrowed 0.62 -> 0.58. Same silhouette, believable body. */
    /* THE LEG SWING IS THE WHOLE DIFFERENCE between a citizen standing and a citizen walking, and at crowd distance it is the
       only part of a walk you can see: 0.17 m of alternating offset along the facing axis. walk_ph 0 is a stand, so every
       existing caller is unchanged. Without it a translated figure slides, which is worse than a static one. */
    const float sw = sinf(walk_ph) * 0.17f;
    NP(-0.080f, 0.46f,  sw, 0.12f, 0.92f, 0.20f, dark);          /* two legs */
    NP( 0.080f, 0.46f, -sw, 0.12f, 0.92f, 0.20f, dark);
    NP(0.0f, 1.21f, 0.0f, 0.58f, 0.58f, 0.28f, shirt);             /* torso */
    /* ARMS OUTSIDE THE TORSO. At x 0.37 with a 0.15 half-width the arm spanned 0.22..0.52, entirely INSIDE the torso's
       0.58 half-width -- so every crowd figure in every shot was a shirt-coloured box with a head, and the arms, hands and
       shoulders existed only inside it. Same failure as the lead's arms, found the same way. At 0.70 they clear the torso
       by 0.12 and still overlap the shoulder. */
    NP(-0.355f, 1.19f, 0.0f, 0.14f, 0.50f, 0.19f, shirt);          /* arms, touching the torso. THE CROWD'S ARMS WERE 0.70 m FROM ITS CENTRE LINE on a torso 0.58 m wide: they floated
                                                                    39 cm clear of the body on each side, so every citizen read as a
                                                                    torso with two sticks hanging in the air beside it. 0.355 is the
                                                                    torso's half-width plus half an arm. */
    NP( 0.355f, 1.19f, 0.0f, 0.14f, 0.50f, 0.19f, shirt);
    NP(-0.355f, 0.90f, 0.0f, 0.13f, 0.13f, 0.17f, skin);           /* hands */
    NP( 0.355f, 0.90f, 0.0f, 0.13f, 0.13f, 0.17f, skin);
    NP(0.0f, 1.65f, 0.0f, 0.34f, 0.30f, 0.30f, skin);              /* head */
    NP(0.0f, 1.82f, 0.02f, 0.36f, 0.09f, 0.32f, dark);             /* hair */
    /* FACE on the front plane: 0.155 against a 0.15 half-depth, so nothing can z-fight the skull. */
    /* EYES AND BROWS WERE TOUCHING. Eyes at 1.665 with a 0.060 half-height reached 1.725, and the brows at 1.715 started
       inside them, so the four boxes fused into one dark band 13 cm tall across the face -- a blindfold, from every angle.
       Human eyes sit just above the middle of the head with a clear brow above them; 0.042 eyes at 1.660 and brows at 1.752. */
    NP(-0.082f, 1.660f, 0.155f, 0.048f, 0.042f, 0.010f, sclera);   /* eyes: white, so they survive the shadow side */
    NP( 0.082f, 1.660f, 0.155f, 0.048f, 0.042f, 0.010f, sclera);
    NP(-0.080f, 1.656f, 0.162f, 0.020f, 0.022f, 0.008f, pupil);    /* pupils */
    NP( 0.080f, 1.656f, 0.162f, 0.020f, 0.022f, 0.008f, pupil);
    /* BROWS 0.045 WIDE, NOT 0.072. Each brow was 0.144 m across on a head 0.34 m wide, and the pair left a 2 cm gap at the
       centre line, so the two brows read as ONE continuous bar -- the band across the face was never a prop and never the
       eyes. The pixel picker named it: a dark box at world (-5.31, 1.75, -0.98), which is this line. */
    NP(-0.082f, 1.752f, 0.155f, 0.045f, 0.013f, 0.010f, dark);     /* brows */
    NP( 0.082f, 1.752f, 0.155f, 0.045f, 0.013f, 0.010f, dark);
    NP(0.0f, 1.575f, 0.155f, 0.095f, 0.020f, 0.010f, dark);        /* mouth */
    #undef NP
}

/* A seated citizen. Thighs forward, shins down, torso upright on the seat: without this the crowd stands inside the
   benches, which is the second half of the same complaint. Seat top is passed in so the body sits ON it. */
static void npc_seated(Frame *f, Cam *cam, const Tex *t, float x, float z, float yaw, const float shirt[3],
                       float gy, float seat_top)
{
    float cy = cosf(yaw), sy = sinf(yaw);
    #define NS(ox, oy, oz, sx, sy2, sz, tint) do { \
        float wx = x + (ox) * cy + (oz) * sy; \
        float wz = z - (ox) * sy + (oz) * cy; \
        film_street_box_quads(f, cam, t, v3(wx, (oy) + gy, wz), v3((sx), (sy2), (sz)), (tint), 1); \
    } while (0)
    const float skin[3] = { 0.72f, 0.58f, 0.44f };
    const float dark[3] = { 0.16f, 0.16f, 0.18f };
    film_street_box_quads(f, cam, t, v3(x, 0.226f, z + 0.18f), v3(1.30f, 0.004f, 0.80f), (const float[3]){ 0.10f, 0.095f, 0.09f }, 1);
    /* THIGHS AND SHINS IN TROUSER COLOUR, NOT `dark`. At 0.16 grey they were the same value as the shadow under the seat
       bench, so the horizontal thigh merged into the shadow line and the figure read as STANDING BEHIND the bench rather
       than sitting on it -- the user's original complaint, still true in the render despite correct geometry. */
    const float pants[3] = { 0.27f, 0.31f, 0.42f };
    NS(-0.085f, seat_top - 0.07f, 0.16f, 0.13f, 0.13f, 0.36f, pants);   /* thighs, forward over the seat edge */
    NS( 0.085f, seat_top - 0.07f, 0.16f, 0.13f, 0.13f, 0.36f, pants);
    NS(-0.085f, seat_top - 0.30f, 0.32f, 0.12f, 0.34f, 0.12f, pants);   /* shins */
    NS( 0.085f, seat_top - 0.30f, 0.32f, 0.12f, 0.34f, 0.12f, pants);
    NS(0.0f, seat_top + 0.34f, 0.02f, 0.50f, 0.68f, 0.28f, shirt);     /* torso, narrower and taller: at 0.62 x 0.62 it was a
                                                                          square box with a head on it */
    NS(-0.315f, seat_top + 0.32f, 0.02f, 0.15f, 0.52f, 0.19f, shirt);  /* arms, against the torso */
    NS( 0.315f, seat_top + 0.32f, 0.02f, 0.15f, 0.52f, 0.19f, shirt);
    NS(-0.315f, seat_top + 0.05f, 0.02f, 0.14f, 0.13f, 0.17f, skin);   /* hands on the thighs */
    NS( 0.315f, seat_top + 0.05f, 0.02f, 0.14f, 0.13f, 0.17f, skin);
    NS(0.0f, seat_top + 0.84f, 0.02f, 0.40f, 0.38f, 0.34f, skin);      /* head */
    NS(0.0f, seat_top + 1.04f, 0.04f, 0.42f, 0.10f, 0.36f, dark);      /* hair */
    /* SAME EYES AS THE STANDING CROWD. These were two 0.16 grey boxes on 0.72 skin, so on the shadow side the eye met the
       skin value and vanished -- the seated figure read as faceless at every camera angle, which is what the user saw. White
       sclera with a pupil keeps its value in falling light, and the brows are separate so they cannot fuse into a band. */
    {
        const float sclera[3] = { 0.93f, 0.91f, 0.87f };
        const float pupil[3]  = { 0.10f, 0.09f, 0.10f };
        NS(-0.10f, seat_top + 0.838f, 0.205f, 0.080f, 0.070f, 0.010f, sclera);
        NS( 0.10f, seat_top + 0.838f, 0.205f, 0.080f, 0.070f, 0.010f, sclera);
        NS(-0.098f, seat_top + 0.834f, 0.212f, 0.032f, 0.036f, 0.008f, pupil);
        NS( 0.098f, seat_top + 0.834f, 0.212f, 0.032f, 0.036f, 0.008f, pupil);
        NS(-0.10f, seat_top + 0.928f, 0.205f, 0.078f, 0.020f, 0.010f, dark);
        NS( 0.10f, seat_top + 0.928f, 0.205f, 0.078f, 0.020f, 0.010f, dark);
    }
    NS(0.0f, seat_top + 0.705f, 0.205f, 0.115f, 0.022f, 0.010f, dark);
    #undef NS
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
            /* ROAD MATERIAL, not the room's floor. `tint` has always been an asphalt colour, but it was multiplying a
               BROWN WOOD material, and brown x asphalt-grey is tan -- the dirt field every city shot stood on. */
            int got = tex_quad_uv(f, cam, &s->road_tex, q, v3(0, 1, 0), tint, 1, 0, 0,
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

/* CLOUDS. Every exterior in this film had an empty sky -- a flat gradient with nothing in it -- and none of the three
   reference shorts ever shows an empty sky; the sky is half the frame in a 9:16 shot. A cloud is five or six flattened
   rounded boxes in two whites, not a sprite: it takes the light, it sits behind the buildings so their rooflines cut its
   base, and it costs six quads. Placed off the camera's own forward axis rather than in world space, because the street
   is shot from six directions and a world-fixed cloud is only in frame from one of them. */
static void cloud_puff(Frame *f, Cam *cam, const Tex *t, float side, float out, float up_y, float scale, const float tint[3])
{
    /* TIGHT, OVERLAPPING, UNEVEN. The first shape spread six puffs 0.85 scale apart, so they read as a row of bricks with
       gaps and each box showed its own dark underside. A cloud is one mass: offsets inside 0.5 scale and sizes from 0.55 to
       0.95 of the cluster, so the boxes interpenetrate and only the outline is made of steps. */
    static const float off[7][4] = {
        {  0.00f,  0.00f, 0.95f }, { -0.42f, -0.06f, 0.80f }, {  0.44f, -0.04f, 0.74f },
        {  0.16f,  0.14f, 0.66f }, { -0.18f,  0.12f, 0.62f }, {  0.02f, -0.14f, 0.72f },
        { -0.62f,  0.02f, 0.55f },
    };
    const float cx = cam->eye.x + cam->fwd.x * out + cam->right.x * side;
    const float cz = cam->eye.z + cam->fwd.z * out + cam->right.z * side;
    for (int i = 0; i < 7; ++i) {
        float k = scale * off[i][2];
        film_street_box_quads(f, cam, t,
            v3(cx + off[i][0] * scale, up_y + off[i][1] * scale, cz),
            v3(0.62f * k, 0.30f * k, 0.46f * k), tint, 1);
    }
}

void film_street_city(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                       float local, const Mesh *extra, V3 extra_pos)
{
    g_lead_pos = extra_pos;
    g_lead_on = 1;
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
    const float walk[3]    = { 0.30f, 0.32f, 0.38f };   /* was 0.30: at 0.68 exposure a sunlit pavement
                                                          rendered at 240/255 and read as a white field */
    const float glass[3]   = { 0.30f, 0.44f, 0.62f };
    const float white[3]   = { 0.92f, 0.92f, 0.88f };
    const float yellow[3]  = { 0.96f, 0.80f, 0.24f };
    const float u4 = 0.25f;
    /* sky: two sheets of depth, so the rooflines are cut by cloud and the cloud behind it is a shade cooler */
    {
        /* FACE NORTH-WEST AND BRIGHT. As 0.97 white against a blue sky the clouds rendered lilac -- the ambient is sky-blue and
           a white surface takes it whole, so they read as dirty. 1.15 in the tint multiplies the tile up instead: the lit faces
           clip to white and the shadowed arms stay pale grey-blue, which is what a cloud does. */
        const float cloud_near[3] = { 1.15f, 1.13f, 1.08f };
        const float cloud_far[3]  = { 0.98f, 0.97f, 1.00f };
        /* HEIGHTS AND SIDES ARE IN THE LENS, NOT IN THE SKY. The first placement put them at 17-23 m up and ±19 m out, which
           at 25 m distance is above the top edge of a portrait frame -- four clouds drew and none was in shot. At 22-30 m
           the top edge is about 14 m, so these sit at 9-13 m and within ±15 m. */
        cloud_puff(f, cam, &s->floor_tex,  -7.0f, 24.0f, 10.5f, 3.0f, cloud_near);
        cloud_puff(f, cam, &s->floor_tex,   5.0f, 28.0f, 13.0f, 4.0f, cloud_near);
        cloud_puff(f, cam, &s->floor_tex,  14.0f, 22.0f,  9.0f, 2.4f, cloud_far);
        cloud_puff(f, cam, &s->floor_tex, -15.0f, 30.0f, 12.5f, 3.4f, cloud_far);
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
    /* PAVING JOINTS. The pavement is one 4 m texture tile stretched over 24 x 3 m, so at 540 px it renders as a single flat
       lavender field with no scale cue at all -- the largest area in the frame and the emptiest. Slab joints every 1.2 m give
       the surface a unit the eye can measure the figures against, which is the same job the window grid does on the facades. */
    {
        /* LIGHTER AND THINNER. At 0.20 against a 0.30 pavement the joints were a 1:1.5 step, and the lines that run away
           from the lens converge at grazing angles -- 21 of them in the foreground read as scratches drawn on the ground, not
           as slabs. 0.255 is a shade under the pavement, which is what a joint in a wet slab actually is, and 0.022 wide
           instead of 0.030 keeps the ones that survive perspective from becoming hard dark bars. */
        const float joint[3] = { 0.255f, 0.275f, 0.325f };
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
                              (const float[3]){ 0.42f, 0.42f, 0.44f }, 1);
    }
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
    /* 1.50 m and 1.60 m of spacing, up from 0.95 m. Two citizens at 0.95 m on the same z, seen down a shallow street
       angle, project on top of each other -- "two people inside each other" -- because the pavement is a line and the
       lens compresses it. A crowd needs a metre and a half between bodies to stay two bodies at street depth. */
    npc_at(f, cam, &s->wall_tex, -6.30f, -1.05f,  0.25f, (const float[3]){ 0.80f, 0.22f, 0.24f }, GY, 0.0f);
    npc_at(f, cam, &s->wall_tex, -4.80f, -1.15f, -0.15f, (const float[3]){ 0.18f, 0.44f, 0.70f }, GY, 0.0f);
    npc_at(f, cam, &s->wall_tex,  4.90f, -1.20f, -0.30f, (const float[3]){ 0.86f, 0.66f, 0.18f }, GY, 0.0f);
    npc_at(f, cam, &s->wall_tex,  6.50f, -1.05f,  0.10f, (const float[3]){ 0.26f, 0.52f, 0.30f }, GY, 0.0f);
    /* WALKERS. The street was a photograph: nothing moved in the background but the one authored car, and a town where nobody
       walks its route is a matte painting. Four citizens on the pavement, translating along z with a real leg swing, phase
       derived from the shot-local clock so they are continuous inside a cut (and re-seeded at every cut, which the camera
       change hides). They come toward the lens because npc_at turns any figure that faces away from the camera -- a walker
       moonwalking away would be worse than no walker. */
    for (int i = 0; i < 4; ++i) {
        static const float wtint[4][3] = { { 0.72f, 0.34f, 0.30f }, { 0.24f, 0.40f, 0.62f },
                                           { 0.52f, 0.50f, 0.22f }, { 0.30f, 0.52f, 0.44f } };
        /* IN THE LENS, NOT ON THE STREET. The first lanes were x +-4.3 to +-6.1, which is the pavement but far outside a 40 deg
           frame at 2.4 m -- four walkers drew and not one was in shot. They walk the lead's own lane at +-2.4 and +-3.3, well
           behind him (z -13 to -2), so they read as the town going about its route behind the man who stopped. */
        const float path = 11.0f, sp = 0.80f, ph = 1.90f * (float)i;
        const float walk = fmodf(local * sp + ph * 2.0f, path);
        const float wz = -13.0f + walk;
        /* OUTBOARD OF THE BENCH. At +-2.4 the lanes ran straight through the bench at x -4.55 and a walker rendered standing
           inside its backrest, which reads as a man sitting on a bench that is inside him. +-3.7 and +-4.6 are still inside a
           40 deg frame at the depths these lanes use (the frame is 4.4 m half-wide at 12 m) and they clear the bench. */
        const float lane = 3.70f + 0.90f * (float)(i >> 1);
        const float wx = (i & 1) ? lane : -lane;
        npc_at(f, cam, &s->wall_tex, wx, wz, (i & 1) ? 3.14159265f : 0.0f, wtint[i], GY, local * 5.2f + ph);
    }
    /* A BENCH WITH PEOPLE ON IT. Two citizens who sit on the slats instead of standing through them -- the complaint was
       exactly this, and there was no bench in the set at all, only a plank with nobody able to use it. */
    {
        /* clear of the standing crowd and the bin: the sitters were drawn behind a citizen and a green box, so the bench read
           as empty furniture. Put it where the lens can see it. */
        /* BENCH MOVED OFF THE LEAD'S LINE. At x -2.95 the backrest sat directly behind the lead's hips in shot 2 and painted
           a red band across his waist that read as red shorts -- the same staging fault as the canopy behind his head and the
           rail at crowd eye height. -4.55 puts it clear of the lane he stands in while staying on the pavement. */
        const float bench_x = -4.55f, bench_z = -2.45f, seat_top = 0.36f;
        const float wood[3] = { 0.42f, 0.28f, 0.17f };
        film_street_box_quads(f, cam, &s->wall_tex, v3(bench_x, GY + seat_top, bench_z), v3(1.90f, 0.06f, 0.62f), wood, 1);
        film_street_box_quads(f, cam, &s->wall_tex, v3(bench_x, GY + seat_top + 0.52f, bench_z - 0.20f), v3(1.90f, 0.34f, 0.05f), wood, 1);
        for (int bi = -1; bi <= 1; bi += 2) {
            film_street_box_quads(f, cam, &s->wall_tex, v3(bench_x + 0.82f * (float)bi, GY + 0.22f, bench_z), v3(0.08f, 0.44f, 0.42f), (const float[3]){ 0.20f, 0.20f, 0.22f }, 1);
        }
        npc_seated(f, cam, &s->wall_tex, bench_x - 0.42f, bench_z + 0.60f, 0.0f, (const float[3]){ 0.55f, 0.30f, 0.55f }, GY, seat_top);
        npc_seated(f, cam, &s->wall_tex, bench_x + 0.48f, bench_z + 0.60f, 0.0f, (const float[3]){ 0.30f, 0.45f, 0.62f }, GY, seat_top);
    }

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
                front face, not a defect to fix with bias. */
        node_free(sh.root);
    } else if (sh.root) {
        node_free(sh.root);
    }
}
