#include "film_sets.h"

/* THE MARK: a per-shot woodland prop (see draw_quad block below). Kept beside the rail properties for the same
   reason they live here -- a shot property that no other set has is not worth a field on FilmShot. */

#include "../src/wu_math.h"
#include "../src/wu_tex.h"
#include "../src/wu_text.h"
#include "../src/wu_mesh.h"
#include "../src/wu_shadow.h"
#include "../src/wu_render.h"    /* draw_mesh_deferred */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "film_sets_priv.h"   /* struct FilmSets + the street lane across the seam */
#include <time.h>              /* prof timers: clock() (wu_now lives in toon_env, not in every host;
                                  the unsplit TU amalgamates this file after other headers, so no
                                  feature-test macro / clock_gettime -- plain C11 clock() only) */
static double bs_now(void)
{
    return (double)clock() / (double)CLOCKS_PER_SEC;
}

/* Shared set-tile constants, named once (values unchanged): the 16x16 floor/wall tiles, the
   8x8 grass/dirt tiles, the stage-sign plate size, and the bark/leaf colours reused across
   the woodland meshes. */
#define SET_TILE_PX   16    /* floor/wall tile edge (texels) */
#define SET_TILE8_PX  8     /* grass/dirt tile edge (texels) */
#define SET_SIGN_W    512   /* stage sign plate width */
#define SET_SIGN_H    256   /* stage sign plate height */
#define SET_CH        3     /* RGB channel stride in every tile buffer */
#define SET_DOOR_REVEAL 0.09f /* door frame reveal width (frame bars stand proud by this) */
#define WOOD_BARK_R   86
#define WOOD_BARK_G   62
#define WOOD_BARK_B   44
#define LEAF_A_R      74    /* canopy lump green 1 (alternated, never mixed) */
#define LEAF_A_G      124
#define LEAF_A_B      60
#define LEAF_B_R      58    /* canopy lump green 2 */
#define LEAF_B_G      102
#define LEAF_B_B      46

static void build_sign(uint8_t *sign_px)
{
    for (int p = 0; p < SET_SIGN_W * SET_SIGN_H; ++p) { sign_px[p * SET_CH] = 10; sign_px[p * SET_CH + 1] = 4; sign_px[p * SET_CH + 2] = 5; }
    const uint8_t hot[3] = { 255, 104, 88 }, dim[3] = { 116, 24, 20 };
    text_face_to_buffer(sign_px, SET_SIGN_W, SET_SIGN_H, "THE", 0.12f, 92.0f, hot, dim, 2);
    text_face_to_buffer(sign_px, SET_SIGN_W, SET_SIGN_H, "ROOM", 0.48f, 92.0f, hot, dim, 2);
}


FilmSets *film_sets_new(void)
{
    FilmSets *s = (FilmSets *)calloc(1, sizeof *s);
    if (!s) return NULL;
    build_sign(s->sign_px);
    film_street_init(s);   /* the street sign tiles and the car mesh (tools/film_street.c) */

    /* Woodland furniture. Bark is a dark warm brown and the limbs a shade lighter; both are plain boxes because at these
       distances a cylinder would cost six times the quads for a silhouette nobody can tell apart on a phone. */
    mesh_init(&s->trunk);
    mk_box(&s->trunk, v3(0, 0, 0), v3(0.34f, 1.75f, 0.34f), WOOD_BARK_R, WOOD_BARK_G, WOOD_BARK_B);
    mesh_init(&s->branch);
    mk_box(&s->branch, v3(0, 0, 0), v3(0.95f, 0.09f, 0.09f), 98, 74, 52);
    /* A tree is a trunk plus a canopy of three offset boxes, built once and instanced. Drawn as separate posts the
       woodland read as a fence with a dark band over it; a canopy that belongs to its trunk is what makes the silhouette
       a tree. The offsets are authored, not randomised: the film has to render to the same pixels every time. */
    mesh_init(&s->bare);
    mk_box(&s->bare, v3(0.0f, 2.15f, 0.0f), v3(0.28f, 2.15f, 0.28f), WOOD_BARK_R, WOOD_BARK_G, WOOD_BARK_B);
    mesh_init(&s->tree);
    /* Trunk to 4.3 m, INTO the canopy. At 3.5 m it stopped a half-metre short of the first canopy box underside, so every
       tree read as a post with a block floating above it — visible in the contact sheet, obvious once seen, and not
       fixable by lighting. */
    mk_box(&s->tree, v3(0.0f, 2.15f, 0.0f), v3(0.34f, 2.15f, 0.34f), WOOD_BARK_R, WOOD_BARK_G, WOOD_BARK_B);
    /* Smaller and higher than the first attempt: at 1.15 m half-width and 3.5 m up the canopies hung at head height and
       read as green ceilings. A real canopy at this trunk thickness is ~2.5x the trunk and starts well above eye level. */
    /* Five smaller lumps instead of three larger ones: a canopy of big boxes reads as a slab with a hard edge, and the
       edge is the thing the eye picks out. More, smaller boxes break the silhouette into foliage without any texture. */
    /* Two greens, ALTERNATED between lumps and never mixed inside one — the standard low-poly canopy recipe, and the reason
       the first version read as one green mass: four near-identical greens averaged out to a slab. The lumps are also
       spaced so daylight shows between them, because the silhouette is what the eye reads in foliage, not the surface. */
    mk_box(&s->tree, v3(-0.52f, 4.20f, 0.22f), v3(0.54f, 0.30f, 0.50f), LEAF_A_R, LEAF_A_G, LEAF_A_B);
    mk_box(&s->tree, v3(0.44f, 4.34f, 0.36f), v3(0.48f, 0.27f, 0.46f), LEAF_B_R, LEAF_B_G, LEAF_B_B);
    mk_box(&s->tree, v3(0.06f, 4.66f, -0.42f), v3(0.50f, 0.28f, 0.47f), LEAF_A_R, LEAF_A_G, LEAF_A_B);
    mk_box(&s->tree, v3(-0.30f, 4.94f, 0.02f), v3(0.40f, 0.23f, 0.38f), LEAF_B_R, LEAF_B_G, LEAF_B_B);
    mk_box(&s->tree, v3(0.22f, 5.16f, 0.10f), v3(0.31f, 0.19f, 0.30f), LEAF_A_R, LEAF_A_G, LEAF_A_B);
    s->sign_tex.px = s->sign_px; s->sign_tex.w = SET_SIGN_W; s->sign_tex.h = SET_SIGN_H;
    /* albedo, then lit by shade_pass: the earlier values (58/54/62) were copied from a probe that treated albedo as
       light, and under real shading they came out black. These are surfaces that can take a light.
       Back to 132: brightening the floor to make shot 3's shadow read blew out shot 1, which sees the same floor at a
       grazing angle near the key. One albedo cannot serve two shots with different exposure. */
    /* FLOOR BOARDS, warm, with a seam every fourth row and +-4 of grain. 132/126/138 was a blue-grey floor under a warm
       wall, which put the two halves of every frame in different colour temperatures. */
    for (int py = 0; py < SET_TILE_PX; ++py)
        for (int px = 0; px < SET_TILE_PX; ++px) {
            int board = py / 4;
            static const int bv[4] = { 0, 5, -4, 2 };
            int v = bv[board] + ((px * SET_CH + board * 7) % 5) - 2;
            /* THE BOARD SEAM IS PART OF THE PAVING. A 14-step dark line every fourth row of a 16-pixel texture is a nice
               floorboard at room scale and graph paper when tiled across a street; three steps keeps the joint underfoot
               and takes the lattice out at distance. Verified by bytes at frame 176: seam -14 renders 90548, seam -3
               renders 90245, so this texel does reach the pavement. An asphalt swap on top of it returned 90245 again -
               identical - and was reverted as inert. */
            if ((py & 3) == 0) v -= 3;
            int i = (py * SET_TILE_PX + px) * SET_CH;
            s->floor_px[i + 0] = (uint8_t)(126 + v);
            s->floor_px[i + 1] = (uint8_t)(104 + v);
            s->floor_px[i + 2] = (uint8_t)(78 + v);
        }
    /* WALL PLANKING: 16x16, four planks wide, a darker seam on every fourth column and +-4 of per-plank variation. The
       base is the measured 104/98/122; the plank step is small on purpose, because a strong pattern at this tile size
       aliases into diagonal moire once the wall is a few metres away (the grass learned that at +-9). */
    for (int py = 0; py < SET_TILE_PX; ++py)
        for (int px = 0; px < SET_TILE_PX; ++px) {
            int plank = px / 4;
            static const int pv[4] = { 0, 4, -3, 2 };
            int v = pv[plank] + ((py * 5 + plank * SET_CH) % 5) - 2;
            if ((px & 3) == 0) v -= 16;                 /* the seam between planks */
            int i = (py * SET_TILE_PX + px) * SET_CH;
            /* WARM PLASTER, NOT LAVENDER. 104/98/122 is a blue-violet wall; under a warm key it stayed violet, and a
               violet room with a teal actor is the exact colour scheme of a default engine demo. 134/118/100 is the
               same value within a few points of luminance and reads as a lit wall. */
            s->wall_px[i + 0] = (uint8_t)(134 + v);
            s->wall_px[i + 1] = (uint8_t)(118 + v);
            s->wall_px[i + 2] = (uint8_t)(100 + v);
        }
    s->boxa_px[0] = 150;  s->boxa_px[1] = 186;  s->boxa_px[2] = 156;
    s->boxb_px[0] = 196;  s->boxb_px[1] = 152;  s->boxb_px[2] = 132;
    /* grass is its own material, not a tint on the room floor: tinting albedo 132/126/138 by (0.30,0.62,0.28) gave a
       grey-green that the key light then washed to grey, and the frame read as concrete with moss on the horizon. */
    /* Grass: 52/96/44 with a deterministic 8x8 variation, so the ground has structure instead of being one colour from the
       camera to the treeline. Deterministic by index — the film must render identically on every machine — and it stays one
       material, which is what keeps the film's look coherent across sets. */
    for (int gy = 0; gy < SET_TILE8_PX; ++gy)
        for (int gx = 0; gx < SET_TILE8_PX; ++gx) {
            /* +-3, not +-9: at 2 m tiles the larger amplitude moired into diagonal stripes across the whole lower frame,
               which is a sampling artefact and not "texture". Subtle variation survives downsampling; strong variation
               aliases. */
            static const int var[8] = { 0, 3, -2, 1, -3, 2, -1, 3 };
            int v = var[(gx + gy * SET_CH) & 7];
            int i = (gy * SET_TILE8_PX + gx) * SET_CH;
            /* 52/96/44 was a pigment, not a material: a green with almost no red or blue in it cannot survive any chroma
               gain, and this film's post gain multiplies (max-min)/max. Muted toward the mud a real lawn carries, so the
               graded frame lands inside the corpus band instead of clipping to fluoresecent. */
            s->grass_px[i + 0] = (uint8_t)(56 + v);
            s->grass_px[i + 1] = (uint8_t)(70 + v * 2);
            s->grass_px[i + 2] = (uint8_t)(42 + v);
        }
    if (getenv("WU_GRASS_TEST")) { for (int i = 0; i < SET_TILE8_PX * SET_TILE8_PX * SET_CH; i += 3) { s->grass_px[i] = 255; s->grass_px[i+1] = 0; s->grass_px[i+2] = 255; } }
    s->grass_tex.px = s->grass_px; s->grass_tex.w = s->grass_tex.h = SET_TILE8_PX;
    /* Same construction, warm earth instead of green: reference 12's night keeps its torch pools warm because the ground
       under them is sand. On grass the same light multiplies to olive, which is a material problem no amount of light fixes. */
    for (int gy = 0; gy < SET_TILE8_PX; ++gy)
        for (int gx = 0; gx < SET_TILE8_PX; ++gx) {
            static const int dv[8] = { 0, 4, -3, 2, -4, 3, -2, 5 };
            int v = dv[(gx + gy * 5) & 7];
            int i = (gy * SET_TILE8_PX + gx) * SET_CH;
            s->dirt_px[i + 0] = (uint8_t)(132 + v);
            s->dirt_px[i + 1] = (uint8_t)(106 + v);
            s->dirt_px[i + 2] = (uint8_t)(78 + v);
        }
    s->dirt_tex.px = s->dirt_px; s->dirt_tex.w = s->dirt_tex.h = SET_TILE8_PX;
    /* asphalt: 62/62/64 with +-6 of deterministic grain, so it reads as a surface with texture rather than a flat card */
    for (int i = 0; i < 64; ++i) {
        /* A MODULAR PATTERN IS NOT GRAIN. (i * 37 + (i >> 3) * 11) % 13 has period 13 in a 64-texel texture: 37 mod 13 is
           11 and gcd(11,13) is 1, so the value marches around a fixed cycle and lays out as diagonal bands. At a 0.5 m
           texel that reads as a lattice of squares on the pavement - the "grid" chased through the tile join, the UV
           origin, the shadow pass and finally a single-quad ground, all of which changed the frame without touching it.
           This is an avalanche hash instead: multiply-xor-shift on x and y separately, so neighbouring texels are
           decorrelated and there is no period to see. */
        unsigned hh2 = (unsigned)((i % 8) * 73856093) ^ (unsigned)((i / 8) * 19349663);
        hh2 ^= hh2 >> 16; hh2 *= 0x7feb352du; hh2 ^= hh2 >> 15; hh2 *= 0x846ca68bu; hh2 ^= hh2 >> 16;
        int v = (int)(hh2 % 13u) - 6;
        /* 118, not 62. The road tint (0.31) multiplies this, and 62 x 0.31 = 19/255 -- a black void that read as no
           ground at all. Asphalt under daylight reads ~90 after the key light, which needs a material around 118. */
        s->road_px[i * SET_CH + 0] = (uint8_t)(118 + v);
        s->road_px[i * SET_CH + 1] = (uint8_t)(118 + v);
        s->road_px[i * SET_CH + 2] = (uint8_t)(120 + v);
    }
    s->road_tex.px = s->road_px; s->road_tex.w = s->road_tex.h = 8;
    s->floor_tex.px = s->floor_px; s->floor_tex.w = s->floor_tex.h = 16;
    s->wall_tex.px  = s->wall_px;  s->wall_tex.w  = s->wall_tex.h  = 16;
    s->boxa_tex.px  = s->boxa_px;  s->boxa_tex.w  = s->boxa_tex.h  = 1;
    s->boxb_tex.px  = s->boxb_px;  s->boxb_tex.w  = s->boxb_tex.h  = 1;
    s->one[0] = s->one[1] = s->one[2] = 1.0f;
    /* mk_box APPENDS to the mesh it is given, so an uninitialised struct means appending to garbage — which survived
       under ASan's stack layout and segfaulted at -O2. */
    mesh_init(&s->box);
    mk_box(&s->box, v3(0.0f, 0.0f, 0.0f), v3(0.55f, 0.55f, 0.55f), 172, 142, 104);   /* cardboard, not the old green */
    return s;
}

int film_insert_aim(int set, float out[3])
{
    if (!out) return 0;
    /* NO WOODS CASE, AND THAT IS THE CORRECT ANSWER FOR THIS SET. An attempt was made to aim woods inserts at a fixed
       point on the marked trunk, but the document's own look point for those shots is already the mark (-2.43, 1.6, -2.86
       on the chalk insert) and the trunk is chosen from it; overriding it with a hardcoded point on the far side of the
       actor sent the insert looking at the wrong wood entirely. The document knows where its subject is. */
    if (set == WU_SET_SIGN) {
        /* the board's own corners, averaged: x -1.2..1.6, y 0.55..1.75, z -2.95..-4.05 */
        out[0] = 0.20f; out[1] = 1.15f; out[2] = -3.50f;
        return 1;
    }
    return 0;
}

void film_sets_free(FilmSets *s)
{
    if (!s) return;
    mesh_free(&s->box);
    mesh_free(&s->trunk);
    mesh_free(&s->tree);
    mesh_free(&s->bare);
    mesh_free(&s->branch);
    film_street_free(s);   /* the lane owns the car mesh */
    free(s);
}


int g_film_frame = -1;

void film_sets_frame(int k) { g_film_frame = k; }

void film_build_set(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                    float local, float dur, const float glow_gain[3], const Mesh *extra, V3 extra_pos, int night)
{
    (void)local;
    const int prof_bs = getenv("WU_PROF") != NULL;
    /* Attribution: which set build is running, and with what cast. Under WU_PROF only, so the
       build itself never pays for it. This is what answers "is the set rebuilt once per frame
       or once per cast" by observation instead of by reading call sites. */
    static int g_set_calls = 0;
    if (prof_bs)
        fprintf(stderr, "SETCALL f=%d n=%d extra=%p local=%.2f set=%d\n", g_film_frame, ++g_set_calls, (const void *)extra, local, shot->set);
    double bs_t0 = prof_bs ? bs_now() : 0.0, bs_t1 = 0.0;
    if (getenv("FILM_SET_DEBUG"))
        printf("film_sets: set=%d eye=(%.2f,%.2f,%.2f)\n", shot->set,
               (double)cam->eye.x, (double)cam->eye.y, (double)cam->eye.z);
    /* The floor starts BEHIND the eye if it is written as a fixed quad, and wu_tex rejects any triangle that
       crosses the eye plane — so a camera standing on the floor's near edge loses half the floor, which is
       exactly what shot 3 did (the floor collapsed to a sliver with a box hanging under it). Build the quad in
       front of THIS shot's camera instead: 0.6 m ahead of the eye out to the back wall. */
    /* ONE quad starting 0.6 m ahead left the entire bottom of the frame empty, and the empty part is FLOOR space:
       what read as a diamond-shaped lit patch was the floor's own near edge against the clear colour. The camera
       sees floor from ~0.2 m in front of its feet, so the patch has to reach there.
       A single quad cannot: `wu_tex` rejects any triangle that crosses the eye plane, so a near edge behind the
       camera collapses the floor (shot 3's sliver). So the floor is a strip of quads at GEOMETRICALLY spaced
       depths — 8 cm, 16, 32, … — which covers the bottom pixels without ever putting a corner behind the eye. */
    {
        /* The strips are the GROUND for every set, so they take the set's material and width. This loop used to run
           unconditionally with the room's floor material, which is why the woodland rendered a grey interior floor with
           the grass quad showing only as a band past the strips' reach — the floor was drawn over the ground, and the
           colour was never the bug. */
        const int woods = (shot->set == WU_SET_WOODS);
        /* STREET SETS GET ASPHALT. `floor_tex` is the ROOM's brown floor; multiplied by an asphalt tint it becomes the tan
           field that fills the bottom half of every city frame. Only the street lane switches -- stage, box and sign sets
           still stand on the room floor, which is correct for them. */
        const int city_lane = (shot->set == WU_SET_CITY || shot->set == WU_SET_RAIL || shot->set == WU_SET_WORKSHOP);
        const Tex *mat = woods ? (night ? &s->dirt_tex : &s->grass_tex)
                       : (city_lane ? &s->road_tex : &s->floor_tex);
        if (shot->set == WU_SET_CITY || shot->set == WU_SET_RAIL) mat = &s->road_tex;
        /* 14 m, not 6. At 6 the strips covered only the near ground and everything beyond them was the backdrop, which in
           the city read as a tan field the characters stood at the edge of. The ground has to reach past the subject before
           the backdrop can be anything but visible. */
        const float halfx = woods ? 16.0f : 14.0f;
        static const float step_m[] = { 0.08f, 0.16f, 0.32f, 0.64f, 1.28f, 2.56f, 5.12f, 10.24f, 20.0f, 40.0f };
        /* From the ACTUAL camera, not the shot's authored one: with --framing the eye is derived (10.8 m back for a wide), so
           a ground plane anchored on shot->cam started ahead of the camera and left a hole of sky under it. */
        /* The strips are also divided ACROSS, because one 32 m quad is rejected outright the moment the camera
           is aimed off-axis: the far corner lands behind the eye plane and tex_tri has no near clipping (it
           refuses rather than clips). A tilted camera in the woods lost the entire near ground that way — the
           frame showed sky where the grass was. Nine columns of 3.5 m keeps every tile in front of the lens
           even when the shot looks 30 degrees off the axis. */
        /* The street sets draw their own ground — road, curb, two pavements, 18 m of it in film_street.c. Running
           these strips underneath them was a second white plane a centimetre below the road, and wherever the street's
           own geometry ended the strips showed through as a blown-out white field (the frame that read as an empty
           snowfield). One ground per set. */
        const int street_set = (shot->set == WU_SET_CITY || shot->set == WU_SET_RAIL ||
                                shot->set == WU_SET_WORKSHOP);
        const int level_set = (shot->set >= WU_SET_MUSHROOM && shot->set <= WU_SET_FACTORY);
        /* the street sets paint asphalt, so they must paint on asphalt, not on the room's brown floor */
        /* THE GROUND WAS ONLY IN FRONT OF THE FILM, NOT IN FRONT OF THE CAMERA. Every strip ran from eye.z - 0.08 out
           to eye.z - 40 and spanned x in [-halfx, halfx] in WORLD axes, so the floor existed in one direction only:
           a shot that yawed past 90 degrees - themark's reverse angle at 186 - looked back at ground that had never
           been built, and the clear colour showed under the character. WU_PICK at 200,900 of frame 686 says exactly
           that: alb 0 0 0, z 1e21, i.e. no surface at all. The strips are now built in all four compass directions
           around the camera's own ground point. The street sets keep the single forward set: they paint their own
           18 m of road and a second ground under it is the snowfield this comment was written about. */
        static const float QUAD_D[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
        const int nquad = street_set ? 1 : 4;
        for (int quad = 0; quad < nquad; ++quad) {
            const float dx = QUAD_D[quad][0], dz = QUAD_D[quad][1];
            const float px = -dz, pz = dx;                  /* lateral axis in the ground plane */
            const float gx = cam->eye.x, gz = cam->eye.z;   /* the camera's own point, projected on the ground */
            float tprev = step_m[0];
        const int NX = 9;
        const float xstep = 2.0f * halfx / (float)NX;
        /* For the street sets these strips ARE the road: same proven tile-and-column layout, asphalt tint, drawn
           2 cm up so the set's kerb and pavements paint over them. Suppressing them left the near ground to a
           hand-rolled grid whose tiles near the lens project to enormous screen coordinates and rasterise to nothing,
           which is why the road read as the clear colour. */
        /* 0.30, warm: at 0.19 the asphalt rendered 12-30/255 and the bottom half of every frame was a black void the
           viewer read as "floor gone". Asphalt under a daylight key is mid-grey, not near-black. */
        /* NEUTRAL, and 0.62 not 0.30. The tint multiplies the material, so a warm 0.30 over grey asphalt produced an olive
           mud that read as no road at all. Asphalt is a neutral surface: the warmth in a street photograph comes from the
           light, not from the pigment. The pavement keeps its own warm tint, which is what makes kerb and road separate. */
        /* WARM-GREY, NOT BLUE-GREY. As a neutral-to-cool tint it rendered as a uniform dusk-blue field (60,66,96)
           against daylight buildings under the blue sky ambient -- the film looked to change hour between cuts. The
           same warm-grey as the street road tint in film_street_city.c, so whichever of the two coplanar ground
           calls wins a pixel, the road has one colour. */
        const float street_tint[3] = { 0.33f, 0.31f, 0.27f };
        const float *gtint = street_set ? street_tint : s->one;
        for (unsigned si = 1; si < sizeof(step_m) / sizeof(step_m[0]); ++si) {
            const float tnext = step_m[si];
            for (int cxi = 0; cxi < NX; ++cxi) {
                const float sa = -halfx + xstep * (float)cxi, sb = sa + xstep;
                const float sy = street_set ? 0.02f : (level_set ? -0.06f : 0.0f);
                V3 strip[4] = {
                    v3(gx + dx * tprev + px * sa, sy, gz + dz * tprev + pz * sa),
                    v3(gx + dx * tprev + px * sb, sy, gz + dz * tprev + pz * sb),
                    v3(gx + dx * tnext + px * sb, sy, gz + dz * tnext + pz * sb),
                    v3(gx + dx * tnext + px * sa, sy, gz + dz * tnext + pz * sa)
                };
                /* THE 0.25 REPEAT IS NOT THE STREET'S LATTICE, HOWEVER GOOD THE ARITHMETIC LOOKED. It maps one repeat per
                   4 m, and against an 8x8 grain that is 50 cm per texel - the exact square size on screen - so 0.25 -> 2.0
                   was tried, built and rendered: BYTE-IDENTICAL, 136330. This loop cannot be what paints the street
                   ground (the street sets draw their own, eighteen metres of it in film_street.c, which is what the
                   comment above says and what eleven inert probes now agree with). The value is back at 0.25 because the
                   same strips are the ROOM's floor in the stage, sign and box sets, where a finer repeat IS visible, and
                   shipping an unverified change to every interior to chase a street artefact is how one bug becomes six. */
                const int wr = tex_quad_uv(f, cam, mat, strip, v3(0, 1, 0), gtint, 1,
                                           (sa + halfx) * 0.25f, tprev * 0.25f,
                                           xstep * 0.25f, (tnext - tprev) * 0.25f);
                if (getenv("FILM_SET_DEBUG") && cxi == 0)
                    printf("film_sets: quad %d strip %u t %.2f..%.2f wrote %d\n", quad, si, (double)tprev, (double)tnext, wr);
            }
            tprev = tnext;
        }
        }
    }

    if (prof_bs) { bs_t1 = bs_now(); fprintf(stderr, "PROFBS ground %6.1f ms\n", 1000.0 * (bs_t1 - bs_t0)); bs_t0 = bs_t1; }
    if (shot->set == WU_SET_STAGE || shot->set == WU_SET_SIGN || shot->set == WU_SET_BOXES ||
        shot->set == WU_SET_WORKSHOP) {
        /* A ROOM, not a card. The old backdrop was one tilted quad whose bottom edge stopped 10 cm under the floor
           and whose ends stopped in mid-air, so the set read as a stage flat with the void behind it — and the dust
           in front of that void read as stars. Four walls and a lid cost six quads and remove the problem
           structurally: every camera angle now has something behind it.
           The room is fixed in world space (x ±6, z -6..+3.6, y 0..3.0), which is what a room does; the shots move
           the camera through it, which is what a camera does. */
        const float rx = 6.0f, rz0 = 3.6f, rz1 = -6.0f, ry = 3.0f;
        V3 back_q[4]  = { v3(-rx, ry, rz1), v3(rx, ry, rz1), v3(rx, 0, rz1), v3(-rx, 0, rz1) };
        tex_quad(f, cam, &s->wall_tex, back_q, v3(0, 0, 1), s->one, 1);
        V3 left_q[4]  = { v3(-rx, ry, rz0), v3(-rx, ry, rz1), v3(-rx, 0, rz1), v3(-rx, 0, rz0) };
        tex_quad(f, cam, &s->wall_tex, left_q, v3(1, 0, 0), s->one, 1);
        V3 right_q[4] = { v3(rx, ry, rz1), v3(rx, ry, rz0), v3(rx, 0, rz0), v3(rx, 0, rz1) };
        tex_quad(f, cam, &s->wall_tex, right_q, v3(-1, 0, 0), s->one, 1);

        /* PROPS, BECAUSE A STAGE IS NOT A ROOM. Two reference films measured this week (docs/research/
           MASK_MEASURED.md and the @0xFrosteeze kitchen at 80 s) both photograph rooms with a rug, framed pictures,
           ceiling beams and a hanging light in them; ours had four walls, a door and a counter, and every wide shot
           read as an empty stage. Four quads: a rug on the floor, two pictures on the back wall, and beams under the
           lid. They are deliberately cheap -- the win is that the frame has somewhere to look, not that a prop is
           modelled. */
        if (getenv("WU_NOPROPS")) goto props_done;   /* control switch: measure what the props cost */
        {
            static const float rug_t[3]  = { 0.46f, 0.16f, 0.14f };
            static const float pic_t[3]  = { 0.86f, 0.80f, 0.72f };
            static const float picf_t[3] = { 0.18f, 0.13f, 0.10f };
            static const float beam_t[3] = { 0.40f, 0.28f, 0.20f };
            /* the rug: 3.2 x 3.2 m, 12 mm proud of the floor so it never z-fights, sat where the actor's mark is */
            V3 rug[4] = { v3(-1.60f, 0.012f, -4.20f), v3(1.60f, 0.012f, -4.20f),
                          v3(1.60f, 0.012f, -1.00f), v3(-1.60f, 0.012f, -1.00f) };
            tex_quad(f, cam, &s->floor_tex, rug, v3(0, 1, 0), rug_t, 1);
            /* two framed pictures on the back wall, right of the door: frame, then the canvas inside it */
            for (int k = 0; k < 2; ++k) {
                float x0 = 0.30f + 1.05f * (float)k, x1 = x0 + 0.60f;
                float y0 = 1.30f, y1 = 1.94f;
                const float pz = rz1 + 0.03f + 0.01f * (float)k;
                V3 pf[4] = { v3(x0, y1, pz), v3(x1, y1, pz), v3(x1, y0, pz), v3(x0, y0, pz) };
                tex_quad(f, cam, &s->wall_tex, pf, v3(0, 0, 1), picf_t, 1);
                const float inset = 0.06f, pz_in = pz - 0.005f; /* picture-matte inset + proud plane */
                V3 pc[4] = { v3(x0 + inset, y1 - inset, pz_in), v3(x1 - inset, y1 - inset, pz_in),
                             v3(x1 - inset, y0 + inset, pz_in), v3(x0 + inset, y0 + inset, pz_in) };
                tex_quad(f, cam, &s->wall_tex, pc, v3(0, 0, 1), pic_t, 1);
            }
            /* three beams under the lid, running across the room */
            for (int k = 0; k < 3; ++k) {
                float z = -1.20f - 1.70f * (float)k;
                V3 bq[4] = { v3(-rx, ry - 0.02f, z + 0.14f), v3(rx, ry - 0.02f, z + 0.14f),
                             v3(rx, ry - 0.16f, z - 0.14f), v3(-rx, ry - 0.16f, z - 0.14f) };
                tex_quad(f, cam, &s->wall_tex, bq, v3(0, 1, 0), beam_t, 1);
            }
        }
    props_done:
        (void)0;

        /* THE DOOR AND THE COUNTER. The room was a floor and four walls, which is fine until a script says "there is
           one door in the hall" and "the door opened last night" and the frame has no door in it: the film4 cut showed
           THE BASEMENT over an empty room, because the set genuinely had nothing to cut to. A story set needs the one
           object the story is about, in the geometry, so a shot can point at it. Door on the back wall, left of the
           actor's mark at x=0; counter along the right wall, which is what the last two lines open onto. */
        {
            const float dz = rz1 + 0.02f;              /* 2 cm proud of the wall: no z-fighting, still reads flush */
            const float dx0 = -1.90f, dx1 = -0.96f;    /* 0.94 m wide */
            const float dy0 = 0.0f, dy1 = 2.06f;
            static const float door_t[3] = { 0.34f, 0.22f, 0.16f };
            static const float frame_t[3] = { 0.82f, 0.78f, 0.72f };
            static const float knob_t[3] = { 1.60f, 1.45f, 0.70f };
            /* frame: four thin bars, slightly proud again so the panel sits INSIDE a reveal and the silhouette
               reads as a door rather than a dark rectangle painted on the wall */
            V3 fr_t[4] = { v3(dx0 - SET_DOOR_REVEAL, dy1 + SET_DOOR_REVEAL, dz), v3(dx1 + SET_DOOR_REVEAL, dy1 + SET_DOOR_REVEAL, dz),
                           v3(dx1 + SET_DOOR_REVEAL, dy1, dz),        v3(dx0 - SET_DOOR_REVEAL, dy1, dz) };
            tex_quad(f, cam, &s->wall_tex, fr_t, v3(0, 0, 1), frame_t, 1);
            V3 fl_q[4] = { v3(dx0 - SET_DOOR_REVEAL, dy1, dz), v3(dx0, dy1, dz), v3(dx0, 0, dz), v3(dx0 - SET_DOOR_REVEAL, 0, dz) };
            tex_quad(f, cam, &s->wall_tex, fl_q, v3(0, 0, 1), frame_t, 1);
            V3 fr_q[4] = { v3(dx1, dy1, dz), v3(dx1 + SET_DOOR_REVEAL, dy1, dz), v3(dx1 + SET_DOOR_REVEAL, 0, dz), v3(dx1, 0, dz) };
            tex_quad(f, cam, &s->wall_tex, fr_q, v3(0, 0, 1), frame_t, 1);
            /* the panel */
            V3 dp_q[4] = { v3(dx0, dy1, dz), v3(dx1, dy1, dz), v3(dx1, dy0, dz), v3(dx0, dy0, dz) };
            tex_quad(f, cam, &s->wall_tex, dp_q, v3(0, 0, 1), door_t, 1);
            /* handle: a brass bar at 1.02 m, on the hinge-far side */
            const float hz = dz + 0.02f; /* handle plane */
            V3 hd_q[4] = { v3(dx1 - 0.15f, 1.06f, hz), v3(dx1 - 0.07f, 1.06f, hz),
                           v3(dx1 - 0.07f, 0.98f, hz), v3(dx1 - 0.15f, 0.98f, hz) };
            tex_quad(f, cam, &s->wall_tex, hd_q, v3(0, 0, 1), knob_t, 1);

            /* counter along the right wall: front face and top, the two that are ever in frame */
            const float cx0 = 3.10f, cx1 = 5.90f, cy = 0.92f, cz0 = -3.20f, cz1 = -1.10f;
            static const float cab_t[3] = { 0.55f, 0.50f, 0.46f };
            static const float top_t[3] = { 0.92f, 0.90f, 0.86f };
            V3 cf_q[4] = { v3(cx0, cy, cz0), v3(cx1, cy, cz0), v3(cx1, 0, cz0), v3(cx0, 0, cz0) };
            tex_quad(f, cam, &s->wall_tex, cf_q, v3(0, 0, 1), cab_t, 1);
            V3 ct_q[4] = { v3(cx0, cy + 0.05f, cz1), v3(cx1, cy + 0.05f, cz1),
                           v3(cx1, cy + 0.05f, cz0), v3(cx0, cy + 0.05f, cz0) };
            tex_quad(f, cam, &s->wall_tex, ct_q, v3(0, 1, 0), top_t, 1);
            V3 cs_q[4] = { v3(cx0, cy, cz1), v3(cx0, cy, cz0), v3(cx0, 0, cz0), v3(cx0, 0, cz1) };
            tex_quad(f, cam, &s->wall_tex, cs_q, v3(-1, 0, 0), cab_t, 1);
            /* Two objects on the counter, because a bare slab reads as a wall. A pot (dark, with a lighter rim) and a
               plate stand-up at the back: three quads each and the shot says kitchen instead of "purple block". */
            {
                static const float pot_t[3] = { 0.42f, 0.40f, 0.42f };
                static const float rim_t[3] = { 1.30f, 1.28f, 1.24f };
                const float px = 3.95f, pz = -2.60f, py = cy + 0.05f, ph = 0.17f, pr = 0.13f;
                V3 pf[4] = { v3(px - pr, py + ph, pz + pr), v3(px + pr, py + ph, pz + pr),
                             v3(px + pr, py, pz + pr),      v3(px - pr, py, pz + pr) };
                tex_quad(f, cam, &s->wall_tex, pf, v3(0, 0, 1), pot_t, 1);
                V3 pt[4] = { v3(px - pr, py + ph, pz - pr), v3(px + pr, py + ph, pz - pr),
                             v3(px + pr, py + ph, pz + pr), v3(px - pr, py + ph, pz + pr) };
                tex_quad(f, cam, &s->wall_tex, pt, v3(0, 1, 0), rim_t, 1);
                V3 pl[4] = { v3(px - pr, py + ph, pz + pr), v3(px - pr, py, pz + pr),
                             v3(px - pr, py, pz - pr),     v3(px - pr, py + ph, pz - pr) };
                tex_quad(f, cam, &s->wall_tex, pl, v3(-1, 0, 0), pot_t, 1);
                /* a plate standing against the wall, tall enough to break the counter's line */
                static const float pl_t[3] = { 1.45f, 1.42f, 1.36f };
                const float wall_z = -2.95f; /* plate plane against the wall */
                V3 dq[4] = { v3(4.95f, py + 0.24f, wall_z), v3(5.28f, py + 0.24f, wall_z),
                             v3(5.28f, py + 0.02f, wall_z), v3(4.95f, py + 0.02f, wall_z) };
                tex_quad(f, cam, &s->wall_tex, dq, v3(0, 0, 1), pl_t, 1);
            }
        }
        /* A ceiling, because without one the region above the 2.8 m wall is clear colour and the dust motes that
           happen to be in front of it read as STARS — 1200 lit points on black. The room needed a lid, not dimmer
           dust. Same geometric strip as the floor, mirrored, normal pointing down so it is lit from the rig rather
           than by a flipped normal's accident. */
        {
            static const float cstep[] = { 0.08f, 0.16f, 0.32f, 0.64f, 1.28f, 2.56f, 5.12f, 10.24f, 20.0f, 40.0f };
            float zprev = shot->cam[2] - cstep[0];
            for (unsigned si = 1; si < sizeof(cstep) / sizeof(cstep[0]); ++si) {
                float znext = shot->cam[2] - cstep[si];
                V3 ceil_q[4] = { v3(-6, 3.0f, zprev), v3(6, 3.0f, zprev), v3(6, 3.0f, znext), v3(-6, 3.0f, znext) };
                tex_quad(f, cam, &s->wall_tex, ceil_q, v3(0, -1, 0), s->one, 1);
                zprev = znext;
            }
        }
    }
    if (prof_bs) { bs_t1 = bs_now(); fprintf(stderr, "PROFBS room %6.1f ms\n", 1000.0 * (bs_t1 - bs_t0)); bs_t0 = bs_t1; }
    if (shot->set == WU_SET_SIGN) {
        /* CENTRED ON THE MARK, NOT ON THE WALL. The board used to run x -2.3..1.1 while the actor's marks sit at
           0.0..0.5, so every camera aimed at him put the sign's left third outside the frame -- measured on the
           contact sheet as "THE / DON" and "HE / OM" cut by the edge. Shifted right by a metre and a half of the
           difference: the board now spans -1.2..1.6 with the actor in front of its middle. */
        V3 board[4] = { v3(-1.2f, 1.75f, -2.95f), v3(1.6f, 1.55f, -4.05f),
                        v3(1.6f, 0.62f, -4.05f), v3(-1.2f, 0.55f, -2.95f) };
        V3 bn = v3(0.48f, 0.10f, 0.87f);
        tex_quad(f, cam, &s->sign_tex, board, bn, s->one, 1);
        tex_quad_emit(f, cam, &s->sign_tex, board, bn, glow_gain, 1);
    }
#ifndef WU_NO_MESH
    if (shot->set == WU_SET_WOODS) {
        film_woods_build(f, cam, shot, s, local, extra, extra_pos, night);
    } else {
        film_woods_leave();   /* another set: the trunk table is not this shot's world */
    }
    if (shot->set == WU_SET_CLASSROOM) {
        film_classroom_build(f, cam, shot, s, local, dur, glow_gain, extra, extra_pos, night);
    }

    if (prof_bs) { bs_t1 = bs_now(); fprintf(stderr, "PROFBS sign+woods+class %6.1f ms\n", 1000.0 * (bs_t1 - bs_t0)); bs_t0 = bs_t1; }
#ifndef WU_NO_STREET_LANE
    /* WU_SET_RAIL, WU_SET_CITY and WU_SET_WORKSHOP live in tools/film_street.c. The per-shot switches were
       already set by the host; this is the one call that used to be three hundred lines. */
    if (!getenv("WU_NO_SET"))   /* elimination switch: is that patch the street set at all? */
        film_street_draw(f, cam, shot, s, local, dur, extra, extra_pos);
    if (prof_bs) { bs_t1 = bs_now(); fprintf(stderr, "PROFBS street %6.1f ms\n", 1000.0 * (bs_t1 - bs_t0)); bs_t0 = bs_t1; }
#endif

    if (shot->set == WU_SET_BOXES) {
        /* two boxes as meshes, so the lit path is exercised next to the quads rather than instead of them */
        /* deferred frame, so the mesh must fill the G-buffer; draw_mesh_forward would shade into rgb and then be
           overwritten by shade_pass from an empty buffer. And the last two arguments are (two_sided, unlit) — the
           first version of this call passed unlit=1, so the boxes were never lit even on the forward path. */
        /* A subject that actually moves, because a blur feature cannot be judged on a film whose camera drifts a
           pixel per frame. The first box sweeps across at ~5 m/s; over a 180-degree shutter at 24 fps that is
           0.10 m of travel per frame, about ten pixels at this distance. */
        float sweep = 6.0f * (local / (dur > 0.0f ? dur : 1.0f)) - 3.0f;
        M4 m = m4_identity();
        /* row-major: translation lives in m[3]/m[7]/m[11]. Writing m[12..14] writes the bottom row of a
           projective matrix, which is why the boxes floated under the floor instead of standing on it. */
        m.m[3] = sweep; m.m[7] = 0.55f; m.m[11] = -1.1f;
        draw_mesh_deferred(f, cam, &s->box, m, 0);
        M4 m2 = m4_identity();
        m2.m[3] = 0.85f; m2.m[7] = 0.42f; m2.m[11] = -2.0f;
        draw_mesh_deferred(f, cam, &s->box, m2, 0);
        /* Shadows come from the ENGINE's shadow map, not from shadow_planar. The cheap planar version projects
           every face of a box along the light, and the overlapping sheared quads each darken the floor, so the
           room went near-black the first time — a shadow is not "the mesh again, darker". shadow_build renders
           depth from the key, shade_pixel already consults it via shadow_at(), and PCF softens the edge.
           A two-node scene is all the pass needs. */
        for (int pass = 0; pass < 1; ++pass) {
            Scene sh;
            sh.root = node_new("root", v3(0, 0, 0));
            sh.count = 0;
            if (!sh.root) break;
            /* each node owns its mesh and node_free() frees it — the first version made both nodes borrow `box`
               and then freed them, which is a double free because the same vertex arrays were released twice */
            const V3 box_sz = v3(0.55f, 0.55f, 0.55f); /* both boxes share size+colour */
            Node *na = node_new("boxA", v3(-0.9f, 0.55f, -1.1f));
            Node *nb = node_new("boxB", v3(0.85f, 0.42f, -2.0f));
            if (na) { na->has_mesh = 1; mesh_init(&na->mesh); mk_box(&na->mesh, v3(0, 0, 0), box_sz, 92, 120, 96); node_add(sh.root, na); }
            if (nb) { nb->has_mesh = 1; mesh_init(&nb->mesh); mk_box(&nb->mesh, v3(0, 0, 0), box_sz, 92, 120, 96); node_add(sh.root, nb); }
            scene_update(&sh);
            /* bias 0.06, not 0.015: at 0.015 the boxes self-shadowed into a green stipple — acne, which reads
               as a texture and is therefore easy to mistake for one. PCF 2x2 softens the silhouette without
               widening the shadow. */
            f->shadow.pcf = 2;
            f->shadow.pcf_texels = 1.0f;
            f->shadow_radius = 0.45f;    /* a light with a size: the edge gets a penumbra instead of a staircase */
            shadow_build(f, &sh, f->lights[0], v3(0.0f, 0.5f, -1.4f), 256, 62.0f, 0.060f);
            node_free(sh.root);
        }
        (void)s->boxa_tex; (void)s->boxb_tex;
    }
#endif
}
