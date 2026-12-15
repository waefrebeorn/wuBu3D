/* film_street_dress.c — the world behind the argument.
 *
 * Why this exists: every film in the toon lane was framed against a flat tint field. A 3.4 x 16 m slab with one
 * glass tint read as a painted wall, and a viewer's first note was "models are bad, things are 1 star" — which was
 * true. The reference shorts do not have better characters; they have a DRESSED WORLD: buildings with windows and
 * doors at street level, trees, parked cars, cornices, shop signs. Density at several depths is what makes a blocky
 * character look like he lives somewhere.
 *
 * Everything here is deterministic: fixed tables, no rand(), so a re-render is the same film.
 */
#include "film_sets_priv.h"

#include "../src/wu_math.h"
#include "../src/wu_tex.h"

/* Shared dress constants, named once (values unchanged): the terrace size, the aerial-
   perspective haze colour both rows blend toward, and the window storey pitch. */
#define TERRACE_N   6       /* buildings per row (far and near) */
#define HAZE_R      0.62f   /* aerial perspective target at ~25 m */
#define HAZE_G      0.70f
#define HAZE_B      0.78f
#define WIN_PITCH   2.35f   /* window row height (m per storey) */

/* A building: body, cornice, window grid, shopfront, door. Front face at z = zf, facing +z. */
static void building(Frame *f, Cam *cam, FilmSets *s, float x, float zf, float w, float h,
                     const float *body, const float *trim, int windows, int face)
{
    float dep = 5.0f;
    /* face +1 builds the row whose front looks toward +z (the far side of the street, the one the film
       usually shoots into); face -1 builds the same row on the near side looking back toward -z. Before
       this the set was ONE wall: when the lens turned a quarter turn around the lead (the SIDE beats) the
       frame was a character standing on bare ground against sky, which every gate passed because no gate
       looks at the world behind the subject. */
    const float o = (float)(face < 0 ? -1 : 1);
    /* body */
    film_street_box_quads(f, cam, &s->wall_tex, v3(x, h * 0.5f, zf - o * dep * 0.5f), v3(w, h, dep), body, 0);
    /* cornice: a light band, the single cheapest thing that says "this was built, not extruded" */
    film_street_box_quads(f, cam, &s->floor_tex, v3(x, h - 0.16f, zf + o * 0.06f), v3(w + 0.30f, 0.32f, 0.30f), trim, 1);
    /* roof line: a slightly darker cap so the silhouette has a top */
    film_street_box_quads(f, cam, &s->floor_tex, v3(x, h + 0.06f, zf - o * dep * 0.5f), v3(w + 0.10f, 0.12f, dep), trim, 1);

    if (!windows) return;

    /* window grid: 3 columns, a row every 2.35 m of height, inset from the edges */
    const float win[3] = { 0.52f, 0.62f, 0.72f };      /* cool sky reflected in the glass */
    const float frame[3] = { 0.90f, 0.88f, 0.82f };
    int rows = (int)((h - 3.4f) / WIN_PITCH);
    if (rows < 1) rows = 1;
    if (rows > 3) rows = 3;
    for (int r = 0; r < rows; ++r) {
        float wy = 2.95f + r * WIN_PITCH;
        /* STRING COURSE: a trim band across the whole facade at every sill line. Without it the windows were framed
           rectangles pasted on a flat wall with nothing to stand on -- the eye could not tell which floor it was looking
           at, so the row read as wallpaper. One band per storey, 4 cm proud, and the windows sit above it. */
        film_street_box_quads(f, cam, &s->floor_tex, v3(x, wy - 0.86f, zf + o * 0.045f), v3(w * 0.94f, 0.10f, 0.09f), trim, 1);
        for (int c = 0; c < 3; ++c) {
            float wx = x + (c - 1) * (w * 0.30f);
            /* frame then glass, 4 cm proud of the wall */
            film_street_box_quads(f, cam, &s->floor_tex, v3(wx, wy, zf + o * 0.035f), v3(1.02f, 1.42f, 0.07f), frame, 1);
            film_street_box_quads(f, cam, &s->floor_tex, v3(wx, wy, zf + o * 0.075f), v3(0.82f, 1.22f, 0.05f), win, 1);
            /* a sill, because a window without one floats */
            film_street_box_quads(f, cam, &s->floor_tex, v3(wx, wy - 0.78f, zf + o * 0.10f), v3(1.14f, 0.10f, 0.18f), frame, 1);
        }
    }

    /* street level: a shopfront band, then a door to one side of it */
    const float shop_cx = x - w * 0.13f, door_cx = x + w * 0.30f;
    const float proud_z = zf + o * 0.05f; /* shop glass + door share the proud offset */
    const float shopglass[3] = { 0.16f, 0.20f, 0.24f };
    const float awning[3]    = { 0.62f, 0.20f, 0.18f };
    film_street_box_quads(f, cam, &s->floor_tex, v3(shop_cx, 1.45f, proud_z), v3(w * 0.62f, 1.90f, 0.10f),
                          shopglass, 1);
    /* awning over the shopfront: a thin slab leaning out */
    film_street_box_quads(f, cam, &s->floor_tex, v3(shop_cx, 2.58f, zf + o * 0.30f), v3(w * 0.66f, 0.14f, 0.62f),
                          awning, 1);
    /* VALANCE AND BRACKETS. The awning is a 0.62 x 0.14 x 0.62 slab, and where a character's body cuts it the visible part is a
       bare red rectangle -- the pixel picker identified it at 9.6 m with albedo 168 40 36 and it read as a floating slab for
       four rounds of hunting. A valance hanging from the front edge and two angled brackets make any exposed fragment read as
       a canopy attached to a building instead of a red box in the air. */
    film_street_box_quads(f, cam, &s->floor_tex, v3(shop_cx, 2.44f, zf + o * 0.60f), v3(w * 0.66f, 0.16f, 0.05f),
                          (const float[3]){ 0.48f, 0.15f, 0.14f }, 1);
    const float bracket[3] = { 0.20f, 0.19f, 0.18f };
    const float bracket_y = 2.50f, bracket_z = zf + o * 0.34f;
    const V3 bracket_sz = v3(0.05f, 0.10f, 0.52f); /* bracket pair */
    film_street_box_quads(f, cam, &s->floor_tex, v3(shop_cx - w * 0.28f, bracket_y, bracket_z), bracket_sz,
                          bracket, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(shop_cx + w * 0.28f, bracket_y, bracket_z), bracket_sz,
                          bracket, 1);
    /* door */
    const float doorc[3] = { 0.28f, 0.20f, 0.16f };
    film_street_box_quads(f, cam, &s->floor_tex, v3(door_cx, 1.12f, proud_z), v3(1.12f, 2.24f, 0.10f), doorc, 1);
    /* step */
    film_street_box_quads(f, cam, &s->floor_tex, v3(door_cx, 0.09f, zf + o * 0.24f), v3(1.40f, 0.18f, 0.46f),
                          (const float[3]){ 0.60f, 0.58f, 0.54f }, 1);
}

/* A street tree: trunk and two overlapping canopies, so the silhouette is not a mushroom on a stick. */
static void tree(Frame *f, Cam *cam, FilmSets *s, float x, float z, float h, int variant)
{
    /* FLAT COLOUR, NOT BRICK. Every box here was textured with s->wall_tex and tinted green, so leaf 0.16/0.38/0.16 came
       out of the brick's orange and the canopies rendered as orange lozenges - the "floating orange blobs" that have been
       in every exterior. One white 1x1 texel makes the tint the colour, the same fix the props already use. */
    static const uint8_t tw[3] = { 255, 255, 255 };
    static const Tex white1 = { tw, 1, 1 };
    /* DARKER, NON-NEON GREENS. 0.16/0.38/0.16 under the sun key clipped to a saturated lime that read as green
       cardboard boxes; foliage sits a stop under the shirt so the cast stays the brightest thing in frame. */
    const float bark[3] = { 0.22f, 0.16f, 0.12f };
    const float leaf_a[3] = { 0.085f, 0.215f, 0.095f };
    const float leaf_b[3] = { 0.115f, 0.265f, 0.115f };
    const float leaf_c[3] = { 0.145f, 0.315f, 0.130f };
    film_street_box_quads(f, cam, &white1, v3(x, h * 0.36f, z), v3(0.34f, h * 0.72f, 0.34f), bark, 0);
    float cy = h * 0.68f, k = 1.0f + 0.08f * (float)variant;
    /* A ROUNDER CROWN: six overlapping lumps, each overlapping the one under it, sizes stepping down toward the top.
       The old four-lump crown had wide gaps between its boxes, which is what made it read as separate floating cubes
       rather than a tree; the silhouette now steps in at every tier instead of breaking into pieces. */
    film_street_box_quads(f, cam, &white1, v3(x, cy, z), v3(1.95f * k, 0.95f, 1.85f * k), leaf_a, 0);
    film_street_box_quads(f, cam, &white1, v3(x - 1.05f * k, cy + 0.15f, z - 0.10f), v3(1.15f * k, 0.85f, 1.20f * k), leaf_b, 0);
    film_street_box_quads(f, cam, &white1, v3(x + 1.05f * k, cy + 0.20f, z + 0.10f), v3(1.10f * k, 0.85f, 1.15f * k), leaf_b, 0);
    film_street_box_quads(f, cam, &white1, v3(x - 0.52f * k, cy + 0.85f, z + 0.12f), v3(1.10f * k, 0.80f, 1.05f * k), leaf_a, 0);
    film_street_box_quads(f, cam, &white1, v3(x + 0.55f * k, cy + 0.80f, z - 0.12f), v3(1.05f * k, 0.78f, 1.05f * k), leaf_c, 0);
    film_street_box_quads(f, cam, &white1, v3(x, cy + 1.42f, z + 0.02f), v3(0.95f * k, 0.72f, 0.95f * k), leaf_b, 0);
}

/* A parked car: body, cabin, four wheels. Reads at 12 m, which is all it has to do. */
static void parked_car(Frame *f, Cam *cam, FilmSets *s, float x, float z, const float *paint, int facing)
{
    /* A parked car: body, cabin, four wheels, bumpers, hubs. The first version was body+cabin+wheels in near-black
       on near-black asphalt and came back as "that's not cars" — at phone size a vehicle reads by its LIGHT bands
       (glass, bumper, hub) and by wheels that are actually darker than the road, not by its outline. */
    const float glassc[3] = { 0.52f, 0.61f, 0.68f };
    const float tyre[3]   = { 0.05f, 0.05f, 0.06f };
    const float hub[3]    = { 0.44f, 0.45f, 0.46f };   /* 0.44, down from 0.62: at 0.62 the hubcap was the brightest thing on the
                                                       vehicle and read as a marshmallow stuck to the wheel. A wheel is mostly tyre. */
    const float bumper[3] = { 0.70f, 0.70f, 0.68f };
    /* A CAR IS 1.5 m TALL AND THIS ONE WAS 0.72. The extents here are FULL, not half, so body height 0.72 with a 0.60 cabin
       on top of it made a 1.32 m slab whose roof sat at the driver's chest -- it read as a red bench with wheels, which is
       what "the car looks odd" meant. Real hatchback: body 0.80 over the sills, cabin 0.58 above that, roof to 1.52, wheels
       0.62 with the hub 0.19. Length 4.20, width 1.78, wheelbase 2.60. */
    float L = 4.20f, W = 1.78f;
    film_street_box_quads(f, cam, &s->wall_tex, v3(x, 0.60f, z), v3(W, 0.80f, L), paint, 0);
    const float cab_z = z - facing * 0.15f; /* cabin+roof centre */
    film_street_box_quads(f, cam, &s->wall_tex, v3(x, 1.19f, cab_z), v3(W * 0.84f, 0.58f, L * 0.45f), glassc, 0);
    film_street_box_quads(f, cam, &s->wall_tex, v3(x, 1.47f, cab_z), v3(W * 0.82f, 0.10f, L * 0.42f), paint, 0);
    /* bumpers at both ends: the strongest horizontal light line on a car seen from the side */
    for (int i = 0; i < 2; ++i)
        film_street_box_quads(f, cam, &s->wall_tex,
                              v3(x, 0.42f, z + (i ? 1 : -1) * (L * 0.49f)), v3(W * 0.94f, 0.16f, 0.10f), bumper, 0);
    for (int i = 0; i < 4; ++i) {
        float wx = x + (i & 1 ? 1 : -1) * (W * 0.48f);
        float wz = z + (i & 2 ? 1 : -1) * (L * 0.31f);
        const float tyre_y = 0.31f;
                film_street_box_quads(f, cam, &s->wall_tex, v3(wx, tyre_y, wz), v3(0.22f, 0.62f, 0.62f), tyre, 0);
        film_street_box_quads(f, cam, &s->wall_tex, v3(wx + (i & 1 ? 0.095f : -0.095f), tyre_y, wz),
                              v3(0.06f, 0.19f, 0.19f), hub, 0);   /* 2 cm proud of the tyre face, not 5 mm: at 12 m a 5 mm
                                                                     gap is inside the depth buffer's precision and the hub
                                                                     and the tyre fought pixel by pixel -- the white speckle
                                                                     inside every dark wheel in the film. */
    }
}


/* A lamp post with a warm head: the street's only warm light at the top of frame. */
static void lamp_post(Frame *f, Cam *cam, FilmSets *s, float x, float z)
{
    const float iron[3] = { 0.16f, 0.17f, 0.19f };
    const float head_z = z + 0.72f; /* lamp head/lens plane */
    film_street_box_quads(f, cam, &s->wall_tex, v3(x, 2.10f, z), v3(0.14f, 4.20f, 0.14f), iron, 0);
    film_street_box_quads(f, cam, &s->wall_tex, v3(x, 4.22f, z + 0.34f), v3(0.13f, 0.13f, 0.82f), iron, 0);
    film_street_box_quads(f, cam, &s->floor_tex, v3(x, 4.14f, head_z), v3(0.34f, 0.22f, 0.44f), iron, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(x, 4.02f, head_z), v3(0.26f, 0.08f, 0.34f),
                          (const float[3]){ 1.00f, 0.86f, 0.58f }, 1);
    /* A LAMP WITH NO LIGHT IS A POST. The fixture above is lit as a surface, so at night it renders as a dark box under a
       bare arm -- measured on the frame: the post terminates in a T-shaped silhouette with nothing bright anywhere on it.
       The lens is drawn as an EMITTER now (emission is added without a depth write, which is what a lamp needs), and a
       second, wider and dimmer quad stands in for the halo a wet night puts around a sodium lamp. */
    {
        /* A LAMP IS A FALLOFF, NOT A PLATE. Both of these were flat quads of solid white lying in the horizontal plane and
           facing straight down, so from below they projected as long parallelograms - the hard-edged white BAR cutting
           through the lamp head in the night frames, which is a plate seen at a grazing angle and never a glow. This is an
           8x8 radial ramp instead: full at the centre, squared off to nothing at the rim, so the ellipse it projects is soft
           at its edge from any camera height. The lens is a small bright core and the halo is the same texture at a quarter
           of the gain over a wider quad, which is what a sodium lamp does to wet air. */
        enum { RAD_N = 8 }; /* radial falloff texels per side */
        static uint8_t radial[RAD_N * RAD_N];
        if (!radial[0]) {
            for (int j = 0; j < RAD_N; ++j)
                for (int i = 0; i < RAD_N; ++i) {
                    float dx = ((float)i - 3.5f) / 3.5f, dy = ((float)j - 3.5f) / 3.5f;
                    float rr = sqrtf(dx * dx + dy * dy);
                    float vv = 1.0f - rr;
                    if (vv < 0.0f) vv = 0.0f;
                    vv *= vv;
                    radial[j * RAD_N + i] = (uint8_t)(255.0f * vv);
                }
        }
        Tex wt = { radial, RAD_N, RAD_N };
        const float lens_y = 3.985f;
        V3 lens[4] = { v3(x - 0.22f, lens_y, z + 0.40f), v3(x + 0.22f, lens_y, z + 0.40f),
                       v3(x + 0.22f, lens_y, z + 1.04f), v3(x - 0.22f, lens_y, z + 1.04f) };
        const float warm[3] = { 1.00f, 0.84f, 0.52f };
        tex_quad_emit(f, cam, &wt, lens, v3(0, -1, 0), warm, 1);
        const float halo_y = 3.975f;
        V3 halo[4] = { v3(x - 0.90f, halo_y, z - 0.28f), v3(x + 0.90f, halo_y, z - 0.28f),
                       v3(x + 0.90f, halo_y, z + 1.72f), v3(x - 0.90f, halo_y, z + 1.72f) };
        const float soft[3] = { 0.30f, 0.24f, 0.15f };
        tex_quad_emit(f, cam, &wt, halo, v3(0, -1, 0), soft, 1);
    }
    /* bin, because a lamp post on its own looks like a lollipop */
    /* BIN WITH A LID, A BASE AND A SHADOW. As one green box it read as a shipping container standing in the street: no lid,
       no base, and nothing under it. Three boxes and a contact patch read as a bin at any distance. */
    const float bin_x = x + 0.62f, bin_z = z + 0.10f; /* bin centre (body/lid/base/shadow) */
    film_street_box_quads(f, cam, &s->wall_tex, v3(bin_x, 0.40f, bin_z), v3(0.42f, 0.80f, 0.42f),
                          (const float[3]){ 0.20f, 0.30f, 0.24f }, 0);
    film_street_box_quads(f, cam, &s->floor_tex, v3(bin_x, 0.82f, bin_z), v3(0.46f, 0.05f, 0.46f),
                          (const float[3]){ 0.14f, 0.22f, 0.18f }, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(bin_x, 0.05f, bin_z), v3(0.38f, 0.05f, 0.38f),
                          (const float[3]){ 0.11f, 0.12f, 0.11f }, 1);
    film_street_box_quads(f, cam, &s->floor_tex, v3(bin_x, 0.006f, bin_z), v3(0.62f, 0.006f, 0.62f),
                          (const float[3]){ 0.10f, 0.095f, 0.09f }, 1);
}

void film_street_dress(Frame *f, Cam *cam, FilmSets *s, const FilmShot *shot)
{
    (void)shot;

    /* the terrace: six buildings on the far side, warm and cool alternating, so the row is not one colour */
    static const float facade[TERRACE_N][3] = {
        { 0.56f, 0.32f, 0.24f },   /* brick */
        { 0.74f, 0.68f, 0.56f },   /* cream stone */
        { 0.30f, 0.42f, 0.40f },   /* painted teal */
        { 0.66f, 0.56f, 0.42f },   /* sandstone */
        { 0.44f, 0.30f, 0.30f },   /* dark brick */
        { 0.70f, 0.66f, 0.60f },   /* pale render */
    };
    static const float cornice[TERRACE_N][3] = {
        { 0.84f, 0.82f, 0.76f }, { 0.90f, 0.88f, 0.82f }, { 0.78f, 0.82f, 0.80f },
        { 0.86f, 0.80f, 0.70f }, { 0.80f, 0.78f, 0.76f }, { 0.94f, 0.92f, 0.88f },
    };
    static const float hgt[TERRACE_N] = { 8.6f, 10.4f, 7.4f, 9.2f, 11.0f, 8.0f };
    static const float wid[TERRACE_N] = { 6.2f, 5.4f, 6.6f, 5.8f, 6.0f, 6.4f };
    float x0 = -17.0f;
    for (int i = 0; i < TERRACE_N; ++i) {
        /* AERIAL PERSPECTIVE, 25 m out. These facades sat at the same value and saturation as the characters standing in
           front of them, so a painted-teal wall 25 m away merged with a cap 4 m away and read as a hedge behind the lead's
           head -- three separate attempts to name that object came back "tree", "sign" and "hair" before the pixel picker
           said paint on z = -21.5. Distance now lightens and desaturates toward the haze, which separates the row from the
           cast and gives the street a back plane instead of one flat collage. */
        const float haze[3] = { HAZE_R, HAZE_G, HAZE_B };
        float fx[3], cx[3];
        for (int k = 0; k < 3; ++k) {
            fx[k] = facade[i][k] * 0.74f + haze[k] * 0.26f;
            cx[k] = cornice[i][k] * 0.80f + haze[k] * 0.20f;
        }
        building(f, cam, s, x0, -21.5f, wid[i], hgt[i], fx, cx, 1, 1);
        x0 += wid[i] + 0.55f;
    }

    /* THE OTHER SIDE OF THE STREET. The set was one wall at z -21.5 and nothing else, so any lens that turned a
       quarter turn around the lead looked down the open side of the street and rendered him on a bare plane
       against sky -- eleven frames of the film were looked at to find that, because no gate asks whether there is
       a world behind the subject: vis_gate scores him, framing_gate scores his size, and both passed a shot that
       was a man in a blue void. Shorter than the far row on purpose and hazier: it sits 9 m behind the camera in a
       wide and 38 m from the far wall, so it closes the corridor without becoming what the frame is about. */
    x0 = -16.0f;
    for (int i = 0; i < TERRACE_N; ++i) {
        const float haze[3] = { HAZE_R, HAZE_G, HAZE_B };
        int j = (i + 3) % TERRACE_N;   /* a different colour order, so the two rows are not mirror images */
        float fx[3], cx[3];
        for (int k = 0; k < 3; ++k) {
            fx[k] = facade[j][k] * 0.80f + haze[k] * 0.20f;
            cx[k] = cornice[j][k] * 0.86f + haze[k] * 0.14f;
        }
        building(f, cam, s, x0, 17.5f, wid[j], hgt[j] * 0.92f, fx, cx, 1, -1);
        x0 += wid[j] + 0.55f;
    }

    /* trees on the near side of the pavement, at three depths so parallax exists when the camera moves */
    tree(f, cam, s, -8.4f, -14.0f, 5.4f, 0);
    tree(f, cam, s, -1.2f, -16.5f, 6.2f, 1);
    tree(f, cam, s, 6.6f, -13.2f, 5.0f, 2);
    tree(f, cam, s, 12.8f, -17.0f, 6.6f, 1);

    /* warm lamps down the far kerb */
    lamp_post(f, cam, s, -10.6f, -18.6f);
    lamp_post(f, cam, s, 2.2f, -18.8f);
    lamp_post(f, cam, s, 14.0f, -18.6f);

    /* parked cars: one red, one blue-grey, one cream — parked, so the street is inhabited but not busy */
    parked_car(f, cam, s, -11.8f, -4.6f, (const float[3]){ 0.58f, 0.16f, 0.16f }, 1);
    parked_car(f, cam, s, -3.4f, -12.4f, (const float[3]){ 0.26f, 0.34f, 0.44f }, -1);
    parked_car(f, cam, s, 9.4f, -6.2f, (const float[3]){ 0.78f, 0.74f, 0.62f }, 1);
}
