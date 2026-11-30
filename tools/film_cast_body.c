/* film_cast_body.c - see film_cast_body.h. The figure, separated from the rig.

Everything in here answers what the character looks like. Everything left in film_cast.c answers what the
character is doing. Item 24: film_cast.c was 620 lines against a 600-line gate and the figure was 210 of them.
*/
#include "film_cast_body.h"

#include "../src/wu_mesh.h"



/* Curly hair as a deterministic cluster of small boxes around the crown: a single box reads as a helmet, and the
   reference's silhouette is a lumpy mass. Offsets come from an index, not a random seed, so two builds are identical. */
static void build_hair(Mesh *m, V3 o, float u, const unsigned char hair[3])
{
    /* Sits ON the head build_body makes: top face at 4 studs + 2 head halves = 1.96, hair mass centred just under it.
       The old hard-coded 1.52 was the head centre of a model that no longer exists, so the hair rendered as an orange
       block THROUGH the middle of the face — the "nose" the close-up showed was a hair cube. */
    const float st = 0.34f * u, hw = 0.352f * u, hh = 0.30f * u, hdp = 0.178f * u;
    const float top = o.y + 4 * st + 2 * hh - 0.01f * u;
    /* A MASS with locks, not twelve pebbles. The cluster below was twelve boxes of 0.075 head-heights, nearly all of
       them buried in the skull: at phone size the character read as BALD with an orange sliver on top. Hair is a
       silhouette — one box across the skull plus locks that break its edge. */
    unsigned char r2 = (unsigned char)(hair[0] * 84 / 100), g2 = (unsigned char)(hair[1] * 84 / 100),
                  b2 = (unsigned char)(hair[2] * 84 / 100);
    /* centred ABOVE the skull line: at top-0.02*hh with a 0.30*hh half-height the mass reached 32% of the head
       height down the forehead and read as an orange helmet over the brows */
    /* narrow and taller: at 1.02 hw x 0.21 hh the mass rendered as a flat brim — a hard hat, not hair. A blocky
       head's hair is a cap that follows the skull and is inset from its corners, so the silhouette steps. */
    mk_box(m, v3(o.x, top + 0.13f * hh, o.z - 0.02f * hdp), v3(hw * 0.92f, 0.19f * hh, hdp * 1.00f),
           hair[0], hair[1], hair[2]);
    /* a fringe: one shallow box over the brow, not the whole mass */
    mk_box(m, v3(o.x, top + 0.00f * hh, o.z + 0.92f * hdp), v3(hw * 0.94f, 0.07f * hh, 0.10f * hdp),
           hair[0], hair[1], hair[2]);
    static const float lock[9][3] = {
        {  0.00f, 0.30f,  0.06f }, { -0.40f, 0.20f,  0.10f }, {  0.40f, 0.22f,  0.08f },
        { -0.22f, 0.34f, -0.20f }, {  0.24f, 0.32f, -0.18f }, {  0.00f, 0.18f,  0.42f },
        { -0.16f, 0.14f,  0.44f }, {  0.18f, 0.12f,  0.42f }, {  0.00f, 0.10f, -0.46f },
    };
    for (int i = 0; i < 9; ++i)
        mk_box(m, v3(o.x + lock[i][0] * hw, top + lock[i][1] * hh, o.z + lock[i][2] * hdp),
               v3(0.30f * hw, (i & 1 ? 0.15f : 0.19f) * hh, 0.26f * hdp),
               i & 1 ? r2 : hair[0], i & 1 ? g2 : hair[1], i & 1 ? b2 : hair[2]);
}

/* Eyes and mouth as small dark blocks on the head's front face. A painted decal would be a texture; at these sizes a
   pair of 2 cm blocks reads the same and costs four quads. `with_mouth` is 0 when the animator draws a mouth that
   opens: a static block under a talking mouth reads as a second, smaller mouth. */
static void build_face(Mesh *m, V3 o, float u, int with_mouth, const uint8_t *skin, int mood)
{
    /* Anchored to the head build_body actually makes: 2 studs wide, 1.8 tall, 1 deep. */
    const float st = 0.34f * u, hw = 0.352f * u, hh = 0.30f * u, hdp = 0.178f * u;
    const float cy = o.y + 4 * st + hh - 0.01f * u;
    const float fz = o.z + hdp;
    const unsigned char ink[3] = { 30, 26, 28 };
    const unsigned char white_ink[3] = { 238, 234, 228 };
    /* MOOD, as one box per feature. Two boxes per brow and three per mouth were tried first and read as a row of
       dashes with gaps — at 540 px a subdivided feature is less legible than a single clean shape. So: one brow
       each, offset as a whole; one mouth, offset and resized as a whole. Sad drops the brows at the outer end by
       lowering the whole brow and lengthening the face; angry raises them into a flat line; worried splits the
       difference. */
    float brow_dy = mood == 1 ? 0.17f : mood == 2 ? -0.10f : mood == 3 ? 0.08f : 0.0f;
    float brow_h  = mood == 2 ? 0.030f : 0.038f;
    float mouth_dy = mood == 1 ? -0.16f : mood == 3 ? -0.09f : mood == 2 ? 0.06f : 0.0f;
    float mouth_w = mood == 1 ? 0.22f : mood == 2 ? 0.26f : 0.24f;
    float mouth_h = mood == 1 ? 0.030f : mood == 2 ? 0.022f : 0.026f;
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        float ex = o.x + (float)s2 * 0.36f * hw;
        float ey = cy + 0.16f * hh;
        mk_box(m, v3(ex, ey, fz + 0.004f * u), v3(0.17f * hw, 0.16f * hh, 0.006f * u),
               white_ink[0], white_ink[1], white_ink[2]);
        mk_box(m, v3(ex + (float)s2 * 0.02f * hw, ey - 0.015f * hh, fz + 0.009f * u),
               v3(0.09f * hw, 0.12f * hh, 0.006f * u), ink[0], ink[1], ink[2]);
        /* one brow, thick enough to read, sitting above the eye */
        mk_box(m, v3(ex, ey + (0.30f + brow_dy) * hh, fz + 0.007f * u),
               v3(0.19f * hw, brow_h * hh * 1.6f, 0.006f * u), ink[0], ink[1], ink[2]);
    }
    mk_box(m, v3(o.x, cy - 0.04f * hh, fz + 0.012f * u), v3(0.07f * hw, 0.07f * hh, 0.018f * u),
           (uint8_t)(skin[0] * 84 / 100), (uint8_t)(skin[1] * 80 / 100), (uint8_t)(skin[2] * 78 / 100));
    if (with_mouth)
        mk_box(m, v3(o.x, cy - 0.44f * hh + mouth_dy * hh, fz + 0.007f * u),
               v3(mouth_w * hw, mouth_h * hh * 1.8f, 0.006f * u), ink[0], ink[1], ink[2]);
}



/* A torso with a CHECKED CLOTH FRONT. The pack of skins in the references wear plaid, tweed and quilting, and a flat
   tint is the single biggest reason our characters read as toys. This pushes five faces as plain quads and the front as
   a small grid of abutting quads in two shades — abutting, not overlaid, so there is no coplanar pair to fight and no
   1-pixel seam to draw. `mix` is 0 for a plain shirt. */
static void mk_torso(Mesh *m, V3 c, V3 half, const unsigned char *col, int mix)
{
    const uint8_t r = col[0], g = col[1], b = col[2];
    const uint8_t dr = (uint8_t)(r * 84 / 100), dg = (uint8_t)(g * 84 / 100), db = (uint8_t)(b * 86 / 100);
    V3 p000 = v3(c.x - half.x, c.y - half.y, c.z - half.z), p111 = v3(c.x + half.x, c.y + half.y, c.z + half.z);
    /* back, left, right, top, bottom */
    mesh_push(m, quad_make(v3(p000.x, p000.y, p000.z), v3(p111.x, p000.y, p000.z),
                           v3(p111.x, p111.y, p000.z), v3(p000.x, p111.y, p000.z), v3(0, 0, -1), r, g, b));
    mesh_push(m, quad_make(v3(p000.x, p000.y, p000.z), v3(p000.x, p000.y, p111.z),
                           v3(p000.x, p111.y, p111.z), v3(p000.x, p111.y, p000.z), v3(-1, 0, 0), r, g, b));
    mesh_push(m, quad_make(v3(p111.x, p000.y, p000.z), v3(p111.x, p111.y, p000.z),
                           v3(p111.x, p111.y, p111.z), v3(p111.x, p000.y, p111.z), v3(1, 0, 0), r, g, b));
    mesh_push(m, quad_make(v3(p000.x, p111.y, p000.z), v3(p000.x, p111.y, p111.z),
                           v3(p111.x, p111.y, p111.z), v3(p111.x, p111.y, p000.z), v3(0, 1, 0), r, g, b));
    mesh_push(m, quad_make(v3(p000.x, p000.y, p000.z), v3(p111.x, p000.y, p000.z),
                           v3(p111.x, p000.y, p111.z), v3(p000.x, p000.y, p111.z), v3(0, -1, 0), r, g, b));
    /* front, in a grid — a TARTAN, not a chessboard. Six by five squares at 74% contrast read as a quilt: the squares
       are bigger than anything else on the character and the value swing is double what cloth does. A plaid is two
       families of thin lines over a ground, so use a fine grid and only two or three close values. */
    const int NX = mix ? 24 : 1, NY = mix ? 18 : 1;
    for (int iy = 0; iy < NY; ++iy)
        for (int ix = 0; ix < NX; ++ix) {
            float x0 = c.x - half.x + 2.0f * half.x * (float)ix / (float)NX;
            float x1 = c.x - half.x + 2.0f * half.x * (float)(ix + 1) / (float)NX;
            float y0 = c.y - half.y + 2.0f * half.y * (float)iy / (float)NY;
            float y1 = c.y - half.y + 2.0f * half.y * (float)(iy + 1) / (float)NY;
            /* three close values: the crossing bands darkest, the single bands a shade down, the ground full */
            /* THE LINES ARE THE PATTERN, NOT THE CELLS. The grid is 24x18, but the bands were keyed to %6 and %5, so
               the eye counted four lines across and three down and read a coarse quilt no matter how fine the cells
               got — which is why changing NX/NY alone changed nothing on screen. Four and three put the lines a
               quarter and a third of the way across, and 86% instead of 74% is the value step cloth actually has. */
            int band = mix ? (((ix % 4) == 0 && (iy % 3) == 0) ? 2 : (((ix % 4) == 0 || (iy % 3) == 0) ? 1 : 0)) : 0;
            uint8_t cr = r, cg = g, cb = b;
            if (band == 2) { cr = dr; cg = dg; cb = db; }
            else if (band == 1) { cr = (uint8_t)(r * 94 / 100); cg = (uint8_t)(g * 94 / 100); cb = (uint8_t)(b * 95 / 100); }
            mesh_push(m, quad_make(v3(x0, y0, p111.z), v3(x1, y0, p111.z), v3(x1, y1, p111.z), v3(x0, y1, p111.z),
                                   v3(0, 0, 1), cr, cg, cb));
        }
}

/* CANONICAL BLOCKY PROPORTIONS, from the platform these shorts are imitating rather than from taste.
 *
 * Roblox's own character specification gives the classic rig as: torso 2 x 2 x 1 studs, each arm 1 x 2 x 1, each leg
 * 1 x 2 x 1, head 1-2 studs, with the limbs sitting FLUSH — arms against the torso's sides, legs side by side under it
 * with zero thigh gap. The platform's own style notes are explicit that blocky arms end in "solid chamfered 1x2x1
 * rectangular block tips… zero human fingers", and that the legs have "no separate protruding sneakers".
 *
 * Everything that went wrong in this model came from ignoring that: a forearm + hand + shoulder-cap assembly on each
 * arm, shoes hung off each leg, a 4 cm shoulder gap. Each extra box is a seam, and at 540x960 a 1 cm box edge is a
 * one-pixel bright line — which is what the user saw as "weird lines over everything".
 *
 * One box per limb. Flush. That is the whole model.
 * Stud = 0.34 of a unit, so the figure is 5 studs / 1.70 units tall.
 */
/* Hair as named styles, because in the references hair is an object with volume and a silhouette: a side-part with a
   wave, a spiky crop, a bob with a cut edge, a shaved skull. One cluster of cubes cannot be any of those. */
static void build_hair_style(Mesh *m, V3 o, float u, const unsigned char hair[3], int style)
{
    const float st = 0.34f * u, hw = 0.352f * u, hh = 0.30f * u, hdp = 0.178f * u;
    const float top = o.y + 4 * st + 2 * hh - 0.01f * u;
    unsigned char r = hair[0], g = hair[1], b = hair[2];
    unsigned char r2 = (unsigned char)(r * 82 / 100), g2 = (unsigned char)(g * 82 / 100), b2 = (unsigned char)(b * 82 / 100);

    if (style == 3) {                       /* BOB: a slab round the back and sides, a fringe across the brow */
        mk_box(m, v3(o.x, top - 0.34f * hh, o.z - 0.35f * hdp), v3(hw * 1.06f, 0.62f * hh, hdp * 1.22f), r2, g2, b2);
        mk_box(m, v3(o.x, top - 0.02f * hh, o.z + 0.02f * hdp), v3(hw * 1.07f, 0.26f * hh, hdp * 1.18f), r, g, b);
        mk_box(m, v3(o.x, top - 0.30f * hh, o.z + 0.96f * hdp), v3(hw * 0.96f, 0.22f * hh, 0.10f * hdp), r, g, b);
        return;
    }
    if (style == 4) {                       /* SPIKY: five angled tufts, tallest in the middle */
        static const float tuft[5][3] = { { 0.00f, 0.34f, 0.00f }, { -0.34f, 0.24f, 0.10f }, { 0.34f, 0.26f, 0.06f },
                                          { -0.16f, 0.20f, -0.34f }, { 0.20f, 0.22f, -0.28f } };
        for (int i = 0; i < 5; ++i)
            mk_box(m, v3(o.x + tuft[i][0] * hw, top + tuft[i][1] * hh, o.z + tuft[i][2] * hdp),
                   v3(0.30f * hw, (0.36f - 0.03f * (float)i) * hh, 0.30f * hdp), i & 1 ? r2 : r, i & 1 ? g2 : g,
                   i & 1 ? b2 : b);
        mk_box(m, v3(o.x, top - 0.06f * hh, o.z), v3(hw * 1.02f, 0.20f * hh, hdp * 1.02f), r, g, b);
        return;
    }
    if (style == 5) {                       /* SIDE PART: a mass swept to one side with a parting line */
        mk_box(m, v3(o.x, top - 0.16f * hh, o.z), v3(hw * 1.04f, 0.42f * hh, hdp * 1.04f), r, g, b);
        mk_box(m, v3(o.x + 0.42f * hw, top - 0.02f * hh, o.z + 0.30f * hdp), v3(0.58f * hw, 0.24f * hh, 0.60f * hdp), r, g, b);
        mk_box(m, v3(o.x - 0.46f * hw, top - 0.30f * hh, o.z + 0.10f * hdp), v3(0.50f * hw, 0.34f * hh, 0.80f * hdp), r2, g2, b2);
        return;
    }
    /* style 1: the curly mass */
    static const float off[12][3] = {
        {  0.00f, -0.02f,  0.00f }, { -0.10f, -0.03f,  0.04f }, {  0.10f, -0.03f,  0.04f },
        { -0.10f, -0.03f, -0.04f }, {  0.10f, -0.03f, -0.04f }, {  0.00f, -0.03f, -0.10f },
        { -0.15f, -0.09f,  0.00f }, {  0.15f, -0.09f,  0.00f }, {  0.00f, -0.09f,  0.15f },
        { -0.07f,  0.04f,  0.02f }, {  0.07f,  0.04f,  0.02f }, {  0.00f,  0.02f, -0.07f },
    };
    for (int k = 0; k < 12; ++k) {
        float kk = (k % 3 == 0) ? 1.0f : (k % 3 == 1 ? 0.86f : 0.72f);
        /* +0.09 lifted: the cluster sat level with the skull so only the top sliver showed above it */
        V3 c = v3(o.x + off[k][0] * hw * 1.3f, top + 0.09f * u + off[k][1] * u, o.z + off[k][2] * hw * 1.3f);
        V3 hb = v3(0.26f * hw * kk, 0.10f * hh * kk, 0.26f * hw * kk);
        mk_box(m, c, hb, hair[0], hair[1], hair[2]);
    }
}

void cast_build_body(Mesh *m, V3 o, float s, const CastLook *look)
{
    mesh_init(m);
    const float u = s;
    const float st = 0.34f * u;           /* one stud */
    const float hy = 1.02f * u;           /* torso / arm centre height: 2 studs up */
    const float hd = 0.17f * u;           /* half a stud: limb half-width and torso half-depth */

    /* legs: flush side by side, inner faces touching at x = 0 — zero thigh gap, exactly as the spec has it */
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        float lx = o.x + (float)s2 * hd;
        /* 3% apart, so the centre seam reads without drawing a line: two identical flush boxes merge into one column */
        int k = s2 < 0 ? 100 : 96;
        /* 1 cm taller than the leg it replaces: the leg top face and the torso bottom face were COPLANAR and the
           same width, so they z-fought along the whole hip line and read as a bar drawn across the character.
           Interpenetrate rather than abut. */
        /* a REAL gap. Two boxes touching at x = 0 with a 3% value difference merged into one navy column: at phone
           size the character had no legs, just a slab from shoulder to ground. Narrowing each leg to 0.88 of its
           width opens a seam of background between them, which is what reads as two legs. */
        mk_box(m, v3(lx, o.y + st + 0.01f * u, o.z), v3(hd * 0.88f, st + 0.01f * u, hd),
               (uint8_t)(look->pants[0] * k / 100), (uint8_t)(look->pants[1] * k / 100),
               (uint8_t)(look->pants[2] * k / 100));
    }
    /* torso: 2 wide, 2 tall, 1 deep */
    /* exactly two studs wide, so the arms ABUT it rather than overlapping its top corner: an 8 mm overlap of
       two coplanar top faces is a z-fight, and a torso wider than the arms exposes its own top face as a
       bright strip either side of the head. */
    mk_torso(m, v3(o.x, o.y + hy, o.z), v3(2 * hd, st, hd + 0.006f * u), look->shirt, look->pattern ? 1 : 0);
    /* arms: one box each, flush against the torso sides — bare skin below a short sleeve. Flush sleeves in the shirt's
       own colour merged into the torso at this light: a 1.36 m teal slab with no arms on it. Skin arms separate
       themselves at any distance and match how these characters are drawn in the references. */
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        /* GAP, the same trick that gave the legs a seam: at 3.0*hd with a full hd half-width the arm's inner face met
           the torso's outer face exactly, and coplanar contact with a 18% value split does not read as an arm — it
           reads as a wide shirt. Nudge the centre out and narrow the arm so background shows between them. */
        float ax = o.x + (float)s2 * 3.14f * hd;
        /* NO sleeve overlay. A box 0.1% larger than the arm, stacked on the arm, is two coplanar side faces and a
           coplanar seam — it rendered as a bright line along the shoulder and a white sliver down the arm. The arm is
           one box in the shirt colour with the hand end darker, which gives a sleeve without any second surface. */
        /* same height as the torso, abutting it: abutting coplanar faces side by side do not fight, overlapping ones
           do. The head overhangs both by 4 mm and hides the seam. */
        /* 82%, not 96%. At 96% of the shirt colour and flush against the torso the arms were not visible at all: the
       character read as a wide box with a head, and the silhouette that identifies this style was gone. The value
       split is what separates the arm from the body when there is no gap and no outline to do it. */
    mk_box(m, v3(ax, o.y + hy, o.z), v3(hd * 0.86f, st, hd),
               (uint8_t)(look->shirt[0] * 82 / 100), (uint8_t)(look->shirt[1] * 82 / 100),
               (uint8_t)(look->shirt[2] * 86 / 100));
    }
    /* COLLAR. The torso's top face catches the key light and, with the head only 1 cm into it, showed as a bright
       cyan line running shoulder to shoulder either side of the head — it read as a glowing error, not a shirt. A
       thin dark box on top of the torso covers that face and reads as a collar. */
    /* OVERSIZED: at 0.99 x the torso and 1.01 x its depth the collar was smaller than the surface it was meant to
       cover, so the lit top face still showed as a bright rim all the way round it. It has to be wider and deeper
       than the torso to hide that face completely. */
    mk_box(m, v3(o.x, o.y + hy + st - 0.004f * u, o.z), v3(2 * hd * 2.04f, 0.026f * u, hd * 1.04f),
           (uint8_t)(look->shirt[0] * 62 / 100), (uint8_t)(look->shirt[1] * 62 / 100),
           (uint8_t)(look->shirt[2] * 66 / 100));
    /* Head: the loaf. Widened box with a real corner radius — the reference heads are not spheres and not blocks, and
       the corner is what makes the silhouette read as a drawn head rather than a crate with a face painted on. */
    const float hw = 0.352f * u, hh = 0.30f * u, hdp = 0.178f * u;
    /* 1 cm low, so the head's bottom face intersects the torso instead of sitting coplanar with its top face */
    const float hcy = o.y + 4 * st + hh - 0.01f * u;
    mk_rbox(m, v3(o.x, hcy, o.z), v3(hw, hh, hdp), 0.26f * hh, 7,
            look->skin[0], look->skin[1], look->skin[2]);
    if (look->hair_style >= 3) build_hair_style(m, o, u, look->hair, look->hair_style);
    else if (look->hair_style == 1) build_hair(m, o, u, look->hair);
    else if (look->hair_style == 2)
        mk_box(m, v3(o.x, hcy + hh * 0.80f, o.z), v3(hw * 1.02f, 0.24f * hh, hdp * 1.04f),
               look->hair[0], look->hair[1], look->hair[2]);
    if (look->face) build_face(m, o, u, look->face == 1, look->skin, look->mood);
}
