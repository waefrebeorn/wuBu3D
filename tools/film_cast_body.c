/* film_cast_body.c - see film_cast_body.h. The figure, separated from the rig.

Everything in here answers what the character looks like. Everything left in film_cast.c answers what the
character is doing. Item 24: film_cast.c was 620 lines against a 600-line gate and the figure was 210 of them.
*/
#include "film_cast_body.h"
#include <stdlib.h>
#include <stdio.h>

#include "../src/wu_mesh.h"



/* Curly hair as a deterministic cluster of small boxes around the crown: a single box reads as a helmet, and the
   reference's silhouette is a lumpy mass. Offsets come from an index, not a random seed, so two builds are identical. */
static void build_hair(Mesh *m, V3 o, float u, const unsigned char hair_in[3])
{
    /* HAIR RENDERS DARKER THAN ITS ALBEDO. Red hair at 200/40/60 arrives as a magenta slab: the key light plus the 1.5
       saturation lift pushes the red channel to clip while green and blue stay low, and the result is pink. 0.74 keeps the
       hue and stops the clip. */
    unsigned char hair[3] = { (unsigned char)(hair_in[0] * 74 / 100), (unsigned char)(hair_in[1] * 74 / 100),
                              (unsigned char)(hair_in[2] * 74 / 100) };
    /* Sits ON the head build_body makes: top face at 4 studs + 2 head halves = 1.96, hair mass centred just under it.
       The old hard-coded 1.52 was the head centre of a model that no longer exists, so the hair rendered as an orange
       block THROUGH the middle of the face — the "nose" the close-up showed was a hair cube. */
    /* HEAD 0.28 x 0.235 x 0.15, down from 0.352 x 0.30 x 0.178. The old head was 0.704 u wide against a torso 0.68 u
       wide -- the skull was PHYSICALLY WIDER THAN THE CHEST, which is the bobblehead read the user kept naming. All three
       builders (hair, face, body) share these constants, so they stay aligned; 0.52 u wide is 76% of the chest. */
    /* WIDTH ONLY. Height and depth go back to 0.30 / 0.178 because the animated mouth in toon_actor.c, the jaw anchor and
       the contact constants are all authored against that head -- shrinking the height silently moved the drawn mouth off
       the face and left the eyes buried. The bobblehead read came from WIDTH (0.704 u skull against a 0.68 u chest), so
       that is the one dimension to change. */
    const float st = 0.34f * u, hw = 0.250f * u, hh = 0.280f * u, hdp = 0.178f * u;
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
    /* Rounded, because the skull is: a box cap on a rounded head shows four square corners hanging over the curve,
       which is the same barrel-on-a-lid read the head itself had before mk_rbox. */
    mk_rbox(m, v3(o.x, top + 0.11f * hh, o.z - 0.02f * hdp), v3(hw * 0.94f, 0.20f * hh, hdp * 1.02f),
            0.17f * hh, 6, hair[0], hair[1], hair[2]);
    /* a fringe: one shallow box over the brow, not the whole mass */
    /* THE CAP IS A FIXED THICKNESS IN WORLD UNITS. It was 0.07 * hh, so shrinking the skull made the cap a 2 mm sheet
       that disappeared inside it -- the hero lost his hat the moment his head got smaller. 0.09 u of slab, lifted clear. */
    mk_rbox(m, v3(o.x, top - 0.030f * u, o.z), v3(hw * 1.02f, 0.090f * u, 1.02f * hdp),   /* A SHELL OVER THE SKULL, not a slab on it: centred 3 cm below the head's top and 2% larger in both spans, so it wraps the top quarter of the skull like a cap and nothing yellow shows above or behind it */   /* centred, and 96% of the skull in both spans: at 0.78 deep and pushed 10% forward the crown covered the forehead and left the back of the head bare yellow */
            0.045f * u, 10, hair[0], hair[1], hair[2]);   /* 0.068 tall with 10 segments: at 0.055 and 6 the crown was a
                                                              faceted plate, and the hair tufts poked out above it */   /* a ROUNDED crown: as a flat box the cap was a red plate lying
                                                            on the skull, with a hard corner all the way round. 3 cm of
                                                            radius turns the same slab into a cap. */
    /* A BRIM, so the thing on his head is a cap and not a headband. 1.4 cm thick on purpose: this is the box that used to
       SIGSEGV the rasteriser, and it stays in as the regression case for the non-finite guard in wu_raster.c. */
    mk_box(m, v3(o.x, top + 0.018f * u, o.z + 0.74f * hdp), v3(hw * 0.88f, 0.020f * u, 0.62f * hdp),
           (uint8_t)(hair[0] * 78 / 100), (uint8_t)(hair[1] * 78 / 100), (uint8_t)(hair[2] * 78 / 100));
    static const float lock[9][3] = {
        /* TUFTED DOWN. As authored these sat 0.10 to 0.34 of the head's half-height ABOVE the skull, which put nine
           loose boxes on top of the cap that the crown could not cover -- the red slab on the head was half cap and half
           floating hair. They hug the skull now and the cap encloses them. */
        {  0.00f, 0.12f,  0.06f }, { -0.40f, 0.08f,  0.10f }, {  0.40f, 0.09f,  0.08f },
        { -0.22f, 0.14f, -0.20f }, {  0.24f, 0.13f, -0.18f }, {  0.00f, 0.07f,  0.42f },
        { -0.16f, 0.06f,  0.44f }, {  0.18f, 0.05f,  0.42f }, {  0.00f, 0.04f, -0.46f },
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
    /* HEAD 0.28 x 0.235 x 0.15, down from 0.352 x 0.30 x 0.178. The old head was 0.704 u wide against a torso 0.68 u
       wide -- the skull was PHYSICALLY WIDER THAN THE CHEST, which is the bobblehead read the user kept naming. All three
       builders (hair, face, body) share these constants, so they stay aligned; 0.52 u wide is 76% of the chest. */
    /* WIDTH ONLY. Height and depth go back to 0.30 / 0.178 because the animated mouth in toon_actor.c, the jaw anchor and
       the contact constants are all authored against that head -- shrinking the height silently moved the drawn mouth off
       the face and left the eyes buried. The bobblehead read came from WIDTH (0.704 u skull against a 0.68 u chest), so
       that is the one dimension to change. */
    const float st = 0.34f * u, hw = 0.250f * u, hh = 0.280f * u, hdp = 0.178f * u;
    const float cy = o.y + 4 * st + hh - 0.01f * u;
    /* MIRRORED to -hdp: with features on +z the lead of film 2 rendered a completely blank skull while the crowd, built
       the same way, showed faces -- so the head is turned such that the lens sees its -z side. Drawing on -z puts the
       features where the camera is. */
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
        float ey = cy + 0.18f * hh;   /* USER: "face is low". Eyes were at 0.08 of the head's half-height -- 54% up the skull --
                                        leaving a forehead the height of the whole face above them and a chin below the mouth the
                                        eye read as a jaw. 0.18 puts the eyeline at 59% and takes the empty band off the top. */
        /* Oval eye with a round pupil. The reference faces are big white ovals and this was a square: at 540 px a
           square eye is the loudest "modelled toy" cue on the character, louder than the head shape was. */
        mk_ellipse(m, v3(ex, ey, fz + 0.006f * u), 0.19f * hw, 0.20f * hh, 20,
                   white_ink[0], white_ink[1], white_ink[2]);
        mk_ellipse(m, v3(ex + (float)s2 * 0.02f * hw, ey - 0.015f * hh, fz + 0.012f * u), 0.095f * hw, 0.115f * hh, 16,
                   ink[0], ink[1], ink[2]);
        /* one brow, thick enough to read, sitting above the eye */
        /* 0.016, and the brow used to start at 0.004 -- BEHIND the eye plane at 0.005, so where the brow's back face and
           the eye's front face overlapped they z-fought, which is the shimmer across the face. */
        mk_box(m, v3(ex, ey + (0.26f + brow_dy) * hh, fz + 0.016f * u),
               v3(0.19f * hw, brow_h * hh * 1.6f, 0.006f * u), ink[0], ink[1], ink[2]);
    }
    /* the nose spanned fz+0.003..fz+0.021 -- through every other feature plane, which is where the rest of the fighting
       came from. Centre 0.020 with half-depth 0.006 keeps it in front of the eyes and clear of them. */
    /* A NOSE THAT READS AT 540 px. At 0.07 hw it was 4 px wide and 78 % of skin -- invisible below close-up. 0.13 hw at
       68 % of skin is 8 px at phone size and still a tone, not a hole. */
    /* A NOSE NEEDS A SHADOW UNDER IT, NOT A TINT. As one box at 68% skin it was geometrically present in every frame and
       read as absent: a face-wide yellow plane with a slightly darker patch is not a nose, because the eye needs the
       silhouette break and the shadow the underside throws. Three parts now: a bridge that protrudes past the cheek plane
       (so it shades itself), a nostril shadow box under it at 44%, and two dark nostrils to pin the bottom edge. */
    mk_box(m, v3(o.x, cy + 0.085f * hh, fz + 0.024f * u), v3(0.078f * hw, 0.060f * hh, 0.010f * u),
           (uint8_t)(skin[0] * 86 / 100), (uint8_t)(skin[1] * 84 / 100), (uint8_t)(skin[2] * 82 / 100));
    mk_box(m, v3(o.x, cy + 0.032f * hh, fz + 0.017f * u), v3(0.090f * hw, 0.022f * hh, 0.007f * u),
           (uint8_t)(skin[0] * 44 / 100), (uint8_t)(skin[1] * 42 / 100), (uint8_t)(skin[2] * 42 / 100));
    for (int n2 = -1; n2 <= 1; n2 += 2)
        mk_box(m, v3(o.x + (float)n2 * 0.040f * hw, cy + 0.045f * hh, fz + 0.019f * u),
               v3(0.022f * hw, 0.016f * hh, 0.006f * u), 34, 30, 30);
    if (with_mouth)
        /* A mouth is a line, so it is drawn as a very flat ellipse: the ends taper instead of stopping square. */
        mk_ellipse(m, v3(o.x, cy - 0.34f * hh + mouth_dy * hh, fz + 0.010f * u),
                   mouth_w * hw, mouth_h * hh * 3.2f, 18, ink[0], ink[1], ink[2]);
}



/* A torso with a CHECKED CLOTH FRONT. The pack of skins in the references wear plaid, tweed and quilting, and a flat
   tint is the single biggest reason our characters read as toys. This pushes five faces as plain quads and the front as
   a small grid of abutting quads in two shades — abutting, not overlaid, so there is no coplanar pair to fight and no
   1-pixel seam to draw. `mix` is 0 for a plain shirt. */
static void mk_torso(Mesh *m, V3 c, V3 half, const unsigned char *col, int mix)
{
    /* ONE BOX AGAIN, AND THE WAIST IS IN THE SILHOUETTE.
       Two stacked boxes gave a real step at the waist and a fake bib on the chest: the shoulder box stands proud of the
       body box, so the body's front face is framed by a 1% lip, and the brim's shadow lands on the shoulder box and not
       on the body, leaving a bright rectangle with a hard edge down the middle of the shirt. That rectangle is the bib
       this film has grown and deleted four times. A garment with a seam across the chest will always paint one.

       The waist the user asked for is the OUTLINE, not a ledge: the shirt is full width top to hem, and the legs below it
       are narrower (lrad 0.60 hd against a shirt 1.85 hd wide), so the silhouette steps in at the hem. Same read, no seam,
       no bib, and still exactly one box with a fixed top and a fixed hem. */
    (void)mix;
    const float top = c.y + half.y;
    const float bot = c.y - half.y;
    /* RADIUS 0.035, NOT 0.14. Every corner radius tried so far has framed the front face: 0.20 drew a bib, 0.09 drew a
       breastplate, 0.14 drew a panel with a bevel border visible on all four sides. The cause is not the size but the
       thing itself -- a rounded box has a ring of bevel faces inset from every edge, and the key hits that ring at a
       different angle than the front face, so the front face is *outlined* no matter the radius. The reference shirts are
       hard-edged boxes. A 1 cm radius (0.035) keeps the edges from cutting the eye and stops outlining the chest. */
    /* A PLAIN BOX, NOT A ROUNDED ONE. mk_rbox subdivides every face into seg x seg quads and averages a normal per quad; on
       the front face those normals are not quite identical, and the toon ramp is a step function, so the face splits into
       two flat values along whichever quad row crosses the threshold -- at 2x supersampling the shirt showed a hard vertical
       line down the middle, half bright, half dark. A box has one normal per face and cannot do that, and the reference
       shirts are hard-edged anyway. */
    mk_box(m, v3(c.x, (top + bot) * 0.5f, c.z), v3(half.x, (top - bot) * 0.5f, half.z),
           col[0], col[1], col[2]);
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
    /* HEAD 0.28 x 0.235 x 0.15, down from 0.352 x 0.30 x 0.178. The old head was 0.704 u wide against a torso 0.68 u
       wide -- the skull was PHYSICALLY WIDER THAN THE CHEST, which is the bobblehead read the user kept naming. All three
       builders (hair, face, body) share these constants, so they stay aligned; 0.52 u wide is 76% of the chest. */
    /* WIDTH ONLY. Height and depth go back to 0.30 / 0.178 because the animated mouth in toon_actor.c, the jaw anchor and
       the contact constants are all authored against that head -- shrinking the height silently moved the drawn mouth off
       the face and left the eyes buried. The bobblehead read came from WIDTH (0.704 u skull against a 0.68 u chest), so
       that is the one dimension to change. */
    const float st = 0.34f * u, hw = 0.250f * u, hh = 0.280f * u, hdp = 0.178f * u;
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

/* ONE VALUE STEP, WITH A FLOOR. A dark garment cannot be separated by a percentage of itself: 78% of (26,41,77) is
   6/255 away from it and invisible at every size. Brightest-channel test, then either the usual darkening or an
   absolute lift of 26/255, so the sleeve is always a readable step from the shirt it hangs on. */
static inline uint8_t sleeve_step(uint8_t c, uint8_t shirt_max, int pct)
{ return (uint8_t)(shirt_max < 80 ? (c + 26 > 255 ? 255 : c + 26) : c * pct / 100); }
/* THE BLUE CHANNEL KEEPS ITS 82. The shipped split is 78/78/82 -- not a rounding artefact: dropping blue by 78 like the
   others pulls a teal sleeve toward green, and a first version of this helper did exactly that to every frame of film2.
   The percentages are passed in, so the guard changes only the garments that need a floor. */
/* 58, NOT 78. At 78% of the shirt the sleeve was 8/255 off the torso on the teal costume and the character rendered as
   one slab with a head -- measured: tinting the sleeve pure magenta showed 5,091 px of arm actually on screen, so the limbs
   were drawn and simply could not be seen. 58% is a real value break at phone size, and the same call keeps the absolute
   floor for dark shirts. */
#define SLEEVE_R(c) sleeve_step((c), shirt_max, 58)
#define SLEEVE_G(c) sleeve_step((c), shirt_max, 78)
#define SLEEVE_B(c) sleeve_step((c), shirt_max, 82)

void cast_build_body(Mesh *m, V3 o, float s, const CastLook *look)
{
    mesh_init(m);
    const float u = s;
    const float st = 0.34f * u;           /* one stud */
    /* THE PELVIS SITS 6 cm HIGHER THAN THE OLD RIG. Measured on the contact sheet: every figure read as squatting on an
       invisible chair, because the torso and the legs are both 2*st and the hem covers the top 0.10 u of the leg, so only
       37% of the height was leg against a human 48%. Everything above the hip moves up by the same 0.06 u the legs gain, so
       the head-to-shoulder relation that was tuned constant by constant is untouched -- this is a lift, not a re-proportion. */
    const float LIFT = 0.12f * u;   /* 0.12: 0.06 left the legs shorter than the torso (0.72 of it, measured in frame 400) and the
                                   figure still squatted; half the lift goes into each end of the leg capsule, so the feet stay planted */
    const float hy = 1.07f * u + LIFT;
    /* TORSO HALF-HEIGHT, SEPARATE FROM st. st drives where the legs start and the torso is half of the figure; one constant
       for both means the leg-to-torso ratio cannot be changed at all, and it measured 0.72 (legs shorter than torso) in
       frame 400 however far the pelvis was lifted. 0.30 against st's 0.34 shortens the shirt by 8 cm and leaves the legs
       where they are -- the head comes down with the collar so the figure loses height at the top, not at the feet. */
    const float tst = 0.30f * u;           /* +0.05: the collar must rise INTO the head, or a sliver of background shows between the skull and the shoulders */
    const float hd = 0.17f * u;           /* half a stud: limb half-width and torso half-depth */

    /* CONTACT PATCH. A 2 mm slab of near-black under the feet, inside the cast mesh so it moves with him and depth-tests
       against the road like every other part of him. shadow_planar will not draw a projected surface within 3 cm of its
       own plane -- it skipped every attempt at 4, 6 and 20 mm and only drew at 36 mm -- so the gap under the shoes cannot
       be closed by lowering the projection. A real quad at the feet sidesteps the contract entirely. */
    /* two discs, not a box: a rectangle under the feet read as a plate of black glass. A 16-gon of 1 mm with a smaller
       darker 16-gon on top gives the falloff a projected silhouette would have had, without the 3 cm lift it requires. */
    /* DARK, not grey. A light blob reads as a glow on the dark road and as nothing on the white stripe; a shadow has to be
       darker than whatever it lands on, so 32/29/32 darkens the crosswalk and disappears into the asphalt the way a real
       contact shadow does. mk_cone emits side faces only -- no caps -- so a flat cylinder is a sliver with nothing in it. A very shallow cone
       (34 cm at the ground, 2 cm at 4 mm up) has real upward-facing geometry: it reads as a soft gradient blob, which is
       the closest thing to a projected silhouette the primitives can give without one. */
    /* rt = 0, a true apex. At 2 cm the top ring left a pinhole exactly where the fan converges, and through it the
       crosswalk showed as a white diamond at the centre of the shadow -- visible at 4x, and the kind of speck that reads
       as a stuck pixel at 1x. */
    /* AT `o`, not at the world origin. This line said (0, 0.004, 0.05) and every cast built anywhere else left its
       contact patch two metres behind: `film_cut` builds at x -0.55, z -2, so the blob sat at the room's centre while
       the figure stood at the back — and the silhouette probe counted it as part of the subject, which is why the
       framing self-check printed 0.479 for a 0.32 request for as long as it has existed. Measured on the mesh: built at
       (0,0,-2) the body spanned z -2.19..0.41 — 2.63 m deep for a 0.72 m body. */
    /* COOL, NOT NEUTRAL. 32/29/32 is neutral on paper and rendered BROWN, because the key light here is warm and multiplies
       whatever the material is: a neutral albedo times a warm key lands on the warm side of grey, so every contact patch in
       all 23 shots read as a mud puddle with the character standing over a hole. Biasing the albedo blue (16/22/38) cancels
       the key and lands the patch where a shadow belongs -- darker AND cooler than the pavement it sits on. */
    /* THREE PATCHES, NOT ONE ELLIPSE. A single 0.34 disc reads as a hole no matter what colour it is, because a real contact
       shadow is darkest where the feet are and fades outward. A broad faint patch plus two darker ones under the feet gives
       that falloff with the primitives available: the eye reads two feet touching the ground, not a puddle. */
    /* THE BLOB IS AMBIENT OCCLUSION NOW, NOT A SHADOW. These three cones were authored when the engine drew no character
       shadow at all, so they had to be near-black (13/17/30) to read as contact -- and on the rail platform they rendered
       as a hole: measured minimum luma under his feet was **0**, pure black, while the floor around it sat at 77. Lightened
       to a shade that reads as AO, because the projected shadow now exists and carries the shape. */
    mk_cone(m, v3(o.x, 0.0040f, o.z + 0.05f), 0.30f, 0.0f, 0.0040f, 24, 58, 62, 88);
    mk_cone(m, v3(o.x - hd * 0.62f, 0.0055f, o.z + 0.05f), 0.16f, 0.0f, 0.0040f, 20, 34, 40, 66);
    mk_cone(m, v3(o.x + hd * 0.62f, 0.0055f, o.z + 0.05f), 0.16f, 0.0f, 0.0040f, 20, 34, 40, 66);

    /* PELVIS. The torso's bottom cap faces straight down, so it takes no key light and renders near-black: a dark band
       under the shirt that reads as the body having vanished at the waist. The leg capsules cannot cover it -- the torso is
       2.20 hd wide and the legs are two 1.24 hd cylinders with air outside them. A trouser-coloured block fills the band
       with cloth, so the eye sees shirt, then trousers, then legs, with no void between. */
    /* HEIGHT IS THE WHOLE ARGUMENT. st is a HALF-height (0.34u), so the hips sit at hy - st = 0.73u, not at st. The first
       attempt centred the block on st - 0.01u and it rendered as a bright bar across the knees. Spans 0.64u..0.76u here:
       it overlaps the torso's bottom cap (0.73u) and the leg tops (0.75u) and draws nothing below the hip line. */
    /* NO HIP PIECE, and this is the fifth version of this geometry, so here is why the other four failed. The shirt is a
       closed loft: it has a downward-facing bottom cap, and a hip mesh was added to hide it. Every hip mesh is a slab
       between two vertical masses, so it always reads as a band -- near-black with trouser colour (a hole), pale with a
       lifted colour (a belt), and lit across its top ring at any width wider than the hem (a ledge). The premise was
       wrong: the cap is only visible from BELOW the hem, and the lens sits at chest height on a 1.7 m figure, so it
       never sees it. The shirt now hangs over the top of the legs and the legs run straight out of it, which is what the
       reference rigs do and what the person looks like. */


    /* THE CROTCH PLUG IS GONE WITH THE LOFT. It existed only because the loft's bottom cap was culled and the interior was
       open to the street. A closed solid has no interior to plug. */
   /* 68%: at full trouser colour the plug is a forward-facing face lit
                                                        square by the key, so it read as a bright blue wedge between the
                                                        thighs. It is the inside of the garment; it should be the darkest
                                                        thing at the waist, not the brightest. */

    /* legs: flush side by side, inner faces touching at x = 0 — zero thigh gap, exactly as the spec has it */
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        /* A STANCE, NOT A MIRROR. Both legs at the same offset with shoes at the same 0.26 hd put the figure in a perfect
           mirror and he read as a mannequin on a stand -- critics 16 and 17 (no line of action, no weight). One leg 2 cm
           wider and 3 cm further forward breaks the symmetry the way people actually stand, and it costs two numbers. */
        float lx = o.x + (float)s2 * (s2 < 0 ? hd * 1.20f : hd * 1.15f);   /* 1.20/1.15, from 1.02/0.97: at the old
                                      spacing the two legs' inner faces were 0.14 m apart and read as ONE navy column with a seam
                                      drawn on it. Two legs need a gap you can see sky through. */
        float lz = o.z + (s2 < 0 ? 0.030f * u : -0.012f * u);
        /* 3% apart, so the centre seam reads without drawing a line: two identical flush boxes merge into one column */
        int k = s2 < 0 ? 100 : 96;
        /* 1 cm taller than the leg it replaces: the leg top face and the torso bottom face were COPLANAR and the
           same width, so they z-fought along the whole hip line and read as a bar drawn across the character.
           Interpenetrate rather than abut. */
        /* a REAL gap. Two boxes touching at x = 0 with a 3% value difference merged into one navy column: at phone
           size the character had no legs, just a slab from shoulder to ground. Narrowing each leg to 0.88 of its
           width opens a seam of background between them, which is what reads as two legs. */
        /* CAPSULE leg, same language as the arm: a limb is a tube with a rounded end, not a slab. The box leg had a
           hard 90-degree bottom edge that read as the character being cut off at the shin. */
        float lrad = hd * 0.60f;   /* 0.60, from 0.66: the hips have to be visibly narrower than the shirt hem or the waist\n                                      disappears into the fabric. 0.66 filled the hip line edge to edge. */
        /* +0.06u, SO THE LEG ENTERS THE TORSO. With lhh = st - lrad the leg's top sat at 2*st + 0.01u = 0.69u while the
           torso's bottom cap sat at hy - st = 0.73u: a 0.04u band of background and shadow straight across the hips, which
           reads as the body having vanished between shirt and trousers. Extending the leg upward rather than dropping the
           torso keeps the collar-to-head relation the head constants were tuned against. */
        /* DRAWN TO THE SHIRT, NOT TO A GUESS. Measured with the probe: the leg's top was at 0.740 and the shirt's hem at
           1.124 -- a 38 cm hole straight through the character, and with the old full-width torso the arms and the width of
           the shirt happened to sit in front of it, so it read as a shadow. Narrowing the body exposed it immediately.
           The leg is now built from the hem down: capsule top == mk_torso's bottom, capsule bottom == the ground, and the
           centre follows. Neither end is a constant. */
        const float torso_bot = o.y + hy - tst;                  /* the shirt's hem: mk_torso's c.y - half.y */
        float lhh = 0.5f * (torso_bot - o.y) - lrad;
        if (lhh < 0.02f * u) lhh = 0.02f * u;
        const float leg_cy = o.y + lrad + lhh;
        if (getenv("TORSO_DEBUG"))
            fprintf(stderr, "leg: centre %.3f half %.3f r %.3f -> top %.3f (torso_bot %.3f)\n",
                    (double)leg_cy, (double)lhh, (double)lrad, (double)(leg_cy + lhh + lrad), (double)torso_bot);
        /* BOX LEGS, MATCHING THE BOX SLEEVES AND TORSO. Capsules read as soft trousers under a hard shirt and were the last
           round thing on a body that is otherwise all boxes. The old objection -- a box leg's 90-degree bottom edge reads as
           the character cut off at the shin -- is gone: there is a shoe there now to end the limb. */
        mk_box(m, v3(lx, leg_cy, lz), v3(lrad, lhh + lrad, lrad),
                   (uint8_t)(look->pants[0] * k / 100), (uint8_t)(look->pants[1] * k / 100),
                   (uint8_t)(look->pants[2] * k / 100));
        /* SHOE. No feet was a rule taken from the platform's own character spec ("no separate protruding sneakers"), and
           it is right for a blocky avatar seen cropped at the waist. At full-body framing a rounded tube with nothing
           under it reads as unfinished, and the reference figures that show the ground all stand in something. A shoe is
           0.09 u tall, wider than the leg and pushed forward, which is the whole of it. */
        /* A SNEAKER, NOT A DARK STUB. At 46% of the trouser colour the shoe was a small dark block barely wider than the leg,
           so at full-body framing the figure still appeared to end in two cylinders -- the change was invisible. A light
           neutral shoe gives the eye an ankle line, and it is longer and wider so the silhouette says "foot" from the front. */
        mk_rbox(m, v3(lx, o.y + 0.084f * u, lz + 0.20f * hd), v3(hd * 0.52f, 0.072f * u, hd * 0.86f),
                0.018f, 4, 196, 198, 204);   /* 0.018 and 4 segments: the old radius was 0.34 of a half-width on a
                                                  0.072 half-height, which is a full capsule -- the sneakers rendered as
                                                  white pebbles. A shoe is a box with a soft edge. */   /* narrower and less forward: at 0.76 x 0.98 the sneaker was 1.5x the
                                                    leg's width and stuck out past it on both sides, which read as clown
                                                    shoes on a body that is now all boxes */
        mk_rbox(m, v3(lx, o.y + 0.020f * u, lz + 0.20f * hd), v3(hd * 0.56f, 0.014f * u, hd * 0.91f),
                0.010f, 4, 138, 141, 148);
    }
    /* torso: 2 wide, 2 tall, 1 deep */
    /* exactly two studs wide, so the arms ABUT it rather than overlapping its top corner: an 8 mm overlap of
       two coplanar top faces is a z-fight, and a torso wider than the arms exposes its own top face as a
       bright strip either side of the head. */
    /* SHOULDERS TWICE THE HEAD, not 1.17x. At 2*hd the torso was 0.68 u against a 0.58 u skull, so the figure read as a
       fridge: a box on a box of nearly the same width. Real shoulders are close to two head widths; 2.7*hd gives 1.84x and
       the arms then have somewhere to hang from. */
    /* A TAPER, NOT A SLAB. One box of uniform half-extent gives square shoulders and a waist as wide as the chest, which is
       why the figure kept reading as a fridge however the arms were placed. Two stacked boxes: chest at 2.35 hd, waist at
       1.90 hd, overlapping by 0.2 st so there is no seam to draw. */
    /* ONE BOX, 2.20 hd. The taper was tried twice -- two stacked slabs, then three -- and both read as ARMOUR PLATING: each
       box has its own rounded edge, and every junction between two rounded boxes draws a ledge with a shadow under it. A
       taper is a continuous surface, so it needs a loft (a quad strip whose width varies with height), not boxes stacked.
       Until that primitive exists, one box is honest: 2.20 hd is between the chest and waist widths the taper wanted. */
    /* 1.85 hd HALF-WIDTH, DOWN FROM 2.20. Measured on the frame: the head is 110 px wide and the shirt was 230, so the torso
       was 2.1 heads across and the character read as a slab with paddles hung on it -- the "bad proportions" read, and the
       single biggest thing between this and the reference rigs, where the chest is about 1.5 heads. At 1.85 the chest is
       1.55 heads and the arms can hang from a shoulder instead of from a wall. */
    mk_torso(m, v3(o.x, o.y + hy, o.z), v3(1.85f * hd, tst, hd + 0.006f * u), look->shirt, look->pattern ? 1 : 0);
    /* arms: one box each, flush against the torso sides — bare skin below a short sleeve. Flush sleeves in the shirt's
       own colour merged into the torso at this light: a 1.36 m teal slab with no arms on it. Skin arms separate
       themselves at any distance and match how these characters are drawn in the references. */
    for (int s2 = -1; s2 <= 1; s2 += 2) {
        /* GAP, the same trick that gave the legs a seam: at 3.0*hd with a full hd half-width the arm's inner face met
           the torso's outer face exactly, and coplanar contact with a 18% value split does not read as an arm — it
           reads as a wide shirt. Nudge the centre out and narrow the arm so background shows between them. */
        /* 2.45, not 3.14. At 3.14 the capsule's inner edge sat 0.56 hd clear of the torso, so the arm was a floating
           tube with a gap at the shoulder -- visible in every render since the arms became capsules, and the reason they
           read as handles. At 2.45 the inner edge overlaps the torso by 0.13 hd: attached, still separate in silhouette. */
        /* 1.45, NOT 2.45. The comment above claimed 2.45 put the arm's inner edge 0.13 hd INTO the torso; the arithmetic
           says otherwise: 2.45 hd - 0.58 hd (arm radius) leaves the inner edge at 1.87 hd, and the torso's outer face is
           at 1.00 hd, so the arms hung 0.87 hd -- 15 cm at human scale -- clear of the body. That is the "wings" defect
           visible in every clip, and the previous fix moved it from 3.14 to 2.45, which shortened the gap without closing
           it. Touch needs 1.00 + 0.58 = 1.58 hd; 1.45 overlaps by 0.13 hd as the comment intended all along. */
        /* 2.62 hd, and the arithmetic that matters is the TORSO's: mk_torso takes HALF-EXTENTS and is called with
           (2*hd, st, hd), so the torso's side face is at 2.0 hd, not 1.0. Every previous value was measured against 1.0:
           3.14 left a 0.56 hd gap (the "wings"), 2.45 put the arm's inner edge 0.13 hd INSIDE the body (invisible), and
           1.45/1.62 buried it completely ("nobody has arms"). Touch needs 2.0 + 0.58 = 2.58 hd; 2.62 sits just clear,
           and the 84% colour split below draws the seam. */
        /* 2.98 hd AND DOWN TO MID-THIGH. At 2.62 the arm's inner edge cleared the torso by 0.04 hd -- about 7 mm, under a
           pixel at phone size -- and the capsule was only as tall as the torso, so the character rendered as a rounded box
           with no limbs at all. This is the third time an arm offset was tuned against a face plane and lost: the value
           that works is the one that leaves VISIBLE BACKGROUND between arm and body, 2.98 hd here, with the hand ending at
           mid-thigh instead of at the waist. */
        /* 2.44 hd, AND THE REASON IS A ONE-PIXEL SPIKE. A scanline across the chest at row 480 read
           ... 0,128,160 / 0,243,248 / 0,111,144 ... -- a single pixel jumping to near-white cyan with red at 0, exactly
           where the arm's silhouette crosses the torso's. Two interpenetrating surfaces at a grazing angle tie on depth, so
           which one wins is a coin flip per pixel and the shading pulls a normal from one while the depth came from the
           other. Moving the arm out to 2.44 hd separates the two silhouettes so the crossing line is gone rather than
           fought over. */
        /* 2.24 hd: BURY the joint. At 2.44 the arm's inner wall (2.44 - 0.46 = 1.98 hd) sits tangent to the torso's side
           face at 2.0 hd, and two tangent surfaces tie on depth; the tie flips per pixel and leaves a dotted bright line
           down the sleeve. At 2.24 the wall is 0.26 hd inside the torso, so the intersection curve is buried in solid
           geometry and the only arm surface on screen is the part outside the body. Too far out was the "wings" defect,
           too far in is invisible -- 2.24 is inside with 0.26 hd to spare. */
        float ax = o.x + (float)s2 * 2.90f * hd;   /* with arad 0.58 the inner edge is 1.52 hd, still inside the 1.85 hd torso: the joint
                                                      stays buried. 2.15 with the thinner sleeve left a visible notch at the shoulder. */
        /* NO sleeve overlay. A box 0.1% larger than the arm, stacked on the arm, is two coplanar side faces and a
           coplanar seam — it rendered as a bright line along the shoulder and a white sliver down the arm. The arm is
           one box in the shirt colour with the hand end darker, which gives a sleeve without any second surface. */
        /* same height as the torso, abutting it: abutting coplanar faces side by side do not fight, overlapping ones
           do. The head overhangs both by 4 mm and hides the seam. */
        /* 82%, not 96%. At 96% of the shirt colour and flush against the torso the arms were not visible at all: the
       character read as a wide box with a head, and the silhouette that identifies this style was gone. The value
       split is what separates the arm from the body when there is no gap and no outline to do it. */
    /* CAPSULE, not a slab. The arm was a box exactly as tall as the torso and flush to it, so at any size the
       silhouette was one wide rectangle with a 1-pixel seam -- no shoulder, no taper, no end. The reference arms are
       tapered tubes that stop in a rounded cap, which is what a capsule is. Radii chosen so the arm is narrower than
       the old box: narrower reads as a limb, wider reads as part of the shirt. */
    {
        float arad = hd * 0.58f;   /* 0.58, from 0.70. At 0.70 each sleeve was 38% of the torso's width and stood proud of
                                      the chest on both sides: the arms read as two bolsters with the shirt hung between them, and
                                      the lit strip between them read as a bib for the sixth time. 0.58 is 31% of the torso. */   /* 0.70, up from 0.55. At 0.55 the sleeve was a thin strip inside the box's silhouette and read as one of the box's side panels. An arm has to be thick enough to be a limb at film scale */   /* a third slimmer than 0.52: 12% was invisible, and at 0.52 each arm was 30% of torso width */
        /* a LOWER shoulder and a longer arm: 1.32 u down to 0.40 u is shoulder-to-mid-thigh, which is what makes a
           silhouette read as a person rather than a torso with handles */
        /* CAPSULE LENGTH IS 2*ahh + 2*arad. At 0.46 the arm ran 1.22 u -- longer than the 0.68 u torso -- so it read as a
           column beside the hip rather than a limb. Shoulder 1.36 to mid-thigh 0.45 is 0.91 u, which is ahh 0.30 at this
           radius. */
        float ahh = 0.151f * u;   /* 2*(ahh+arad) is the arm length. 0.34 made it 0.92 u -- shoulder 1.44 down to 0.52,
                                     which is the knee: the hands hung beside the shins. 0.151 puts the sleeve's end on the
                                     hem at 0.89 and the mitts at 0.89 with them. */
        /* A BOX SLEEVE, NOT A CAPSULE. The capsule's rounded top sat beside the shirt's flat top and read as a puff sleeve --
           a dome vented onto the shoulder -- and its round side merged into the shirt's flat face at the join with no edge
           anywhere. The reference arms are rectangular tubes that hang straight off a rectangular torso. Same extents, so
           every other number here still holds: the top is 1.44, five centimetres under the shirt's 1.49 shoulder line, and
           the sleeve now starts where the shoulder ends. */
        const uint8_t shirt_max = (uint8_t)(look->shirt[0] > look->shirt[1]
                                   ? (look->shirt[0] > look->shirt[2] ? look->shirt[0] : look->shirt[2])
                                   : (look->shirt[1] > look->shirt[2] ? look->shirt[1] : look->shirt[2]));
        mk_box(m, v3(ax, o.y + 1.17f * u, o.z), v3(arad, ahh + arad, arad),
                   /* 86%, up from 70. 70 was set when the arms had no gap and had to be forced apart by value; the gap
                      does that job now, and 70 renders the sleeves as a different, darker garment -- navy against teal.
                      86 is the same shirt with a shading break. */
                   SLEEVE_R(look->shirt[0]), SLEEVE_G(look->shirt[1]), SLEEVE_B(look->shirt[2]));
        /* AND ON A DARK SHIRT THE SLEEVE IS LIGHTER, NOT DARKER. 78% of navy is navy: the second character's shirt is
           (26,41,77), so his sleeve is (20,31,63) -- a 6/255 step that no film frame shows, and he stood in shot 21 as a
           head on a slab with two hands floating beside him. A percentage has no floor, so below a threshold the split
           goes the other way and gets an absolute lift instead: the arm is still a different value, which is the whole
           job. The threshold is on the shirt's brightest channel, not its average, so a dark garment with one hot channel
           is not flipped by accident. */
        /* 88, not 96: with a solid box torso the arm overlaps 0.35 hd into a flat wall, so there is no geometric
           separation left at the top -- the value split IS the separation. At 96 the arms vanished into the box and the
           figure read as a slab with hands. */
        /* THE SEAM BOX IS GONE. A dark strip at the join was meant to read as a bevel and instead drew two vertical
           braces down the front of the shirt: the box sat 2 cm proud of the chest, so it was not in the join at all, it was
           a stripe painted on the garment. The separation this needed was a value, not a box -- the sleeve is 78% of the
           shirt now, which is enough for the eye to read a limb against a wall. */
        /* HANDS. The arm ended in a rounded sleeve cap at hip height, which reads as a stump: a cartoon arm has to finish in
           something. A skin ball at the sleeve end, slightly wider than the sleeve so it is visible against it. */
        /* a BOX, not a capsule: at 10 segments a hand-sized capsule renders as a jagged cluster of facets, which read as
           claws. A rounded box at this scale reads as a mitten, which is what a cartoon hand is. */
        /* SKIN AT 62%. The mitten's top face takes the key light square on, so at full skin albedo every channel clips and the
           hand renders (255,255,233) -- near white -- next to a face that is (255,236,104). Same colour, different normal,
           different result. 62% keeps the hue and cannot clip. */
        /* a MITT, not a disc: radius 0.10 of its own half-width instead of 0.30, and taller than it is deep, so it reads as
           a hand hanging at the end of a sleeve rather than a round cap plugging it. */
        /* THE MITT HUNG OFF THE SLEEVE. Its centre sat 1.10 sleeve-radii below the sleeve's own end, and its half-height is
           0.95 of that, so it cleared the sleeve by 0.15 arad -- about 2.5 cm of background between a glove and the arm it
           is supposed to be on, which is why the hands read as blocks floating at his hips. Telescoped to 0.55 so the wrist
           is inside the sleeve and there is no gap to see. */
        mk_rbox(m, v3(ax, o.y + 1.17f * u - ahh - arad - arad * 0.55f + 0.040f * u, o.z + arad * 0.06f),
                v3(arad * 0.92f, arad * 0.95f, arad * 0.95f),
                arad * 0.34f, 5, (uint8_t)(look->skin[0] * 62 / 100), (uint8_t)(look->skin[1] * 62 / 100),
                (uint8_t)(look->skin[2] * 62 / 100));
        /* A HAND, NOT A SHOVEL. It was 1.50 x 0.85 x 1.15 of the sleeve radius for one build, which is a hand twice the width of
           the arm it is on -- the note that fixed the cuff read overshot into boxing gloves. A hand is about the width of the
           wrist and a little deeper than it: 1.02 x 0.68 x 0.92 of the sleeve radius, telescoped 0.60 arad up into the sleeve
           so there is no wrist band, 0.20 arad forward so it hangs in front of the wrist, and a thumb at 0.30 on the inner
           face. If it needs to be bigger than this to read, the arm is what is wrong, not the hand. */
        mk_rbox(m, v3(ax - (float)s2 * arad * 0.78f, o.y + 1.17f * u - ahh - arad * 1.18f, o.z + arad * 0.42f),
                v3(arad * 0.30f, arad * 0.38f, arad * 0.30f), arad * 0.04f, 4,
                (uint8_t)(look->skin[0] * 58 / 100), (uint8_t)(look->skin[1] * 58 / 100),
                (uint8_t)(look->skin[2] * 58 / 100));
        /* arad * 1.45, NOT 0.50. The hand's height was written against a shoulder at 1.00 u, and when the shoulder came
           down to 0.94 the mitt stayed where it was -- inside the capsule's bottom cap, so the arms ended in a sleeve
           with no hand at all on screen. 1.45 puts the mitt's centre past the cap's surface, and 1.18 of the arm radius
           makes it wide enough to read against the sleeve instead of disappearing into it. */
    }
    }
    /* COLLAR, now narrower than the torso. At 2.04x the torso width it hung past both shoulders and, once the arms
       became capsules with background between them, read as a plank driven through the character. Its job is only to
       hide the torso's lit top face under the head, which it does at 0.94x. */
    /* The torso's top face catches the key light and, with the head only 1 cm into it, showed as a bright
       cyan line running shoulder to shoulder either side of the head — it read as a glowing error, not a shirt. A
       thin dark box on top of the torso covers that face and reads as a collar. */
    /* OVERSIZED: at 0.99 x the torso and 1.01 x its depth the collar was smaller than the surface it was meant to
       cover, so the lit top face still showed as a bright rim all the way round it. It has to be wider and deeper
       than the torso to hide that face completely. */
    mk_box(m, v3(o.x, o.y + hy + tst + 0.010f * u, o.z), v3(1.68f * hd, 0.026f * u, hd * 0.94f),
           (uint8_t)(look->shirt[0] * 62 / 100), (uint8_t)(look->shirt[1] * 62 / 100),
           (uint8_t)(look->shirt[2] * 66 / 100));
    /* Head: the loaf. Widened box with a real corner radius — the reference heads are not spheres and not blocks, and
       the corner is what makes the silhouette read as a drawn head rather than a crate with a face painted on. */
    /* SAME CONSTANTS AS THE HAIR AND FACE BUILDERS. This line declared its own head size, so when those two were
       shrunk the skull stayed at 0.352/0.30/0.178 and the features were drawn 2.8 cm INSIDE it -- a blank head from
       every angle, with the face geometry buried in the skull. One number, three builders, or they drift. */
    const float hw = 0.250f * u, hh = 0.280f * u, hdp = 0.178f * u;
    /* 1 cm low, so the head's bottom face intersects the torso instead of sitting coplanar with its top face */
    const float hcy = o.y + 4 * st + hh - 0.01f * u + LIFT - (st - tst);
    /* NO NECK CAPSULE. Three sizes tried -- 0.088, then 0.062 half-radius -- and every one reads as a yellow drip hanging
       over the collar, because a capsule centred between two boxes always shows its round side above the shirt line. This
       blocky style does not need a neck: the head sits on the collar, which is what the reference characters do. */
    (void)0;
    /* NOT CLIPPED, DIM -- and I had it backwards for a build. The head looked like white metal in a 300 px crop, so it was
       cut to 74% albedo; sampled at full frame it is (87,74,82) mean, i.e. dark, and the crop had simply upscaled a small
       bright patch of cap. Skin stays at full albedo; the darkness is the rail rig's, not the material's. */
    mk_rbox(m, v3(o.x, hcy, o.z), v3(hw, hh, hdp), 0.26f * hh, 7,
            look->skin[0], look->skin[1], look->skin[2]);
    if (look->hair_style >= 3) build_hair_style(m, o, u, look->hair, look->hair_style);
    else if (look->hair_style == 1) build_hair(m, o, u, look->hair);
    else if (look->hair_style == 2)
        mk_box(m, v3(o.x, hcy + hh * 0.80f, o.z), v3(hw * 1.02f, 0.24f * hh, hdp * 1.04f),
               look->hair[0], look->hair[1], look->hair[2]);
    /* NO NECK. A capsule was added under the chin and lifted the head 9 cm to make room for it, and the throat rendered as a
       dark band -- a scarf, not a neck -- because a surface under a jaw is in that jaw's shadow and no albedo survives it at
       this size. Raising its albedo 18% moved it from black to dark grey. The reference rigs have no neck at all: the skull
       rests on the collar and the jaw line does the work, so the head comes back down and the capsule is gone. What the
       user asked for -- the face being low ON THE HEAD -- is fixed in build_face, where it belongs. */

    /* ALWAYS, not only when the look asks for it. `look->face == 0` shipped a completely blank skull on the lead
       character of film 2 -- the crowd had faces and the hero had none, which is the first thing a viewer notices.
       A face has no meaningful "off": the flag only ever chose between large eyes and small ones. */
    {
        int before = m->n;
        build_face(m, o, u, look->face == 1, look->skin, look->mood);
        if (getenv("WU_FACE_DEBUG"))
            fprintf(stderr, "build_face: pushed %d quads (mesh %d -> %d), head centre y %.3f z %.3f hdp %.3f\n",
                    m->n - before, before, m->n, (double)hcy, (double)o.z, (double)hdp);
    }
}
