/* film_cast_torso -- torso, shoulders, arms and hands, moved out of cast_build_body (film_cast_body.c was
   749 lines) by the size gate. cast_build_body keeps the entry point and every other section; this TU is
   geometry only, like its parent. mk_torso stays defined in film_cast_body.c (now exported via
   film_cast_body.h, its only cross-TU helper) -- split_gate counts it there still. */
#include "film_cast_body.h"
#include <stdlib.h>
#include <stdio.h>
#include "../src/wu_mesh.h"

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
#define TORSO_PCT        100 /* shade percentages: channel * pct / TORSO_PCT */
#define TORSO_SLEEVE_PCT 82  /* sleeve shade percent of shirt (uniform, hue-preserving) */
#define TORSO_MITT_PCT   62  /* mitt shade percent of skin */
#define TORSO_THUMB_PCT  58  /* thumb shade percent of skin */
static inline uint8_t sleeve_v(uint8_t c) { return (uint8_t)((int)c * TORSO_SLEEVE_PCT / TORSO_PCT); }
#define SLEEVE_R(c) sleeve_v(c)
#define SLEEVE_G(c) sleeve_v(c)
#define SLEEVE_B(c) sleeve_v(c)
void cast_build_torso_arms(Mesh *m, V3 o, float u, float hd, float hy, float tst, const CastLook *look)
{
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
                arad * 0.34f, 5, (uint8_t)(look->skin[0] * TORSO_MITT_PCT / TORSO_PCT), (uint8_t)(look->skin[1] * TORSO_MITT_PCT / TORSO_PCT),
                (uint8_t)(look->skin[2] * TORSO_MITT_PCT / TORSO_PCT));
        /* A HAND, NOT A SHOVEL. It was 1.50 x 0.85 x 1.15 of the sleeve radius for one build, which is a hand twice the width of
           the arm it is on -- the note that fixed the cuff read overshot into boxing gloves. A hand is about the width of the
           wrist and a little deeper than it: 1.02 x 0.68 x 0.92 of the sleeve radius, telescoped 0.60 arad up into the sleeve
           so there is no wrist band, 0.20 arad forward so it hangs in front of the wrist, and a thumb at 0.30 on the inner
           face. If it needs to be bigger than this to read, the arm is what is wrong, not the hand. */
        if (getenv("WU_BODY_MITT"))
        mk_rbox(m, v3(ax - (float)s2 * arad * 0.78f, o.y + 1.17f * u - ahh - arad * 1.18f, o.z + arad * 0.42f),
                v3(arad * 0.30f, arad * 0.38f, arad * 0.30f), arad * 0.04f, 4,
                (uint8_t)(look->skin[0] * TORSO_THUMB_PCT / TORSO_PCT), (uint8_t)(look->skin[1] * TORSO_THUMB_PCT / TORSO_PCT),
                (uint8_t)(look->skin[2] * TORSO_THUMB_PCT / TORSO_PCT));
        /* arad * 1.45, NOT 0.50. The hand's height was written against a shoulder at 1.00 u, and when the shoulder came
           down to 0.94 the mitt stayed where it was -- inside the capsule's bottom cap, so the arms ended in a sleeve
           with no hand at all on screen. 1.45 puts the mitt's centre past the cap's surface, and 1.18 of the arm radius
           makes it wide enough to read against the sleeve instead of disappearing into it. */
    }
    }
}
