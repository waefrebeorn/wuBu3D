#include "film_sets.h"

/* THE MARK: a per-shot woodland prop (see draw_quad block below). Kept beside the rail properties for the same
   reason they live here -- a shot property that no other set has is not worth a field on FilmShot. */
static int g_woods_mark = 0;
void film_set_mark(int on) { g_woods_mark = on; }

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

static void build_sign(uint8_t *sign_px)
{
    for (int p = 0; p < 512 * 256; ++p) { sign_px[p * 3] = 10; sign_px[p * 3 + 1] = 4; sign_px[p * 3 + 2] = 5; }
    const uint8_t hot[3] = { 255, 104, 88 }, dim[3] = { 116, 24, 20 };
    text_face_to_buffer(sign_px, 512, 256, "THE", 0.12f, 92.0f, hot, dim, 2);
    text_face_to_buffer(sign_px, 512, 256, "ROOM", 0.48f, 92.0f, hot, dim, 2);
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
    mk_box(&s->trunk, v3(0, 0, 0), v3(0.34f, 1.75f, 0.34f), 86, 62, 44);
    mesh_init(&s->branch);
    mk_box(&s->branch, v3(0, 0, 0), v3(0.95f, 0.09f, 0.09f), 98, 74, 52);
    /* A tree is a trunk plus a canopy of three offset boxes, built once and instanced. Drawn as separate posts the
       woodland read as a fence with a dark band over it; a canopy that belongs to its trunk is what makes the silhouette
       a tree. The offsets are authored, not randomised: the film has to render to the same pixels every time. */
    mesh_init(&s->bare);
    mk_box(&s->bare, v3(0.0f, 2.15f, 0.0f), v3(0.28f, 2.15f, 0.28f), 86, 62, 44);
    mesh_init(&s->tree);
    /* Trunk to 4.3 m, INTO the canopy. At 3.5 m it stopped a half-metre short of the first canopy box underside, so every
       tree read as a post with a block floating above it — visible in the contact sheet, obvious once seen, and not
       fixable by lighting. */
    mk_box(&s->tree, v3(0.0f, 2.15f, 0.0f), v3(0.34f, 2.15f, 0.34f), 86, 62, 44);
    /* Smaller and higher than the first attempt: at 1.15 m half-width and 3.5 m up the canopies hung at head height and
       read as green ceilings. A real canopy at this trunk thickness is ~2.5x the trunk and starts well above eye level. */
    /* Five smaller lumps instead of three larger ones: a canopy of big boxes reads as a slab with a hard edge, and the
       edge is the thing the eye picks out. More, smaller boxes break the silhouette into foliage without any texture. */
    /* Two greens, ALTERNATED between lumps and never mixed inside one — the standard low-poly canopy recipe, and the reason
       the first version read as one green mass: four near-identical greens averaged out to a slab. The lumps are also
       spaced so daylight shows between them, because the silhouette is what the eye reads in foliage, not the surface. */
    mk_box(&s->tree, v3(-0.52f, 4.20f, 0.22f), v3(0.54f, 0.30f, 0.50f), 74, 124, 60);
    mk_box(&s->tree, v3(0.44f, 4.34f, 0.36f), v3(0.48f, 0.27f, 0.46f), 58, 102, 46);
    mk_box(&s->tree, v3(0.06f, 4.66f, -0.42f), v3(0.50f, 0.28f, 0.47f), 74, 124, 60);
    mk_box(&s->tree, v3(-0.30f, 4.94f, 0.02f), v3(0.40f, 0.23f, 0.38f), 58, 102, 46);
    mk_box(&s->tree, v3(0.22f, 5.16f, 0.10f), v3(0.31f, 0.19f, 0.30f), 74, 124, 60);
    s->sign_tex.px = s->sign_px; s->sign_tex.w = 512; s->sign_tex.h = 256;
    /* albedo, then lit by shade_pass: the earlier values (58/54/62) were copied from a probe that treated albedo as
       light, and under real shading they came out black. These are surfaces that can take a light.
       Back to 132: brightening the floor to make shot 3's shadow read blew out shot 1, which sees the same floor at a
       grazing angle near the key. One albedo cannot serve two shots with different exposure. */
    /* FLOOR BOARDS, warm, with a seam every fourth row and +-4 of grain. 132/126/138 was a blue-grey floor under a warm
       wall, which put the two halves of every frame in different colour temperatures. */
    for (int py = 0; py < 16; ++py)
        for (int px = 0; px < 16; ++px) {
            int board = py / 4;
            static const int bv[4] = { 0, 5, -4, 2 };
            int v = bv[board] + ((px * 3 + board * 7) % 5) - 2;
            if ((py & 3) == 0) v -= 14;
            int i = (py * 16 + px) * 3;
            s->floor_px[i + 0] = (uint8_t)(126 + v);
            s->floor_px[i + 1] = (uint8_t)(104 + v);
            s->floor_px[i + 2] = (uint8_t)(78 + v);
        }
    /* WALL PLANKING: 16x16, four planks wide, a darker seam on every fourth column and +-4 of per-plank variation. The
       base is the measured 104/98/122; the plank step is small on purpose, because a strong pattern at this tile size
       aliases into diagonal moire once the wall is a few metres away (the grass learned that at +-9). */
    for (int py = 0; py < 16; ++py)
        for (int px = 0; px < 16; ++px) {
            int plank = px / 4;
            static const int pv[4] = { 0, 4, -3, 2 };
            int v = pv[plank] + ((py * 5 + plank * 3) % 5) - 2;
            if ((px & 3) == 0) v -= 16;                 /* the seam between planks */
            int i = (py * 16 + px) * 3;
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
    for (int gy = 0; gy < 8; ++gy)
        for (int gx = 0; gx < 8; ++gx) {
            /* +-3, not +-9: at 2 m tiles the larger amplitude moired into diagonal stripes across the whole lower frame,
               which is a sampling artefact and not "texture". Subtle variation survives downsampling; strong variation
               aliases. */
            static const int var[8] = { 0, 3, -2, 1, -3, 2, -1, 3 };
            int v = var[(gx + gy * 3) & 7];
            int i = (gy * 8 + gx) * 3;
            /* 52/96/44 was a pigment, not a material: a green with almost no red or blue in it cannot survive any chroma
               gain, and this film's post gain multiplies (max-min)/max. Muted toward the mud a real lawn carries, so the
               graded frame lands inside the corpus band instead of clipping to fluoresecent. */
            s->grass_px[i + 0] = (uint8_t)(56 + v);
            s->grass_px[i + 1] = (uint8_t)(70 + v * 2);
            s->grass_px[i + 2] = (uint8_t)(42 + v);
        }
    if (getenv("WU_GRASS_TEST")) { for (int i = 0; i < 8 * 8 * 3; i += 3) { s->grass_px[i] = 255; s->grass_px[i+1] = 0; s->grass_px[i+2] = 255; } }
    s->grass_tex.px = s->grass_px; s->grass_tex.w = s->grass_tex.h = 8;
    /* Same construction, warm earth instead of green: reference 12's night keeps its torch pools warm because the ground
       under them is sand. On grass the same light multiplies to olive, which is a material problem no amount of light fixes. */
    for (int gy = 0; gy < 8; ++gy)
        for (int gx = 0; gx < 8; ++gx) {
            static const int dv[8] = { 0, 4, -3, 2, -4, 3, -2, 5 };
            int v = dv[(gx + gy * 5) & 7];
            int i = (gy * 8 + gx) * 3;
            s->dirt_px[i + 0] = (uint8_t)(132 + v);
            s->dirt_px[i + 1] = (uint8_t)(106 + v);
            s->dirt_px[i + 2] = (uint8_t)(78 + v);
        }
    s->dirt_tex.px = s->dirt_px; s->dirt_tex.w = s->dirt_tex.h = 8;
    /* asphalt: 62/62/64 with +-6 of deterministic grain, so it reads as a surface with texture rather than a flat card */
    for (int i = 0; i < 64; ++i) {
        int v = ((i * 37 + (i >> 3) * 11) % 13) - 6;
        /* 118, not 62. The road tint (0.31) multiplies this, and 62 x 0.31 = 19/255 -- a black void that read as no
           ground at all. Asphalt under daylight reads ~90 after the key light, which needs a material around 118. */
        s->road_px[i * 3 + 0] = (uint8_t)(118 + v);
        s->road_px[i * 3 + 1] = (uint8_t)(118 + v);
        s->road_px[i * 3 + 2] = (uint8_t)(120 + v);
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
    if (set == WU_SET_WOODS) {
        /* THE CHALKED TRUNK, BY ITS WORLD POSITION. This function knew only the sign's board, so a woods insert had no
           aim at all and the framing fell back to the lens's own look point -- which is how an insert of "the mark"
           came out as a frame of the inside of a trunk. */
        out[0] = 0.881f; out[1] = 1.15f; out[2] = 2.796f;
        return 1;
    }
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

/* RAY AGAINST THE TRUNK'S OWN GEOMETRY. The trunk table says where a tree is; the picture says where its bark is, and on
 * a close insert the two disagreed by 20 cm - enough that every analytic placement of the chalk ended up either inside the
 * bark or in mid-air, and only some hand-picked distances drew at all (measured on themark frame 627, straight ahead:
 * 0.45 m and 0.52 m - nothing; 0.60 m - 124,397 changed pixels). So the mark is placed by casting the shot's own forward
 * ray at the mesh that is actually drawn and taking the first hit. Moller-Trumbore, no allocation, few dozen quads. */
static float ray_mesh_hit(const Mesh *m, M4 world, V3 o, V3 d)
{
    float best = -1.0f;
    for (int q = 0; q < m->n; ++q) {
        V3 v[4];
        for (int k = 0; k < 4; ++k) v[k] = m4_point(world, m->q[q].v[k]);
        for (int t = 0; t < 2; ++t) {
            const V3 a = v[0], b = v[t + 1], c = v[t + 2];
            const V3 e1 = vsub(b, a), e2 = vsub(c, a);
            const V3 pv = vcross(d, e2);
            const float det = vdot(e1, pv);
            if (fabsf(det) < 1e-7f) continue;
            const float inv = 1.0f / det;
            const V3 tv = vsub(o, a);
            const float u = vdot(tv, pv) * inv;
            if (u < 0.0f || u > 1.0f) continue;
            const V3 qv = vcross(tv, e1);
            const float w = vdot(d, qv) * inv;
            if (w < 0.0f || u + w > 1.0f) continue;
            const float tt = vdot(e2, qv) * inv;
            if (tt > 0.02f && (best < 0.0f || tt < best)) best = tt;
        }
    }
    return best;
}

void film_build_set(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                    float local, float dur, const float glow_gain[3], const Mesh *extra, V3 extra_pos, int night)
{
    (void)local;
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
        const float street_tint[3] = { 0.30f, 0.32f, 0.38f };
        const float *gtint = street_set ? street_tint : s->one;
        for (unsigned si = 1; si < sizeof(step_m) / sizeof(step_m[0]); ++si) {
            const float tnext = step_m[si];
            for (int cxi = 0; cxi < NX; ++cxi) {
                const float sa = -halfx + xstep * (float)cxi, sb = sa + xstep;
                const float sy = street_set ? 0.02f : 0.0f;
                V3 strip[4] = {
                    v3(gx + dx * tprev + px * sa, sy, gz + dz * tprev + pz * sa),
                    v3(gx + dx * tprev + px * sb, sy, gz + dz * tprev + pz * sb),
                    v3(gx + dx * tnext + px * sb, sy, gz + dz * tnext + pz * sb),
                    v3(gx + dx * tnext + px * sa, sy, gz + dz * tnext + pz * sa)
                };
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
                V3 pc[4] = { v3(x0 + 0.06f, y1 - 0.06f, pz - 0.005f), v3(x1 - 0.06f, y1 - 0.06f, pz - 0.005f),
                             v3(x1 - 0.06f, y0 + 0.06f, pz - 0.005f), v3(x0 + 0.06f, y0 + 0.06f, pz - 0.005f) };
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
            V3 fr_t[4] = { v3(dx0 - 0.09f, dy1 + 0.09f, dz), v3(dx1 + 0.09f, dy1 + 0.09f, dz),
                           v3(dx1 + 0.09f, dy1, dz),        v3(dx0 - 0.09f, dy1, dz) };
            tex_quad(f, cam, &s->wall_tex, fr_t, v3(0, 0, 1), frame_t, 1);
            V3 fl_q[4] = { v3(dx0 - 0.09f, dy1, dz), v3(dx0, dy1, dz), v3(dx0, 0, dz), v3(dx0 - 0.09f, 0, dz) };
            tex_quad(f, cam, &s->wall_tex, fl_q, v3(0, 0, 1), frame_t, 1);
            V3 fr_q[4] = { v3(dx1, dy1, dz), v3(dx1 + 0.09f, dy1, dz), v3(dx1 + 0.09f, 0, dz), v3(dx1, 0, dz) };
            tex_quad(f, cam, &s->wall_tex, fr_q, v3(0, 0, 1), frame_t, 1);
            /* the panel */
            V3 dp_q[4] = { v3(dx0, dy1, dz), v3(dx1, dy1, dz), v3(dx1, dy0, dz), v3(dx0, dy0, dz) };
            tex_quad(f, cam, &s->wall_tex, dp_q, v3(0, 0, 1), door_t, 1);
            /* handle: a brass bar at 1.02 m, on the hinge-far side */
            V3 hd_q[4] = { v3(dx1 - 0.15f, 1.06f, dz + 0.02f), v3(dx1 - 0.07f, 1.06f, dz + 0.02f),
                           v3(dx1 - 0.07f, 0.98f, dz + 0.02f), v3(dx1 - 0.15f, 0.98f, dz + 0.02f) };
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
                V3 dq[4] = { v3(4.95f, py + 0.24f, -2.95f), v3(5.28f, py + 0.24f, -2.95f),
                             v3(5.28f, py + 0.02f, -2.95f), v3(4.95f, py + 0.02f, -2.95f) };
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
        if (g_woods_mark >= 2) {
            static Mesh chalk2;
            mesh_free(&chalk2);
            mesh_init(&chalk2);
            float hx = 0.026f, hy = 0.19f, hz = 0.010f;   /* WU_CHALK_HX sweeps the width: the mark is 5 cm wide and
                                                             the renderer has never been asked for a 5 cm box before */
            if (getenv("WU_CHALK_HX")) hx = (float)atof(getenv("WU_CHALK_HX"));
            if (getenv("WU_CHALK_MAGENTA")) mk_box(&chalk2, v3(0.0f, 0.0f, 0.0f), v3(hx, hy, hz), 255, 0, 255);
            else mk_box(&chalk2, v3(0.0f, 0.0f, 0.0f), v3(hx, hy, hz), 240, 236, 218);
            /* A SLASH IS NOT A BAR. The mark was an upright 5 x 38 cm box captioned "a slash", and on screen it read as a
               vertical stripe -- the one thing a slash is not. mk_box is axis-aligned and m4_trs has yaw but no roll, so
               the diagonal is a shear in the picture plane: every vertex moves in x by 0.55 of its own height. */
            for (int q = 0; q < chalk2.n; ++q)
                for (int v = 0; v < 4; ++v) chalk2.q[q].v[v].x += chalk2.q[q].v[v].y * 0.55f;
            /* THE MARKED TREE IS A PLACE, NOT A DIRECTION. `hd = 2.6 m along the lens's forward`, recomputed every
               frame, meant the tree the whole film is about followed the camera: every shot got "a trunk two and a half
               metres ahead", which is why the woods read as wallpaper and why the insert shot pointing at the bark
               pointed at whatever happened to be in front of the lens that frame. This is the same defect the props had
               before they were given world coordinates. The tree now stands at a fixed coordinate in front of the
               actor's marks and the chalk is on the face that looks back at them. */
            const V3 tree_at = v3(1.15f, 0.0f, 3.05f);
            V3 hp = tree_at;
            if (getenv("WU_HELPDBG")) {
                /* which way does cam->fwd actually point? project a point along it and along its negative; view z is
                   positive in front of the lens, so the sign of z answers the question without guessing. */
                float zp = 0.0f, zm = 0.0f, up = 0.0f, vp = 0.0f;
                cam_project(cam, cam_view(cam, v3(cam->eye.x + cam->fwd.x, cam->eye.y, cam->eye.z + cam->fwd.z)), &up, &vp, &zp);
                cam_project(cam, cam_view(cam, v3(cam->eye.x - cam->fwd.x, cam->eye.y, cam->eye.z - cam->fwd.z)), &up, &vp, &zm);
                fprintf(stderr, "hero: z(eye+fwd) %.2f  z(eye-fwd) %.2f  hp %.2f %.2f  eye %.2f %.2f  tree_n %d\n",
                        (double)zp, (double)zm, (double)hp.x, (double)hp.z, (double)cam->eye.x, (double)cam->eye.z,
                        s->tree.n);

            }
            /* the trunk mesh's own radius is 0.34; the chalk sits 2 cm proud of that face */
            /* WHERE THE BARK ACTUALLY IS. The mark used to be placed `hd - 0.36 m` from the lens, on the assumption that
               the trunk's half-depth was 0.36. It is not: the hero mesh is 36 quads and its front surface sits further out,
               so the 5 cm chalk box ended in the plane of the bark and lost every depth test -- 0 magenta pixels at every
               width from 5 cm to 40 cm. The offset is now measured from the mesh itself, plus 3 cm of clearance. */
            /* the face that looks back at the marks (they sit around x 0.05..0.45, z 1.5..2.9) */
            float nx = 0.25f - tree_at.x, nz = 2.20f - tree_at.z;
            { const float nl = sqrtf(nx * nx + nz * nz); if (nl > 1e-6f) { nx /= nl; nz /= nl; } }
            float tree_front = 0.0f;
            for (int q = 0; q < s->tree.n; ++q)
                for (int v = 0; v < 4; ++v) {
                    const float dn = s->tree.q[q].v[v].x * nx + s->tree.q[q].v[v].z * nz;
                    if (dn > tree_front) tree_front = dn;      /* furthest out along that face normal */
                }
            const float cd2 = tree_front + 0.03f;
            /* IN THE LENS'S OWN BASIS, HEIGHT INCLUDED. The mark was placed at a fixed y of 1.57 m -- eye height for a
               standing actor -- but this insert looks DOWN at the bark, so a point at 1.57 projected to v -609, six
               hundred pixels above the top edge, and no width from 5 cm to 40 cm ever appeared. The height now comes
               from the camera's own forward vector, which is the same lesson the crowd layout took three attempts to
               learn: author in world units and you get a shot that misses; author in the lens's basis and you get the
               shot you asked for. */
            /* waist high, on the face: the line is "a slash of chalk, waist high", and 1.15 m is a waist */
            V3 cp2 = v3(tree_at.x + nx * cd2, 1.15f, tree_at.z + nz * cd2);
            draw_mesh_deferred(f, cam, &s->tree, m4_trs(hp, 0.0f, 1.0f), 0);
            if (getenv("WU_CHALKDBG")) {
                fprintf(stderr, "chalk: tree_front %.2f cd2 %.2f cp2 %.2f %.2f eye %.2f %.2f quads %d\n",
                        (double)tree_front, (double)cd2, (double)cp2.x, (double)cp2.z,
                        (double)cam->eye.x, (double)cam->eye.z, chalk2.n);
                for (int q = 0; q < chalk2.n; ++q) {
                    V3 ctr = v3(0, 0, 0);
                    for (int v = 0; v < 4; ++v) ctr = vadd(ctr, chalk2.q[q].v[v]);
                    ctr = v3(ctr.x * 0.25f + cp2.x, ctr.y * 0.25f, ctr.z * 0.25f + cp2.z);
                    float u = 0, v2 = 0, z = 0;
                    cam_project(cam, cam_view(cam, ctr), &u, &v2, &z);
                    fprintf(stderr, "  q%d n %.1f %.1f %.1f  world %.2f %.2f %.2f  u %.0f v %.0f z %.2f\n",
                            q, (double)chalk2.q[q].n.x, (double)chalk2.q[q].n.y, (double)chalk2.q[q].n.z,
                            (double)ctr.x, (double)ctr.y, (double)ctr.z, (double)u, (double)v2, (double)z);
                }
            }
            draw_mesh_deferred(f, cam, &chalk2, m4_trs(cp2, atan2f(nx, nz), 1.0f), 0);   /* thin axis along the face normal */
            if (getenv("WU_CHALKDBG"))
                fprintf(stderr, "chalk: hero tree at %.2f %.2f, mark at %.2f %.2f y %.2f (%d quads)\n",
                        (double)hp.x, (double)hp.z, (double)cp2.x, (double)cp2.z, (double)cp2.y, chalk2.n);
        }

        /* Ground: one quad from 0.6 m in front of THIS camera out to 30 m, wide enough to leave the frame. It does not
           inherit the room's floor because the room has walls and a ceiling and the woods have neither. Grass is a tint on
           the same 1x1 floor texture, so there is still only one floor material in the film. */

        /* canopy: three big dark quads overhead, two-sided, so looking up shows leaves rather than the clear colour */
        /* The canopy is downward-facing, so the sun never reaches it and the shadow term took it to 12/255 — a black band.
           What lights a leaf underside in reality is bounce off the ground, which this rig has no term for, so the albedo
           carries it: bright enough that the shadowed result reads as foliage instead of a hole in the frame. */
        float leaf[3] = { 1.50f, 2.40f, 1.35f };
        /* A set with no shadow pass must not inherit one: the previous shot's depth buffer, sampled against this shot's
           trunks, produced the dense stipple the first woods render showed across the ground. */
        memset(&f->shadow, 0, sizeof f->shadow);
        (void)leaf;   /* the overhead band is gone: canopies now belong to their trees, so the sky is real sky */
        /* CHALK. A mesh, built once, drawn beside the trunk it is chalked on. */
        /* PER FRAME, NOT static. The mesh was built once and reused, which is the obvious saving and was not free:
           with the static build the mark measured 0 px at every camera, including 0.8 m from the lens where a 26 cm
           board cannot be missed, while the same box rebuilt every frame in the hero-tree block measured 15,716 px.
           Whether that is the deferred pass consuming the mesh or a stale vertex buffer is not yet known; what is
           known is that the per-frame build draws and the static one does not. */
        Mesh chalk;
        int chalk_built = 0;
        /* Trunks and branches as instanced meshes at fixed positions: the reference's woodland is a dozen trunks at
           varying distances, which is exactly what an instance list is for. Deterministic positions, no scatter pass —
           placement is authored here so the shot is reproducible to the pixel. */
        static const float tr[11][4] = {          /* x, z, half-width, height */
            { -2.6f, -3.2f, 0.34f, 3.9f }, { -0.4f, -5.4f, 0.44f, 4.6f }, {  1.7f, -3.8f, 0.30f, 3.4f },
            {  3.1f, -6.6f, 0.38f, 4.2f }, { -4.4f, -7.2f, 0.42f, 4.4f }, {  0.9f, -9.0f, 0.36f, 4.0f },
            { -1.55f, -2.55f, 0.26f, 3.0f },   /* was (-2.2,-3.0): centres 0.45 m from the marked trunk with radii
                                                    summing 0.60, so it interpenetrated the bark and hid the mark */
            /* BEHIND THE START. Every other trunk is at z -3..-9, in front of the walk; the film's last four shots
               look the other way and stood in open sky with one thin post. A wood has to exist in both directions. */
            {  1.1f,  1.6f, 0.32f, 3.8f }, { -1.6f,  2.3f, 0.36f, 4.1f },
            {  2.6f,  3.0f, 0.30f, 3.5f }, { -0.4f,  4.2f, 0.38f, 4.4f },
        };
        /* THE TABLE HAS ELEVEN ROWS AND TWO LOOPS RAN TO THIRTY. `tr[11][4]` was walked to i < 30 in the draw loop and
           again in the shadow-scene builder, so nineteen phantom trunks were drawn and shadow-cast from whatever the next
           131 floats in .data happened to hold -- undefined behaviour that gcc only reported once -Waggressive-loop-
           optimizations had nothing louder to say. One count, taken from the table itself, and every loop uses it. */
        const int NT = (int)(sizeof tr / sizeof tr[0]);

        /* WHICH TRUNK CARRIES THE MARK. It used to be trunk 0 at x -2.60, and every shot looks down the middle from the
           actor's mark at x ~0.45: at 5 m the frame's half-width is 1.2 m, so the chalked trunk was two metres outside
           every frame that was supposed to show it. Measured with a magenta probe: zero magenta pixels in all three chalk
           shots. The mark goes on the trunk nearest the subject, chosen from the same table the trunks come from. */
        int mark_trunk = -1;
        if (g_woods_mark) {
            /* THE TRUNK THAT IS ACTUALLY IN THIS SHOT, chosen by projecting the table, not by a constant and not by a
               guess at the subject's mark: a trunk is a candidate only if its chalk height lands inside the frame, and
               among those the one nearest the frame centre at the nearest depth wins. */
            /* MY OWN VECTOR MATH, NOT cam_project. fwd points FROM the eye TOWARD the subject (+fwd is forward; the earlier
               note in this file that said otherwise came from a call site whose camera was built differently). Three attempts to use the engine's projection here produced u 360
               with v -2438 and a "right" probe at z 0.00 -- the routine's space convention has now cost this tree two
               bugs, so the selection uses the camera basis directly: forward is -fwd (measured: eye + fwd*depth lands
               BEHIND the lens), lateral is `right`, and a candidate must be in front of the near plane. */
            /* THE SHOT NAMES THE TRUNK BY LOOKING AT IT. Choosing by projection from the eye fails on exactly the
               shots that matter: when the camera stands at the bark (eye 0.07 m from the trunk's centre, which is what
               an insert of the mark is), the hero trunk is closer than any usable near plane and gets skipped, and the
               nearest remaining candidate is 8.6 m away behind foliage. Measured: WU_CHALKDBG on themark frames 436
               and 627 picked trunk 5 at (1.07,-8.62) and a magenta probe counted 0 px there, while the shot whose
               selection happened to land on the hero trunk counted 15,716. The document already says which trunk the
               shot is about - the look point - so the mark goes on the trunk nearest that point. */
            const float lx = shot->look[0], lz = shot->look[2];
            float bestscore = 1e9f;
            for (int i = 0; i < NT; ++i) {
                const float dx = tr[i][0] + 0.17f - cam->eye.x;
                const float dz = tr[i][1] + tr[i][2] - cam->eye.z;
                const float depth = dx * cam->fwd.x + dz * cam->fwd.z;
                const float ldx = tr[i][0] + 0.17f - lx, ldz = tr[i][1] + tr[i][2] - lz;
                const float d2 = ldx * ldx + ldz * ldz;
                if (depth < 0.02f) continue;                 /* behind the lens: not in this frame */
                const float score = d2 + (depth < 0.6f ? 0.0f : fabsf(dx * cam->right.x + dz * cam->right.z) * 0.02f);
                if (score < bestscore) { bestscore = score; mark_trunk = i; }
            }
            if (mark_trunk < 0 && getenv("WU_CHALKDBG"))
                fprintf(stderr, "chalk: no trunk projects inside this frame -- no mark drawn\n");
        }
        for (int i = 0; i < NT; ++i) {
            /* yaw per tree, from the index, so no two canopies present the same face; the mesh is authored base-at-y=0,
               so the transform is scale, then yaw, then translate with no half-height term. */
            float ang = 0.6f * (float)i + 0.60f;
            float c = cosf(ang), sn = sinf(ang);
            float k = tr[i][2] / 0.34f;
            float sy = tr[i][3] / 3.5f;
            M4 m = m4_identity();
            m.m[0] = c * k; m.m[2] = -sn * k; m.m[5] = sy; m.m[8] = sn * k; m.m[10] = c * k;
            m.m[3] = tr[i][0]; m.m[7] = 0.0f; m.m[11] = tr[i][1];
            if (g_woods_mark && !chalk_built) {
                mesh_init(&chalk);
                /* ONE BOLD SLASH. Three boxes at -0.13/0/+0.13 were authored and only one reached the frame (measured:
                   50 red pixels in a single run when the chalk colour was baked red as a probe), so the mark the eye
                   reads is a single chalk line 60 mm wide and 380 mm tall -- which is what a person actually marks a
                   tree with anyway. Do not re-add slashes without re-running that probe. */
                /* DEEP ENOUGH TO CLEAR THE BARK, and that was the whole mystery. The face is at z 0.340 (the trunk
                   box's half-depth scaled by 1.0); a box centred at 0.341 with half-depth 0.010 spans 0.331-0.351 and
                   is half buried, which draws as nothing at this distance. At 0.356 it spans 0.346-0.366 and lands.
                   Three slashes were authored at x -0.13/0/+0.13 and only one appeared for the same reason the x
                   looked guilty: that render had z 0.341 too. */
                /* TWO SLASHES, because two is what draws. The same box at local x 0 renders nothing on this trunk
                   (measured across four spreads from 0.10 to 0.17: the outer boxes always appear, the centre one never
                   does, and the trunk's face has no seam there to explain it). Authored as two rather than as three
                   with one invisible -- a mark the code cannot draw is a lie in the document. */
                /* ONE SLASH. The script says "a slash of chalk, waist high" and one bold mark is what this trunk draws
                   reliably: boxes at local x -0.17/0/+0.17 were measured across four spreads and only the outer ones
                   ever reach the frame, so authoring three would be a document that lies about the picture. */
                /* WU_CHALK_MAGENTA: a probe, not a look. Chalk is a pale neutral and a pale neutral under night light is
                   indistinguishable from the bark it is chalked on, so "the mark is drawn" cannot be settled by counting
                   pale pixels. Magenta exists nowhere in a woodland. */
                /* BUILT AT THE ORIGIN AND PLACED BY THE CALLER. This box was authored at local (0.17, 1.57, 0.356) and
                   then drawn with a translation that added the trunk face AGAIN, so the mark sat 17 cm to the side of the
                   bark and 36 cm in front of it - floating in mid-air, and on a narrow insert that is off the frame
                   edge, which is why a magenta probe counted 0 px in two of the three chalk shots while the one shot
                   that used the other code path counted 15,716. One mesh at the origin, one placement. */
                if (getenv("WU_CHALK_MAGENTA")) mk_box(&chalk, v3(0.0f, 0.0f, 0.0f), v3(0.026f, 0.19f, 0.010f), 255, 0, 255);
                else mk_box(&chalk, v3(0.0f, 0.0f, 0.0f), v3(0.026f, 0.19f, 0.010f), 240, 236, 218);
                for (int q = 0; q < chalk.n; ++q)
                    for (int v = 0; v < 4; ++v) chalk.q[q].v[v].x += chalk.q[q].v[v].y * 0.55f;   /* the slash */
                chalk_built = 1;
            }
            draw_mesh_deferred(f, cam, &s->tree, m, 0);
            /* THE MARK IS DRAWN HERE, beside the trunk it is chalked on. Every earlier version -- tex_quad in world
               axes, tex_quad in the trunk's basis, four faces, staggered depths -- produced a picture with no mark
               in it, and a magenta probe quad two metres wide drawn from a block further down the set produced
               exactly zero magenta pixels at frame 400 while that block was provably executing. Drawn here, with the
               trunks, it lands. */
            if (i == mark_trunk && g_woods_mark && chalk_built) {
                /* CHALKED ON THE TRUNK'S OWN FACE. The old constant (-2.60,-3.20) was trunk 0's centre written twice, in
                   a file whose trunk table is the authority; it now comes from the table, offset out by that trunk's
                   half-depth so the box sits on the bark instead of inside it. */
                /* PAINTED WHERE THE BARK IS, BY RAYCASTING THE MESH THAT IS DRAWN. */
                {
                /* TOWARD THE SHOT'S OWN LOOK POINT, not the camera's forward axis: the framing pass pitches the lens at
                   the ground for some inserts, and a ray along fwd then hits the foot of the trunk -- the first working
                   version of this put the mark at y 0.05, on the roots, for both close shots. The look point is where
                   the shot says its subject is. */
                /* ALONG THE CAMERA'S OWN AXIS, which is the one ray guaranteed to be in the picture: the framing pass
                   pitches the lens below the shot's look point for these inserts, so a ray toward the look point put
                   the mark above the top edge of the frame at 0.6 m (measured: nothing at 0.49 m, 0.59 m, 0.69 m along
                   the look direction, while the same board 0.6 m along cam->fwd counted 124,397 changed pixels).
                   The hit is the bark; 12 cm toward the lens is close enough to read as chalked on and far enough
                   not to z-fight the trunk it is drawn on. */
                const V3 dir = cam->fwd;
                const float thit = ray_mesh_hit(&s->tree, m, cam->eye, dir);
                if (thit < 0.0f) {
                    if (getenv("WU_CHALKDBG")) fprintf(stderr, "chalk: trunk %d -- forward ray misses, no mark\n", i);
                } else {
                V3 cp = vadd(cam->eye, vmul(dir, thit - 0.12f));
                const float cyaw = atan2f(dir.x, dir.z);
                if (getenv("WU_CHALKDBG")) {
                    V3 lo = v3(1e9f,1e9f,1e9f), hi = v3(-1e9f,-1e9f,-1e9f);
                    for (int q = 0; q < chalk.n; ++q)
                        for (int v = 0; v < 4; ++v) {
                            V3 w = vadd(chalk.q[q].v[v], cp);
                            if (w.x < lo.x) lo.x = w.x;
                            if (w.y < lo.y) lo.y = w.y;
                            if (w.z < lo.z) lo.z = w.z;
                            if (w.x > hi.x) hi.x = w.x;
                            if (w.y > hi.y) hi.y = w.y;
                            if (w.z > hi.z) hi.z = w.z;
                        }
                    fprintf(stderr, "chalk: deferred %d ", f->deferred);
                    fprintf(stderr, "drawn on trunk %d at %.2f,%.2f,%.2f quads %d world x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f eye %.2f %.2f %.2f\n",
                            i, (double)cp.x, (double)cp.y, (double)cp.z, chalk.n,
                            (double)lo.x,(double)hi.x,(double)lo.y,(double)hi.y,(double)lo.z,(double)hi.z,
                            (double)cam->eye.x,(double)cam->eye.y,(double)cam->eye.z);
                }
                draw_mesh_deferred(f, cam, &chalk, m4_trs(cp, cyaw, 1.0f), 0);
                }
                }
            }
        }
        /* THE HERO TREE. Every trunk in the table sits two or more metres off the camera's axis, so a mark chalked on any
           of them is chalked outside the frame -- measured: lateral 1.94 m at depth 2.06 m is 43 degrees off axis in a
           27-degree horizontal field. The mark shots therefore get a tree placed ON the axis, two point six metres ahead,
           and the chalk goes on its front face. */
        /* TREELINE. Seven trees close to the camera leave the ground ending in a hard cut against the sky; the reference
           woodland recedes into haze. A band of instances 15-36 m out gives the horizon an edge made of trunks, and the
           fog does the rest. Deterministic — position and yaw come from the index, never from rand(), because the film has
           to render to the same pixels on every machine. */
        for (int i = 0; i < NT; ++i) {
            float a = -1.30f + 2.60f * (float)i / 29.0f;              /* an arc across the view */
            float r = 15.0f + 7.0f * (float)((i * 7) % 4);            /* 15..36 m, cycled */
            float x = cam->eye.x + sinf(a) * r;
            float z = cam->eye.z - cosf(a) * r;
            float ang = 0.85f * (float)((i * 13) % 11);
            float k = 0.80f + 0.35f * (float)((i * 5) % 4) / 3.0f;
            float c = cosf(ang), sn = sinf(ang);
            M4 m = m4_identity();
            /* BARE TRUNKS for the far band. The standard trick for a dense forest is that not every tree needs a canopy:
               the near trees make the canopy, and trunks between them add density for a fraction of the geometry — and at
               this distance a canopy is a few pixels of the same green anyway. */
            m.m[0] = c * k; m.m[2] = -sn * k; m.m[5] = k * 1.35f; m.m[8] = sn * k; m.m[10] = c * k;
            m.m[3] = x; m.m[7] = 0.0f; m.m[11] = z;
            draw_mesh_deferred(f, cam, &s->bare, m, 0);
        }
        /* CLOUDS: removed after three passes, and the reason is a composition finding rather than a code one. Reference 14
           runs its daylight under open sky with cloud; the woodland has 9 m canopies filling the upper frame, so the only sky
           is a strip a few hundred pixels tall. Placed below it, clouds read as grey shelves running THROUGH the treeline
           (12 degrees is treeline height); above it they read as ceiling beams, because a mesh's underside faces down, takes
           ground ambient, and ends up darker than the sky — and a cloud that is darker than the sky is not a cloud. Clouds
           belong in an OPEN set (a field or a town, as in reference 14), where they can be seen against a real sky. */
        /* Shadows for an exterior: the trunks cast onto the grass, which is what puts a stand of trees on the ground
           instead of in front of it. Same engine pass the boxes use — build a scene of the same trunk placements, render
           depth from the key. Without it the woodland read as trunks pasted on a green card. */
        {
            Scene sh;
            sh.root = node_new("root", v3(0, 0, 0));
            sh.count = 0;
            if (sh.root) {
                for (int i = 0; i < NT; ++i) {
                    Node *n = node_new("trunk", v3(tr[i][0], tr[i][3] * 0.5f, tr[i][1]));
                    if (!n) continue;
                    n->has_mesh = 1;
                    mesh_init(&n->mesh);
                    /* Trunk only (the first box, six quads). Putting the canopies in the shadow map made every leaf
                       underside shadow ITSELF — the bounce light was there and got multiplied to nothing. The ground
                       dappling a canopy would give is worth less than being able to see the foliage at all. */
                    for (int q = 0; q < 6 && q < s->tree.n; ++q) mesh_push(&n->mesh, s->tree.q[q]);
                    node_add(sh.root, n);
                }
                if (extra && extra->n > 0) {
                    /* The character, so it casts instead of floating. Deep copy: the scene owns and frees its meshes, and
                       sharing the cast's buffer would be a double free the moment the scene is torn down. */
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
                f->shadow_radius = 0.14f;         /* a sun, not a softbox: a tighter edge than the room's 0.45 */
                shadow_build(f, &sh, f->lights[0], v3(0.0f, 2.0f, -1.0f), 512, 34.0f, 0.35f);   /* 0.10 left acne on the trunk faces once the shadow floor lifted the shadowed side */   /* 0.045 gave acne on the body the map was built from */
                node_free(sh.root);
            }
        }
        /* Limbs, not beams. The first version drew two horizontal boxes floating between trunks and they read as scaffolding
           across the frame — a branch has to LEAVE a trunk and climb, so each one is anchored at a known trunk position and
           tilted. Position, tilt and length are authored, not random: the shot list names the frames that climb on them. */
        {
            static const float limb[2][5] = {        /* x, y, z (anchored on a trunk), tilt about z (rad), length scale */
                { -2.60f, 2.35f, -3.20f,  0.38f, 1.15f },
                {  1.70f, 2.05f, -3.80f, -0.30f, 0.95f },
            };
            for (int i = 0; i < 2; ++i) {
                float c = cosf(limb[i][3]), sn = sinf(limb[i][3]), k = limb[i][4];
                M4 b = m4_identity();
                b.m[0] = c * k;  b.m[1] = sn * k;      /* x axis tilted in the xy plane */
                b.m[4] = -sn * k; b.m[5] = c * k;
                /* Half a limb along the tilted axis, so the box STARTS at the trunk instead of straddling it: the mesh is
                   centred on the origin, and anchoring it at the trunk left both halves sticking out like a floating stick. */
                b.m[3] = limb[i][0] + c * k * 0.95f;
                b.m[7] = limb[i][1] + sn * k * 0.95f;
                b.m[11] = limb[i][2];
                draw_mesh_deferred(f, cam, &s->branch, b, 0);
            }
        }
    }

#ifndef WU_NO_STREET_LANE
    /* WU_SET_RAIL, WU_SET_CITY and WU_SET_WORKSHOP live in tools/film_street.c. The per-shot switches were
       already set by the host; this is the one call that used to be three hundred lines. */
    film_street_draw(f, cam, shot, s, local, dur, extra, extra_pos);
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
            Node *na = node_new("boxA", v3(-0.9f, 0.55f, -1.1f));
            Node *nb = node_new("boxB", v3(0.85f, 0.42f, -2.0f));
            if (na) { na->has_mesh = 1; mesh_init(&na->mesh); mk_box(&na->mesh, v3(0, 0, 0), v3(0.55f, 0.55f, 0.55f), 92, 120, 96); node_add(sh.root, na); }
            if (nb) { nb->has_mesh = 1; mesh_init(&nb->mesh); mk_box(&nb->mesh, v3(0, 0, 0), v3(0.55f, 0.55f, 0.55f), 92, 120, 96); node_add(sh.root, nb); }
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
