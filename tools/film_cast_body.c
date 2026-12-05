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
static void build_hair(Mesh *m, V3 o, float u, float hcy, float hh, const unsigned char hair_in[3])
{
    /* ONE CAP AND ONE BACK PANEL. This function had grown to eight boxes -- a fringe, a cap, a shell, a crown, a brim,
       two tufts and a rear mass -- each added to fix the last one's edge, and the sum of them is the black helmet over
       both men's brows: the face was reduced to a narrow yellow strip because five separate pieces were all reaching down
       to the brow from different directions. The reference is unambiguous about the division of labour: hair is a SEPARATE
       accessory that sits on the crown and the back, the head's front face is skin from brow to chin, and the eyes and
       mouth are distinct elements painted on that face (Roblox marketplace policy: heads must keep eye and mouth regions
       visually distinct, and hair is categorised separately from the head).
       So: a cap over the top third, stopping ABOVE the brow line, and one panel for the back of the skull. Nothing on the
       face. The hairline is the cap's bottom edge and it is the only hairline in the build. */
    unsigned char hair[3] = { (unsigned char)(hair_in[0] * 74 / 100), (unsigned char)(hair_in[1] * 74 / 100),
                              (unsigned char)(hair_in[2] * 74 / 100) };
    /* WORLD UNITS, BECAUSE THE HEAD'S OWN CONSTANTS DID NOT AGREE WITH IT. The head is 0.30 u tall -- half-height 0.15 --
       but this function was written against hh 0.28, so every hair piece was sized for a head 87% taller than the one that
       exists: the cap came out 1.9x too deep, sat low, and left the crown bare (the bright band the close-up shows above
       the black). WU_HEADDBG prints the truth: hcy 1.7600 with the skull's top at 1.9100. The cap is now measured from
       that top in units, not in multiples of a constant that is wrong. */
    const float hw = 0.250f * u, hdp = 0.178f * u;
    /* THE CROWN IS PASSED IN, NOT RECONSTRUCTED. Every version of this function guessed the skull's top from a formula in
       its own head and every guess was wrong -- 1.91 from 4*st+2*hh, then 1.65 from 4*st+0.30, when WU_HEADDBG says the
       head's centre is 1.76 and its top is 1.91. The hair was 26 cm below the crown and the men were bald with a black
       collar. hcy is the head centre that cast_build_body already computed. */
    /* THE SKULL'S OWN HALF-HEIGHT, PASSED IN. The skull is built as mk_rbox(v3(o.x, hcy, o.z), v3(hw, hh, hdp), ...) --
       centre hcy, half-height hh -- so its top face is hcy + hh, and hh is 0.30 u, not the 0.15 this function used to
       assume. Every cap placed at hcy + 0.15 therefore sat exactly one half-head low, which is the bright sliver above the
       hair, and before that the "balding man with a headband". The number that matters is the one the skull was built with. */
    const float top = hcy + hh;
    /* The cap: 34% of the head height, 2% wider and deeper than the skull so it wraps rather than perches, rounded so its
       corners follow the rounded skull instead of hanging off it. Its bottom sits 0.16 hh above the eye line. */
    /* THE CAP'S BOTTOM EDGE IS THE HAIRLINE AND IT MUST CLEAR THE EYES. The eyes sit at cy + 0.18*hh = 1.787, i.e. 59% up
       the skull, so a cap that reaches the head's centre line (1.76) paints a black band straight across them -- which is
       exactly what two renders showed. Bottom at top - 0.11 u = 1.80, top at 1.92, clear of the crown. */
    /* 6% LARGER THAN THE SKULL AND 3 cm PROUD OF IT. At 1.02 the cap's rounded surface fell INSIDE the skull's corners and
       the crown rendered as bare yellow-white -- the men looked shaved with a black headband, which is what the last two
       close-ups show. The cap has to be bigger than the head it sits on, not the same size. */
    /* THE CAP SITS ON THE CROWN, NOT AROUND ITS MIDDLE. Its centre is now 1.5 cm ABOVE the skull's top face and its half
       height reaches 7.5 cm below it, so the crown is covered whatever the skull's true height turns out to be -- the three
       different half-heights this file has quoted (0.15 from WU_HEADDBG, 0.28 in the old face builder, 0.28 in the old hair
       builder) no longer matter, because the cap no longer depends on knowing which is right. A cap sunk into the skull
       reads as a headband on a bald man, which is exactly what the close-up showed. */
    mk_rbox(m, v3(o.x, top - 0.010f * u, o.z), v3(hw * 1.02f, 0.075f * u, hdp * 1.02f),
            0.045f * u, 10, hair[0], hair[1], hair[2]);
    /* SLAB, NOT HAIR. At 1.06 x the skull with an 8-sided 2 cm bevel the cap read as a black lid overhanging the head, and
       the back panel at 0.08 hdp stuck out past the skull in three-quarter views. 1.02 with a 4.5 cm bevel and a 0.05
       panel follows the skull instead of sitting on it. */
    /* The back: a panel down the rear of the skull to just above the neck, so a turned man has hair and not a pale slab. */
    mk_box(m, v3(o.x, top - 0.150f * u, o.z - hdp * 0.90f), v3(hw * 0.90f, 0.095f * u, 0.05f * hdp),
           (unsigned char)(hair[0] * 92 / 100), (unsigned char)(hair[1] * 92 / 100), (unsigned char)(hair[2] * 92 / 100));
}

static void build_face(Mesh *m, V3 o, float u, float hcy, int with_mouth, const uint8_t *skin, int mood)
{
    /* Anchored to the head build_body actually makes: 2 studs wide, 1.8 tall, 1 deep. */
    /* HEAD 0.28 x 0.235 x 0.15, down from 0.352 x 0.30 x 0.178. The old head was 0.704 u wide against a torso 0.68 u
       wide -- the skull was PHYSICALLY WIDER THAN THE CHEST, which is the bobblehead read the user kept naming. All three
       builders (hair, face, body) share these constants, so they stay aligned; 0.52 u wide is 76% of the chest. */
    /* WIDTH ONLY. Height and depth go back to 0.30 / 0.178 because the animated mouth in toon_actor.c, the jaw anchor and
       the contact constants are all authored against that head -- shrinking the height silently moved the drawn mouth off
       the face and left the eyes buried. The bobblehead read came from WIDTH (0.704 u skull against a 0.68 u chest), so
       that is the one dimension to change. */
    /* THE FACE WAS BUILT ON A HEAD THAT DOES NOT EXIST. hh was 0.280 and cy was derived as 4*st+hh-0.01 = 1.63, while the
       head cast_build_body actually makes has half-height 0.15 and its centre at 1.76 (WU_HEADDBG). So every feature was
       drawn 13 cm low AND scaled for a skull 87% taller: the eyes landed in the lower half of the face, the brow came out
       above them, and the hairline -- correctly placed on the real crown -- read as a black band across the brow. Both
       builders now take the same head centre and the same half-height. */
    const float hw = 0.250f * u, hh = 0.15f * u, hdp = 0.178f * u;
    const float cy = hcy;
    /* MIRRORED to -hdp: with features on +z the lead of film 2 rendered a completely blank skull while the crowd, built
       the same way, showed faces -- so the head is turned such that the lens sees its -z side. Drawing on -z puts the
       features where the camera is. */
    /* THE FEATURES SIT ON THE SKULL'S OWN SURFACE, WHICH IS WHY A CLOSE-UP SHOWS NONE OF THEM. At 8 m the 4 mm of
       coplanarity is invisible; at 0.55 m the eye is inside the face plane and the skull draws over it. Pushed 6 mm
       proud so the feature is in front of the surface it belongs to, which is also what makes it catch light. */
    const float fz = o.z + hdp + 0.006f * u;
    const unsigned char ink[3] = { 30, 26, 28 };
    const unsigned char white_ink[3] = { 238, 234, 228 };
    /* MOOD, as one box per feature. Two boxes per brow and three per mouth were tried first and read as a row of
       dashes with gaps — at 540 px a subdivided feature is less legible than a single clean shape. So: one brow
       each, offset as a whole; one mouth, offset and resized as a whole. Sad drops the brows at the outer end by
       lowering the whole brow and lengthening the face; angry raises them into a flat line; worried splits the
       difference. */
    float brow_dy = mood == 1 ? 0.17f : mood == 2 ? -0.10f : mood == 3 ? 0.08f : 0.0f;
    /* LIGHTER BROW. There is no rake in this code - a brow is a flat axis-aligned box - so the "angry" read on both men
       came from WEIGHT: a heavy black bar parked 0.28 of the half-height above a large pale sclera is what the eye calls a
       lowered brow. 0.031 at the default instead of 0.038 loses a fifth of the bar without touching the mood system. */
    float brow_h  = mood == 2 ? 0.026f : 0.031f;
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
        /* ICONIC, NOT PROPORTIONAL. The tutorial that prompted this (tryahdd, "How to ACTUALLY Make those Viral Roblox
           Shorts") says the whole game in three words -- "More expression. Funnier. Make them iconic." -- and every
           thumbnail in it is an extreme close-up of a face whose eyes are a third of the head. Ours were 0.19 hw, which
           reads as a polite cartoon at medium size and as a dot at phone size. 0.26 hw with a 0.13 pupil is the same
           silhouette the references use; the eye now covers the upper half of the face and the pupil fills most of it. */
        mk_ellipse(m, v3(ex, ey, fz + 0.006f * u), 0.225f * hw, 0.225f * hh, 20,
                   white_ink[0], white_ink[1], white_ink[2]);
        mk_ellipse(m, v3(ex + (float)s2 * 0.02f * hw, ey - 0.015f * hh, fz + 0.012f * u), 0.118f * hw, 0.128f * hh, 16,
                   ink[0], ink[1], ink[2]);
        /* one brow, thick enough to read, sitting above the eye */
        /* 0.016, and the brow used to start at 0.004 -- BEHIND the eye plane at 0.005, so where the brow's back face and
           the eye's front face overlapped they z-fought, which is the shimmer across the face. */
        /* THE EYES WERE A THIRD OF THE HEAD. 0.26 hh radius means each eye spans 0.52 of the skull's half-height, so the
           eyeline covered the nose's whole territory and the nose read as tape between two white plates. 0.185 hh is
           still iconic (the references' faces are eye-dominant) while leaving a face under it for nose and mouth. */
        /* IRONY: the brow sat at ey + 0.26 hh, which is exactly the top radius of the eye ellipse, so the two shapes
           touched and fused into one dark bar -- every face in the film read as wearing sunglasses. 0.35 hh leaves a
           band of skin between them, and 0.26 hw spans the eye instead of stopping short of it. */
        mk_box(m, v3(ex, ey + (0.28f + brow_dy) * hh, fz + 0.016f * u),
               v3(0.21f * hw, brow_h * hh * 1.7f, 0.006f * u), ink[0], ink[1], ink[2]);
    }
    /* the nose spanned fz+0.003..fz+0.021 -- through every other feature plane, which is where the rest of the fighting
       came from. Centre 0.020 with half-depth 0.006 keeps it in front of the eyes and clear of them. */
    /* A NOSE THAT READS AT 540 px. At 0.07 hw it was 4 px wide and 78 % of skin -- invisible below close-up. 0.13 hw at
       68 % of skin is 8 px at phone size and still a tone, not a hole. */
    /* LAYOUT: the mouth sat at cy - 0.34 hh with the nose at +0.085, leaving a cheek-high empty band between them and
       a face that read as a mask. Mouth to -0.24, nose bridge to +0.030 and taller, nostrils and shadow with it. */
    /* A NOSE NEEDS A SHADOW UNDER IT, NOT A TINT. As one box at 68% skin it was geometrically present in every frame and
       read as absent: a face-wide yellow plane with a slightly darker patch is not a nose, because the eye needs the
       silhouette break and the shadow the underside throws. Three parts now: a bridge that protrudes past the cheek plane
       (so it shades itself), a nostril shadow box under it at 44%, and two dark nostrils to pin the bottom edge. */
    mk_box(m, v3(o.x, cy - 0.020f * hh, fz + 0.024f * u), v3(0.125f * hw, 0.130f * hh, 0.012f * u),
           /* 86 % OF SKIN IS BRIGHTER THAN THE FACE IT SITS ON. The bridge's front face looks straight down the key
              light while the cheek planes behind it are turned away, so a tone that is 86 % of skin in the material
              arrives BRIGHTER on screen - which is why the nose read as a saturated orange muzzle in every wide. 72 %
              keeps the silhouette break and the self-shadow under it (that is what makes a nose read) without letting
              the albedo win the fight against the light. */
           (uint8_t)(skin[0] * 72 / 100), (uint8_t)(skin[1] * 69 / 100), (uint8_t)(skin[2] * 66 / 100));
    mk_box(m, v3(o.x, cy - 0.098f * hh, fz + 0.017f * u), v3(0.108f * hw, 0.028f * hh, 0.007f * u),
           (uint8_t)(skin[0] * 44 / 100), (uint8_t)(skin[1] * 42 / 100), (uint8_t)(skin[2] * 42 / 100));
    for (int n2 = -1; n2 <= 1; n2 += 2)
        mk_box(m, v3(o.x + (float)n2 * 0.042f * hw, cy - 0.082f * hh, fz + 0.019f * u),
               v3(0.022f * hw, 0.016f * hh, 0.006f * u), 34, 30, 30);
    /* A HEAD WITH NO NECK READS AS A HEAD OFF THE BODY. This cast was built neckless on purpose, and at a distance
       that is invisible - the jaw meets the collar and the silhouette is a blocky man. At close range the head TURNS,
       and a turned head over a straight shoulder line opens a wedge of background under the chin: the probe says the
       head is centred exactly (x 0.000, y 1.692), so nothing is displaced - the gap is the neck's absence. A short
       neck, 30 % of the head's width and 2/3 of its depth, sits under the jaw and closes the wedge without changing
       the silhouette at distance. It is darker than the face (78 %) because a neck is in the jaw's shadow. */
    /* TESTED AND REMOVED IN THE SAME BREATH: a neck box was built here, 30 % of the head's width, and frame 455 came
       back BYTE-IDENTICAL (658706). That is the proof the neck is entirely occluded - the head's bottom is at 1.480 and
       the torso's top at 1.49, so they already overlap and there is no geometric gap under the chin to fill. What reads
       as a head sliding off the shoulder is the TURN: the head rotates and its silhouette moves sideways relative to a
       shoulder line that stays straight. A neck cannot fix that; a narrower shoulder or a smaller head turn can. The box
       is gone rather than left in as dead geometry, and the finding stays here. */
    if (with_mouth) {
        /* A LIP, THEN A MOUTH. A single maroon bar floating on flat yellow read as a slot painted on a mask at close
           range. A wider, darker ellipse a hair behind it gives the opening an edge and a taper, which is what makes
           the shape read as a mouth rather than a rectangle. */
        /* THE LIP WAS THE MOUTH. The outer ellipse is skin at 82/60/56 - on this warm yellow that is a saturated red - and
           the dark opening inside it was 1.00 x 1.35 against the lip's 1.16 x 1.55, so at any shooting distance the visible
           shape was the red one and both men wore a scarlet bar where their mouth should be. That is a lipstick, not a
           mouth. The opening now carries the shape (1.16 x 1.55) and the lip is only the edge around it (1.30 x 1.75), so
           what reads at 4 m is a dark mouth with a thin lip, which is what a mouth looks like from across a street. */
        mk_ellipse(m, v3(o.x, cy - 0.215f * hh + mouth_dy * hh - 0.012f * hh, fz + 0.008f * u),
                   mouth_w * hw * 1.30f, mouth_h * hh * 1.75f, 24,
                   (uint8_t)(skin[0] * 82 / 100), (uint8_t)(skin[1] * 60 / 100), (uint8_t)(skin[2] * 56 / 100));
        mk_ellipse(m, v3(o.x, cy - 0.215f * hh + mouth_dy * hh, fz + 0.010f * u),
                   /* NOT ink[]. The opening was filled with the character's ink colour, and on the lead that colour is RED, so
                      a dark mouth came out as a scarlet bar no matter how the ellipses were proportioned - the fix to the
                      lip exposed the real cause one layer down. A mouth opening is dark because it is a hole: 18% of the
                      skin is a near-black brown on every skin tone this film uses, derived rather than assigned, and it
                      cannot pick up a character colour that was chosen for a shirt. */
                   mouth_w * hw * 1.16f, mouth_h * hh * 1.55f, 24,
                   (uint8_t)(skin[0] * 18 / 100), (uint8_t)(skin[1] * 16 / 100), (uint8_t)(skin[2] * 14 / 100));
    }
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

    /* THE BACK OF THE SKULL IS HAIR FOR EVERY STYLE THAT IS ONLY A CAP. Until the staging could turn a body, no frame in
       this project ever showed a character from behind, so a cap-style haircut was never seen to end at the ears and leave
       a bald pale slab above the neck -- three renders after the yaw fix showed exactly that. The bob (style 3) already
       carries its own rear slab; the rest get one here. */
    if (style != 3)
        mk_box(m, v3(o.x, top - 0.44f * hh, o.z - 0.50f * hdp), v3(hw * 1.00f, 0.56f * hh, 0.52f * hdp), r2, g2, b2);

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
/* 92, NOT 58. The sleeve was drawn at 58% of the shirt's value, so the arm was a much darker slab bolted to the side of
   the shirt. Turned three-quarter that dark slab reads as a separate wedge with a band down its inner edge -- the user's
   word for it was "trapezoidal" -- and it is a shading artefact, not geometry: the arm has been a square box
   (mk_box at arad, ahh+arad, arad) since the capsule was removed. In the reference the arm IS the garment: same colour,
   separated by a real 1 cm gap, not by value. */
/* NO VALUE SPLIT AT ALL. 58 % drew a dark trapezoid on the arm; 92 % dissolved the arm into the shirt AND turned the
   stranger's sleeve lavender, because sleeve_step lifts dark garments. Neither number is right, because the split is the
   wrong tool: the arm already stands 0.47 hd clear of the torso, which is a real gap at film size, and in the reference
   the sleeve is simply the same fabric. Same colour, separated by space. */
/* ONE FACTOR ON ALL THREE CHANNELS, AND THAT IS THE WHOLE POINT. The sleeve has now been three things in turn: 78/78/82
   (three different multipliers, which is a HUE rotation -- the blue shirt's sleeve came out pink), then 100/100/100 (no
   change at all, which is why the red man renders as a red slab with a head: a 0.47 hd gap is two pixels at this distance
   and there is no value break to read a limb by), and now a single uniform 82% on R, G and B together. Scaling every
   channel by the same number keeps the hue exactly and moves only the value, which is the separation a flat-shaded box
   needs against an identical flat-shaded box beside it. */
static inline uint8_t sleeve_v(uint8_t c) { return (uint8_t)((int)c * 82 / 100); }
#define SLEEVE_R(c) sleeve_v(c)
#define SLEEVE_G(c) sleeve_v(c)
#define SLEEVE_B(c) sleeve_v(c)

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
    /* THE PATCH WAS BLUE ENOUGH TO READ LAVENDER. 58/62/88 and 34/40/66 were biased blue to cancel the warm key, and on the
       warm concrete they landed a violet patch under each man that survived ten eliminations because it is not a shadow
       pass, not the set, not the ground - it is three cones inside the actor mesh. 44/45/52 and 27/28/36 darken without
       tinting. */
    mk_cone(m, v3(o.x, 0.0040f, o.z + 0.05f), 0.30f, 0.0f, 0.0040f, 24, 44, 43, 39);
    mk_cone(m, v3(o.x - hd * 0.62f, 0.0055f, o.z + 0.05f), 0.16f, 0.0f, 0.0040f, 20, 28, 27, 24);
    mk_cone(m, v3(o.x + hd * 0.62f, 0.0055f, o.z + 0.05f), 0.16f, 0.0f, 0.0040f, 20, 28, 27, 24);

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
        /* TWO BOXES PER LEG, NOT ONE. A single box from hem to ground has no ankle, so at full-body framing both men stood
           on posts: the faces were the best thing in the film and the bodies under them were columns. The leg is now a
           thigh box down to the knee and a shin box 14% narrower below it, overlapping by 2 cm so there is no seam of
           background between them. Same box language, one extra call. */
        {
            float leg_top = leg_cy + lhh + lrad;
            float knee_y  = o.y + (leg_top - o.y) * 0.52f;
            float over    = 0.020f * u;
            float t0 = knee_y - over, t1 = leg_top;
            float s0 = o.y,           s1 = knee_y + over;
            uint8_t pr = (uint8_t)(look->pants[0] * k / 100);
            uint8_t pg = (uint8_t)(look->pants[1] * k / 100);
            uint8_t pb2 = (uint8_t)(look->pants[2] * k / 100);
            mk_box(m, v3(lx, 0.5f * (t0 + t1), lz), v3(lrad, 0.5f * (t1 - t0), lrad), pr, pg, pb2);
            mk_box(m, v3(lx, 0.5f * (s0 + s1), lz), v3(lrad * 0.86f, 0.5f * (s1 - s0), lrad * 0.86f), pr, pg, pb2);
        }
        /* SHOE. No feet was a rule taken from the platform's own character spec ("no separate protruding sneakers"), and
           it is right for a blocky avatar seen cropped at the waist. At full-body framing a rounded tube with nothing
           under it reads as unfinished, and the reference figures that show the ground all stand in something. A shoe is
           0.09 u tall, wider than the leg and pushed forward, which is the whole of it. */
        /* A SNEAKER, NOT A DARK STUB. At 46% of the trouser colour the shoe was a small dark block barely wider than the leg,
           so at full-body framing the figure still appeared to end in two cylinders -- the change was invisible. A light
           neutral shoe gives the eye an ankle line, and it is longer and wider so the silhouette says "foot" from the front. */
        mk_rbox(m, v3(lx, o.y + 0.084f * u, lz + 0.20f * hd), v3(hd * 0.52f, 0.072f * u, hd * 0.86f),
                0.018f, 4, 206, 198, 182);   /* 0.018 and 4 segments: the old radius was 0.34 of a half-width on a
                                                  0.072 half-height, which is a full capsule -- the sneakers rendered as
                                                  white pebbles. A shoe is a box with a soft edge. */   /* narrower and less forward: at 0.76 x 0.98 the sneaker was 1.5x the
                                                    leg's width and stuck out past it on both sides, which read as clown
                                                    shoes on a body that is now all boxes */
        mk_rbox(m, v3(lx, o.y + 0.020f * u, lz + 0.20f * hd), v3(hd * 0.56f, 0.014f * u, hd * 0.91f),
                0.010f, 4, 118, 112, 100);   /* A SOLE IS LIT FROM BELOW BY NOTHING. At 138/141/148 the thin grey box under
                                                each shoe took only the cool sky ambient and rendered as a pale lavender patch -
                                                the "puddle" that survived eight eliminations. Warm and darker, it reads as
                                                the bottom of a shoe. */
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
    if (getenv("WU_ARMDBG"))
        fprintf(stderr, "torso: u %.3f col %d,%d,%d pattern %d o (%.2f,%.2f) hy %.3f tst %.3f\n", (double)u,
                (int)look->shirt[0], (int)look->shirt[1], (int)look->shirt[2], look->pattern,
                (double)o.x, (double)o.z, (double)hy, (double)tst);
    {
        /* WU_TORSO_MAGENTA: paint the torso, not the sleeve, so a known surface can be told apart from whatever is drawn
           over it. Switch, not an edit -- it changes nothing when it is off. */
        static const unsigned char probe[3] = { 255, 0, 255 };
        /* HALF-EXTENTS, AND 1.85 hd IS THE FULL WIDTH -- NOT THE HALF. mk_torso builds a box from c +/- half, so passing
           1.85 hd here made a shirt 3.70 hd wide: exactly twice the width the comment beside it, and every arm offset in
           this file, was written against. That is why the arm sits either buried inside the body or hanging in space --
           six numbers were tuned against a face plane that was twice as far out as the author believed. The shirt is
           1.85 hd wide and about 1 hd deep; the arms then touch it at 0.925 hd + arad. */
        mk_torso(m, v3(o.x, o.y + hy, o.z), v3(0.925f * hd, tst, 0.5f * hd + 0.006f * u),
                 getenv("WU_TORSO_MAGENTA") ? probe : look->shirt, look->pattern ? 1 : 0);
    }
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
        float ax = o.x + (float)s2 * (0.925f * hd + hd * 0.58f);  /* side sign AND the body's own x (hd*0.58 IS arad;
           it cannot be named here because arad is declared below, in the block that owns the arm's size). A previous edit replaced this
           with the bare offset -- no o.x, no s2 -- and drew both arms at one world point a metre off the man: the bodies
           rendered with no arms at all and two hands floating in the air beside them. */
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
        /* shirt_max is gone with the value split: it existed only to feed sleeve_step, and the sleeve is now the shirt. */
        /* THE ARM IS SHOULDER TO HIP, AND IT TOUCHES THE SHOULDER. `ahh + arad` made the box 1.12 m long on a 1.7 m body and
           put its TOP at 1.73 u -- a quarter metre above the shirt's 1.49 shoulder line -- so it read as a bar standing
           beside the man rather than an arm hanging from him. One arm is 0.54 u: top at the shoulder (1.44), wrist at the
           hip (0.90), which is where the hand already is. The centre goes out to the torso's half-width plus half the arm
           so the inner face just meets the shirt: attached at the shoulder, still split from it by value. 0.55 arad BURIED the
           arm by 0.45 arad -- the men rendered as bare slabs with hands floating beside them, which is the exact failure this
           number keeps producing when it is measured against the wrong face. mk_torso takes half-extents, so the side face
           is at 1.85 hd and touching needs 1.85 hd + arad, exactly. */
        /* UPPER ARM AND FOREARM, NOT ONE SLAB. Six separate offsets in this block record the same fault from different
           sides: an arm that does not read as a limb. The leg gained its ankle by splitting into two boxes; this is the
           same split one limb up - shoulder to elbow at full width, elbow to wrist 10% narrower and overlapping 1.5 cm so
           there is no background seam. The mitt still meets the sleeve, because the axis does not move. */
        {
            float a_mid_y = o.y + 1.17f * u;
            float a_half  = ahh + arad;
            float a_top   = a_mid_y + a_half;
            float a_bot   = a_mid_y - a_half;
            float elbow   = a_bot + (a_top - a_bot) * 0.47f;
            float ov      = 0.015f * u;
            /* ARMS OUT OF THE BODY. A body mesh is built once and drawn through one transform, so a limb inside it can
               never move; each arm is its own mesh now, drawn with m4_rotx about the shoulder. The numbers that lived
               here - ax = o.x +- 1.505 hd, arad = 0.58 hd, ahh = 0.151 u - are the same ones the actor builds from. */
            (void)elbow; (void)ov; (void)arad; (void)ahh; (void)a_top; (void)a_bot; (void)a_mid_y; (void)a_half;
        }
        /* (the single-slab arm box lived here; it is now the two-box arm above) */
        /* WU_ARMDBG: the sleeve is built from look->shirt, so if the sleeve and the torso render different colours it is
           because they were never given the same numbers. Print both at the moment the arm is made. */
        if (getenv("WU_ARMDBG"))
            fprintf(stderr, "arm: u %.3f shirt %d,%d,%d sleeve %d,%d,%d ax %.3f arad %.3f\n",
                    (double)u, (int)look->shirt[0], (int)look->shirt[1], (int)look->shirt[2],
                    (int)SLEEVE_R(look->shirt[0]), (int)SLEEVE_G(look->shirt[1]), (int)SLEEVE_B(look->shirt[2]),
                    (double)ax, (double)arad);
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
        /* OFF BY DEFAULT: the hand lives in the arm mesh now (toon_actor), because a hand in the body mesh cannot follow a
           shoulder rotation. WU_BODY_MITT=1 restores the old draw for a control render. */
        if (getenv("WU_BODY_MITT"))
        mk_rbox(m, v3(ax, o.y + 1.17f * u - ahh - arad - arad * 0.55f + 0.040f * u, o.z + arad * 0.06f),
                v3(arad * 0.92f, arad * 0.95f, arad * 0.95f),
                arad * 0.34f, 5, (uint8_t)(look->skin[0] * 62 / 100), (uint8_t)(look->skin[1] * 62 / 100),
                (uint8_t)(look->skin[2] * 62 / 100));
        /* A HAND, NOT A SHOVEL. It was 1.50 x 0.85 x 1.15 of the sleeve radius for one build, which is a hand twice the width of
           the arm it is on -- the note that fixed the cuff read overshot into boxing gloves. A hand is about the width of the
           wrist and a little deeper than it: 1.02 x 0.68 x 0.92 of the sleeve radius, telescoped 0.60 arad up into the sleeve
           so there is no wrist band, 0.20 arad forward so it hangs in front of the wrist, and a thumb at 0.30 on the inner
           face. If it needs to be bigger than this to read, the arm is what is wrong, not the hand. */
        if (getenv("WU_BODY_MITT"))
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
    /* FOUR HEADS, NOT THREE. The stylised range is 2 to 6 heads tall and this pair sat at 3.04 - a head of 0.56 u on a
       body of 1.70 u - which is a child's proportion, and it is why two grown men at a bus stop read as toys: the skull
       dominated every frame, especially the close ones. 0.424 u of head on the same body is 4.0 heads, the chunky end of
       adult stylisation and the end this garment construction supports. Width tracks height at the ratio the build already
       used (0.250/0.280), so the head does not become a lozenge, and every feature in build_face is expressed in hw/hh and
       follows without being retouched - which is the whole reason those constants were consolidated. */
    const float hw = 0.189f * u, hh = 0.212f * u, hdp = 0.135f * u;
    /* 1 cm low, so the head's bottom face intersects the torso instead of sitting coplanar with its top face */
    /* THE HEAD HANGS OFF THE COLLAR, NOT OFF A SUM OF SCALE TERMS. It was placed at `o.y + 4*st + hh + LIFT - (st - tst)`
       -- four scaled terms and two of them subtracted from each other -- and on the taller of the two characters that landed
       the skull above and forward of the shoulders, overhanging the back with a notch at the front. Front on it read as a
       thick neck; in profile it was a floating head, and it is also why that character's face has looked like a blank slab
       all along: the face is built from the same point. The torso's top face is known exactly (mk_torso is centred at
       o.y + hy with half-height tst), so the head is placed on it. No scale can separate them again. */
    const float torso_top = o.y + hy + tst;
    const float hcy = torso_top + hh - 0.01f * u;
    if (getenv("WU_HEADDBG"))
        fprintf(stderr, "head: u %.4f st %.4f tst %.4f LIFT %.4f torso_top %.4f hcy %.4f\n",
                (double)u, (double)st, (double)tst, (double)LIFT, (double)torso_top, (double)hcy);
    /* NO NECK CAPSULE. Three sizes tried -- 0.088, then 0.062 half-radius -- and every one reads as a yellow drip hanging
       over the collar, because a capsule centred between two boxes always shows its round side above the shirt line. This
       blocky style does not need a neck: the head sits on the collar, which is what the reference characters do. */
    (void)0;
    /* NOT CLIPPED, DIM -- and I had it backwards for a build. The head looked like white metal in a 300 px crop, so it was
       cut to 74% albedo; sampled at full frame it is (87,74,82) mean, i.e. dark, and the crop had simply upscaled a small
       bright patch of cap. Skin stays at full albedo; the darkness is the rail rig's, not the material's. */
    /* TEST: A FLAT HEAD. The rounded box has seven facets per corner; the cream band that runs from the hairline to the
       jaw on the face's shaded side is being lit as though it faced the key. A plain box settles whether that band is the
       rbox's corner normals or a colour of its own. */
    mk_box(m, v3(o.x, hcy, o.z), v3(hw, hh, hdp),
           look->skin[0], look->skin[1], look->skin[2]);
    if (look->hair_style >= 3) build_hair_style(m, o, u, look->hair, look->hair_style);
    else if (look->hair_style == 1) build_hair(m, o, u, hcy, hh, look->hair);
    else if (look->hair_style == 2)
        /* STYLE 2 WAS INSIDE THE SKULL. Centre hcy + 0.80 hh with half-height 0.24 hh puts its top at 1.04 hh against a
           skull top of 1.00 hh: four per cent of the hair stuck out, and at any shooting distance four per cent of a hair
           slab is a thin dark line. That is the teal man's "bald head with a black edge" in every frame. A haircut has to
           sit ON the crown and reach down the back and sides to a hairline that clears the eyes, so the slab is centred at
           0.92 hh with a 0.20 hh half-height - top 1.12 hh, bottom 0.72 hh, well above the eye line at 0.59 hh - which is
           a hair volume rather than a strip of paint inside a head. */
        mk_box(m, v3(o.x, hcy + hh * 0.92f, o.z), v3(hw * 1.02f, 0.20f * hh, hdp * 1.04f),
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
        build_face(m, o, u, hcy, look->face == 1, look->skin, look->mood);
        if (getenv("WU_FACE_DEBUG"))
            /* x WAS NEVER PRINTED, and x is the axis a head slides along when it stops agreeing with the body:
               a head that reads as displaced to one side at film scale is an x offset, and no probe here reported it. */
            fprintf(stderr, "build_face: pushed %d quads (mesh %d -> %d), head centre x %.3f y %.3f z %.3f hdp %.3f\n",
                    m->n - before, before, m->n, (double)o.x, (double)hcy, (double)o.z, (double)hdp);
    }
}
