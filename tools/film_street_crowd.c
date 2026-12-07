/* film_street_crowd.c -- the people in the street: the crowd figures, the walkers and the bench.

   OUT OF film_street_city.c, which passed the 600-line size gate. A move, not a rewrite: every coordinate, tint and comment
   is the text that ran inline there. The lead's mark came with them because every one of these functions refuses to draw a
   citizen inside the person the shot is about, and that test needs to know where he is -- film_street_city hands it in once
   per frame through film_street_crowd_lead(), so the crowd keeps one copy of the clearance rule rather than a second, looser
   one.
*/
#include "film_sets_priv.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../src/wu_math.h"
#include "../src/wu_tex.h"

/* Crowd motion constants, named once (values unchanged): the charge surge speeds and walk rate
   are the researched pedestrian numbers documented at their use sites below. */
#define NPC_SWING         0.17f   /* alternating leg offset amplitude (m): the visible walk */
#define NPC_ARM_SWING     0.55f   /* arm counter-swing as a fraction of the leg swing (antiphase) */
#define NPC_SLEEVE_SHADE  0.88f   /* sleeve = shirt value x this: a limb, not a different garment */
#define CROWD_SURGE_BASE  0.45f   /* charge speed floor (m/s): dense-crowd research (<0.5 at 4/m2) */
#define CROWD_SURGE_SPAN  0.25f   /* + hash jitter to 0.70 m/s, between dense and free walk */
#define CROWD_SURGE_CAP   2.4f    /* max metres a rank surges in one shot */
#define CROWD_WALK_RATE   9.24f   /* phase rate per (m/s): 2*pi/stride, stride 0.68 m at own speed */
#define CROWD_LENS_GUARD  0.9f
#define NPC_FACE_Z      0.155f  /* standing figure face plane (head half-depth 0.15, features proud of it) */
#define NPC_SEAT_FACE_Z 0.205f  /* seated figure face plane */
#define NPC_FACE_D      0.010f  /* eye/brow/mouth plate depth (both builders) */
#define CROWD_BYTE_MAX 255.0f /* hash byte to unit interval (jitter + phase) */    /* never draw a figure this close to the lens plane */

/* A background citizen: six boxes and a face plate. Not rigged, not animated — a crowd in this renderer is set
   dressing, and the film's eight NPCs have to be visible in a wide or the line is a lie. */
static V3 g_lead_pos;
static int g_lead_on;

/* VIEW-AWARE CLEARANCE. The radial rule below keeps citizens out of a 1.55 m box around the lead, but a citizen
   7 m from him can still stand exactly on the lens-to-lead sightline and hide him whole: measured on why shot 9,
   frame 636, where the citizen at (6.50,-1.05) sat on the camera-lead line, the frame measurement found ZERO
   unoccluded lead pixels and the solver's 3-point sampling read 0.55 at u=1.0 (the walker had not crossed yet at
   u=0.5). A nearer figure whose projected box overlaps the lead's projected box is not drawn. The probes build the
   same set through the same funnel, so solver and shipped frame apply the same rule. */
static int npc_blocks_lead(const Cam *cam, float x, float z, float gy)
{
    if (!g_lead_on || !cam) return 0;
    float lx, ly, ld, fx, fy, fd, dd;
    cam_project(cam, cam_view(cam, v3(g_lead_pos.x, g_lead_pos.y + 0.85f, g_lead_pos.z)), &lx, &ly, &ld);
    cam_project(cam, cam_view(cam, v3(x, gy + 0.85f, z)), &fx, &fy, &fd);
    if (ld <= 0.1f || fd <= 0.1f || fd > ld - 0.35f) return 0;   /* not between lens and lead */
    float ly0, ly1, fy0, fy1;
    cam_project(cam, cam_view(cam, v3(g_lead_pos.x, g_lead_pos.y, g_lead_pos.z)), &lx, &ly0, &dd);
    cam_project(cam, cam_view(cam, v3(g_lead_pos.x, g_lead_pos.y + 1.7f, g_lead_pos.z)), &lx, &ly1, &dd);
    cam_project(cam, cam_view(cam, v3(x, gy, z)), &fx, &fy0, &dd);
    cam_project(cam, cam_view(cam, v3(x, gy + 1.7f, z)), &fx, &fy1, &dd);
    float lhh = fabsf(ly1 - ly0), fhh = fabsf(fy1 - fy0);
    if (lhh < 1.0f || fhh < 1.0f) return 0;
    float dx = fabsf(fx - lx), dy = fabsf(fy - ly);
    return dx < (lhh + fhh) * 0.16f && dy < (lhh + fhh) * 0.5f;
}

static float g_npc_s = 1.0f;   /* per-figure height scale (massing sets it per citizen; bench/seated stay 1) */
static void npc_at(Frame *f, Cam *cam, const Tex *t, float x, float z, float yaw, const float shirt[3], float gy, float walk_ph)
{
    /* CLEARANCE AROUND THE LEAD. Crowd figures were placed at fixed coordinates, so a shoulder drawn at x -2.6 could stand
       inside the person the shot is about -- the clipping the user named at the start of this session. Any citizen within
       1.55 m of the lead is not drawn: a crowd is a background, and a background that intersects the subject is a bug. */
    if (g_lead_on && fabsf(x - g_lead_pos.x) < 1.55f && fabsf(z - g_lead_pos.z) < 1.55f) return;
    if (npc_blocks_lead(cam, x, z, gy)) return;
    /* CLEARANCE AROUND THE LENS, the other half of the same rule. The crowd marks are fixed street coordinates and the
       camera stands wherever the framing put it, so a wide that backs up eight metres lands the lens 0.4 m from a
       citizen's shoulder: half the frame is a teal wall, the head is off the top edge and what the shot is about is
       behind it. Measured on film2 shot 1 (frame 119). A body that close is not background, it is the picture, so the
       citizen is not drawn. WU_NPC_NEAR_OFF puts the defect back for the gate's control. */
    {
        float cdx = x - cam->eye.x, cdz = z - cam->eye.z;
        float cd = sqrtf(cdx * cdx + cdz * cdz);
        /* the radius is 2.20 m; WU_NPC_NEAR_D moves it so a gate can prove the guard fires without waiting for a
           camera to back into a crowd that no longer exists in the edit */
        static float near_d = -1.0f;
        if (near_d < 0.0f) {
            const char *nd = getenv("WU_NPC_NEAR_D");
            near_d = nd ? (float)atof(nd) : 2.20f;
        }
        if (cd < near_d) {
            if (!getenv("WU_NPC_NEAR_OFF")) {
                if (getenv("WU_NPCDBG")) fprintf(stderr, "npc culled dist %.2f at %.2f,%.2f\n", cd, x, z);
                return;
            }
            if (getenv("WU_NPCDBG")) fprintf(stderr, "npc kept dist %.2f at %.2f,%.2f\n", cd, x, z);
        }
    }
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
        float wx = x + (ox) * g_npc_s * cy + (oz) * g_npc_s * sy; \
        float wz = z - (ox) * g_npc_s * sy + (oz) * g_npc_s * cy; \
        film_street_box_quads(f, cam, t, v3(wx, (oy) * g_npc_s + gy, wz), v3((sx) * g_npc_s, (sy2) * g_npc_s, (sz) * g_npc_s), (tint), 1); \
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
    /* GY IS THE SIDEWALK, and it was a parameter nobody read. Every caller passed 0.22 and every citizen was drawn with its
       feet at 0, so the whole crowd stood 22 cm inside the pavement -- legs ending in the slab, no shoes, a torso on the
       ground. The contact shadow was authored at 0.226, i.e. WITH the sidewalk in mind, which is how the mismatch survived:
       the shadow was right and the body was not. */
    film_street_box_quads(f, cam, t, v3(x, 0.006f + gy, z), v3(0.72f, 0.004f, 0.72f), (const float[3]){ 0.10f, 0.095f, 0.09f }, 1);
    /* PROPORTIONS. Measured against the figure, not against my taste: at 0.40 the head was 21% of a 1.88 m body, which is
       why every citizen read as a bobblehead -- real adult head height is 13-14%. Head 0.30 (17% including hair), legs up
       from 0.84 to 0.92, torso narrowed 0.62 -> 0.58. Same silhouette, believable body. */
    /* THE LEG SWING IS THE WHOLE DIFFERENCE between a citizen standing and a citizen walking, and at crowd distance it is the
       only part of a walk you can see: 0.17 m of alternating offset along the facing axis. walk_ph 0 is a stand, so every
       existing caller is unchanged. Without it a translated figure slides, which is worse than a static one. */
    const float sw = sinf(walk_ph) * NPC_SWING;
    const float leg_y = 0.46f, leg_w = 0.12f, leg_h = 0.92f, leg_d = 0.20f; /* leg pair */
    const float arm_y = 1.19f, arm_w = 0.14f, arm_h = 0.50f, arm_d = 0.19f; /* arm pair */
    const float hand_y = 0.90f, hand_w = 0.13f, hand_d = 0.13f, hand_d2 = 0.17f; /* hand pair */
    const float eye_y = 1.660f, eye_w = 0.048f, eye_h = 0.042f, face_x = 0.082f; /* eye pair */
    const float brow_y = 1.752f, brow_w = 0.045f, brow_h = 0.013f; /* brow pair (face_x shared) */
    NP(-0.080f, leg_y,  sw, leg_w, leg_h, leg_d, dark);          /* two legs */
    NP( 0.080f, leg_y, -sw, leg_w, leg_h, leg_d, dark);
    NP(0.0f, 1.21f, 0.0f, 0.58f, 0.58f, 0.28f, shirt);             /* torso */
    /* ARMS OUTSIDE THE TORSO. At x 0.37 with a 0.15 half-width the arm spanned 0.22..0.52, entirely INSIDE the torso's
       0.58 half-width -- so every crowd figure in every shot was a shirt-coloured box with a head, and the arms, hands and
       shoulders existed only inside it. Same failure as the lead's arms, found the same way. At 0.70 they clear the torso
       by 0.12 and still overlap the shoulder. */
    /* ARMS IN A SLEEVE, NOT IN THE SHIRT. The geometry was right and the arms still did not exist on screen: a citizen
       behind the hot dog stand's counter showed as a blue box with a head, because the sleeve was the torso's own colour
       and the counter hid the only part that would have broken the silhouette. 88% of the shirt is one value step down --
       it does not read as a different garment, it reads as a limb that turns the corner. */
    const float sleeve[3] = { shirt[0] * NPC_SLEEVE_SHADE, shirt[1] * NPC_SLEEVE_SHADE, shirt[2] * NPC_SLEEVE_SHADE };
    NP(-0.355f, arm_y, -sw * NPC_ARM_SWING, arm_w, arm_h, arm_d, sleeve);         /* arms, touching the torso. THE CROWD'S ARMS WERE 0.70 m FROM ITS CENTRE LINE on a torso 0.58 m wide: they floated
                                                                    39 cm clear of the body on each side, so every citizen read as a
                                                                    torso with two sticks hanging in the air beside it. 0.355 is the
                                                                    torso's half-width plus half an arm. Arm boxes counter-swing
                                                                    against the legs (antiphase, batch 9) — zero when standing. */
    NP( 0.355f, arm_y,  sw * NPC_ARM_SWING, arm_w, arm_h, arm_d, sleeve);
    NP(-0.355f, hand_y, -sw * NPC_ARM_SWING, hand_w, hand_d, hand_d2, skin);           /* hands */
    NP( 0.355f, hand_y,  sw * NPC_ARM_SWING, hand_w, hand_d, hand_d2, skin);
    NP(0.0f, 1.65f, 0.0f, 0.34f, 0.30f, 0.30f, skin);              /* head */
    NP(0.0f, 1.82f, 0.02f, 0.36f, 0.09f, 0.32f, dark);             /* hair */
    /* FACE on the front plane: 0.155 against a 0.15 half-depth, so nothing can z-fight the skull. */
    /* EYES AND BROWS WERE TOUCHING. Eyes at 1.665 with a 0.060 half-height reached 1.725, and the brows at 1.715 started
       inside them, so the four boxes fused into one dark band 13 cm tall across the face -- a blindfold, from every angle.
       Human eyes sit just above the middle of the head with a clear brow above them; 0.042 eyes at 1.660 and brows at 1.752. */
    NP(-face_x, eye_y, NPC_FACE_Z, eye_w, eye_h, NPC_FACE_D, sclera);   /* eyes: white, so they survive the shadow side */
    NP( face_x, eye_y, NPC_FACE_Z, eye_w, eye_h, NPC_FACE_D, sclera);
    NP(-0.080f, 1.656f, 0.162f, 0.020f, 0.022f, 0.008f, pupil);    /* pupils */
    NP( 0.080f, 1.656f, 0.162f, 0.020f, 0.022f, 0.008f, pupil);
    /* BROWS 0.045 WIDE, NOT 0.072. Each brow was 0.144 m across on a head 0.34 m wide, and the pair left a 2 cm gap at the
       centre line, so the two brows read as ONE continuous bar -- the band across the face was never a prop and never the
       eyes. The pixel picker named it: a dark box at world (-5.31, 1.75, -0.98), which is this line. */
    NP(-face_x, brow_y, NPC_FACE_Z, brow_w, brow_h, NPC_FACE_D, dark);     /* brows */
    NP( face_x, brow_y, NPC_FACE_Z, brow_w, brow_h, NPC_FACE_D, dark);
    NP(0.0f, 1.575f, NPC_FACE_Z, 0.095f, 0.020f, NPC_FACE_D, dark);        /* mouth */
    #undef NP
}

/* A seated citizen. Thighs forward, shins down, torso upright on the seat: without this the crowd stands inside the
   benches, which is the second half of the same complaint. Seat top is passed in so the body sits ON it. */
static void npc_seated(Frame *f, Cam *cam, const Tex *t, float x, float z, float yaw, const float shirt[3],
                       float gy, float seat_top)
{
    if (npc_blocks_lead(cam, x, z, gy)) return;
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
    /* THE THIGHS WERE UNDER THE SEAT. seat_top is the bench slab's CENTRE and the thighs were authored at seat_top - 0.07
       with a 0.13 height, so they began 0.135 below the seat and ended 0.005 below it: the slab was drawn OVER his lap and
       the only thing a camera could see was a torso resting on a bench, i.e. a squat. A thigh goes ON the seat (seat_top +
       0.055, 0.13 tall, so its underside is inside the slab and its top is 4 cm proud of it, which is a person's weight on
       a slat), and the shin hangs from that knee to the pavement: 0.02 to 0.40 is seat_top - 0.15 with a 0.38 height. At
       seat_top - 0.30 with a 0.34 height the shins started 11 cm UNDER the pavement. */
    const float seat_z = 0.02f; /* seated figure part plane (torso/arms/hands/head) */
    const float leg_x = 0.085f, arm_x = 0.315f; /* seated pair offsets */
    const float thi_y = seat_top + 0.055f, thi_z = 0.16f, thi_w = 0.13f, thi_h = 0.13f, thi_d = 0.36f;
    const float shin_y = seat_top - 0.15f, shin_z = 0.32f, shin_w = 0.12f, shin_h = 0.38f, shin_d = 0.12f;
    const float sarm_y = seat_top + 0.32f, sarm_w = 0.15f, sarm_h = 0.52f, sarm_d = 0.19f;
    const float shand_y = seat_top + 0.05f, shand_w = 0.14f, shand_h = 0.13f, shand_d = 0.17f;
    NS(-leg_x, thi_y, thi_z, thi_w, thi_h, thi_d, pants);  /* thighs, on the seat, forward over its edge */
    NS( leg_x, thi_y, thi_z, thi_w, thi_h, thi_d, pants);
    NS(-leg_x, shin_y, shin_z, shin_w, shin_h, shin_d, pants);   /* shins, knee to pavement */
    NS( leg_x, shin_y, shin_z, shin_w, shin_h, shin_d, pants);
    NS(0.0f, seat_top + 0.34f, seat_z, 0.50f, 0.68f, 0.28f, shirt);     /* torso, narrower and taller: at 0.62 x 0.62 it was a
                                                                          square box with a head on it */
    /* the same one-value-step sleeve the standing crowd got: arms in the torso's own colour are not arms */
    const float sle2[3] = { shirt[0] * NPC_SLEEVE_SHADE, shirt[1] * NPC_SLEEVE_SHADE, shirt[2] * NPC_SLEEVE_SHADE };
    NS(-arm_x, sarm_y, seat_z, sarm_w, sarm_h, sarm_d, sle2);   /* arms, against the torso */
    NS( arm_x, sarm_y, seat_z, sarm_w, sarm_h, sarm_d, sle2);
    NS(-arm_x, shand_y, seat_z, shand_w, shand_h, shand_d, skin);   /* hands on the thighs */
    NS( arm_x, shand_y, seat_z, shand_w, shand_h, shand_d, skin);
    NS(0.0f, seat_top + 0.84f, seat_z, 0.40f, 0.38f, 0.34f, skin);      /* head */
    NS(0.0f, seat_top + 1.04f, 0.04f, 0.42f, 0.10f, 0.36f, dark);      /* hair */
    /* SAME EYES AS THE STANDING CROWD. These were two 0.16 grey boxes on 0.72 skin, so on the shadow side the eye met the
       skin value and vanished -- the seated figure read as faceless at every camera angle, which is what the user saw. White
       sclera with a pupil keeps its value in falling light, and the brows are separate so they cannot fuse into a band. */
    {
        const float sclera[3] = { 0.93f, 0.91f, 0.87f };
        const float pupil[3]  = { 0.10f, 0.09f, 0.10f };
        NS(-0.10f, seat_top + 0.838f, NPC_SEAT_FACE_Z, 0.080f, 0.070f, NPC_FACE_D, sclera);
        NS( 0.10f, seat_top + 0.838f, NPC_SEAT_FACE_Z, 0.080f, 0.070f, NPC_FACE_D, sclera);
        NS(-0.098f, seat_top + 0.834f, 0.212f, 0.032f, 0.036f, 0.008f, pupil);
        NS( 0.098f, seat_top + 0.834f, 0.212f, 0.032f, 0.036f, 0.008f, pupil);
        NS(-0.10f, seat_top + 0.928f, NPC_SEAT_FACE_Z, 0.078f, 0.020f, NPC_FACE_D, dark);
        NS( 0.10f, seat_top + 0.928f, NPC_SEAT_FACE_Z, 0.078f, 0.020f, NPC_FACE_D, dark);
    }
    NS(0.0f, seat_top + 0.705f, NPC_SEAT_FACE_Z, 0.115f, 0.022f, NPC_FACE_D, dark);
    #undef NS
}

/* THE LEAD'S MARK, for the clearance test. */
/* The per-shot count, set by the renderer before the set is built. The env var stays as the override that lets a
   measurement run without a document. */
static int g_crowd_n = -1;
void film_set_crowd(int n) { g_crowd_n = n; }

void film_street_crowd_lead(V3 p)
{
    g_lead_pos = p;
    g_lead_on = 1;
}

void film_street_crowd(Frame *f, Cam *cam, const Tex *t, float local, float gy)
{
    const float GY = gy;
    /* 1.50 m and 1.60 m of spacing, up from 0.95 m. Two citizens at 0.95 m on the same z, seen down a shallow street
       angle, project on top of each other -- "two people inside each other" -- because the pavement is a line and the
       lens compresses it. A crowd needs a metre and a half between bodies to stay two bodies at street depth. */
    npc_at(f, cam, t, -6.30f, -1.05f,  0.25f, (const float[3]){ 0.80f, 0.22f, 0.24f }, GY, 0.0f);
    npc_at(f, cam, t, -4.80f, -1.15f, -0.15f, (const float[3]){ 0.18f, 0.44f, 0.70f }, GY, 0.0f);
    npc_at(f, cam, t,  4.90f, -1.20f, -0.30f, (const float[3]){ 0.86f, 0.66f, 0.18f }, GY, 0.0f);
    npc_at(f, cam, t,  6.50f, -1.05f,  0.10f, (const float[3]){ 0.26f, 0.52f, 0.30f }, GY, 0.0f);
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
        npc_at(f, cam, t, wx, wz, (i & 1) ? 3.14159265f : 0.0f, wtint[i], GY, local * 5.2f + ph);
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
        film_street_box_quads(f, cam, t, v3(bench_x, GY + seat_top, bench_z), v3(1.90f, 0.06f, 0.62f), wood, 1);
        film_street_box_quads(f, cam, t, v3(bench_x, GY + seat_top + 0.52f, bench_z - 0.20f), v3(1.90f, 0.34f, 0.05f), wood, 1);
        for (int bi = -1; bi <= 1; bi += 2) {
            film_street_box_quads(f, cam, t, v3(bench_x + 0.82f * (float)bi, GY + 0.22f, bench_z), v3(0.08f, 0.44f, 0.42f), (const float[3]){ 0.20f, 0.20f, 0.22f }, 1);
        }
        npc_seated(f, cam, t, bench_x - 0.42f, bench_z + 0.60f, 0.0f, (const float[3]){ 0.55f, 0.30f, 0.55f }, GY, seat_top);
        npc_seated(f, cam, t, bench_x + 0.48f, bench_z + 0.60f, 0.0f, (const float[3]){ 0.30f, 0.45f, 0.62f }, GY, seat_top);
    }
    {
        int cn = g_crowd_n > 0 ? g_crowd_n : 0;
        { const char *e = getenv("WU_CROWD_N"); if (e) cn = atoi(e); }   /* the env still wins, for measurements */
        /* BEHIND THE LEAD, NOT BEHIND THE CAMERA. z0 -9 put every rank on the far side of the lens -- 24 figures drew, doubled the
               frame time, and none was in shot. The lead stands at z ~3 and the lens sits in front of him, so the ranks belong at
               positive z, walking away in rows. */
        /* IN THE LENS. 1.30 m spacing put columns at +-2.6 m, which at this distance is outside a 45 degree frame -- the first
           version drew 24 figures, cost 1.40x the frame time, and changed no pixels. 0.85 m keeps eight to a row inside the
           frame the actor stands in. */
        /* A VERTICAL FRAME IS NARROW: at 3.6 m the half-width is 0.85 m, so eight figures across cannot fit and the massing
           drew nothing again. Ranks belong far enough out that the frame is wide: at 9 m the half-width is 2.1 m. */
        /* A VERTICAL FRAME HOLDS A DISTANT CROWD, NOT A NEAR ONE. Measured: at 5.4 m only 3 of 24 figures projected inside the
           frame, because the half-width there is 1.27 m and eight bodies need 4.8 m. Reference 11 fits twenty figures in the
           same 9:16 aspect by putting them far out, where the frame is wide: at 26 m the half-width is 6.1 m. */
        if (cn > 0) film_crowd_massing(f, cam, t, GY, cn, local, 1.2f, 1.6f, 0.9f, 0.0f);   /* rows recede to 4.4 m, like a queue down the street */
    }
}

/* CROWD MASSING -- ranks of figures behind the lead, which is how reference 11 gets its scale.
 *
 * Measured from @averyrunsai (720x1280, 30 fps, 21.667 s, 11 shots at 1.97 s mean): its wides put twenty-plus figures in
 * ranks behind a hero and it never asks one figure to carry a wide. This file's crowd was ten hand-placed citizens dressed
 * into a pavement -- good for a street, useless for a battle, and unreachable from a document because every position is a
 * literal.
 *
 * Count comes from WU_CROWD_N so the cost and the look can be measured before anything in a film changes: unset or 0 draws
 * nothing and the frame is byte-identical to what it was.
 */
void film_crowd_massing(Frame *f, Cam *cam, const Tex *t, float gy, int count, float tm, float dist0, float dz,
                        float spacing, float yaw)
{
    if (count <= 0 || !cam) return;
    int in_frame = 0;
    /* RANKS AROUND THE HERO, NOT AROUND THE ORIGIN. Everything before this placed figures in world z (behind the lens once,
       outside a 45 degree frame twice) -- three placements, three measured misses. The crowd belongs behind the figure the
       shot is about, so the basis is: the lead's own mark, the lens's right vector, and the direction away from the lens. */
    /* WORLD SPACE, NOT LENS SPACE. This block used to build the crowd out of cam->eye, cam->fwd and cam->right: the
       ranks stood where the camera was looking, along the camera's own sideways vector, at depths measured from the
       lens. That is a billboard with extra steps. Orbit the camera and the crowd orbits with it, so the world never
       turns and nothing is ever seen from the side; the figures are a backdrop painted on the lens. The crowd now
       stands on the pavement in world coordinates -- rows along world X, ranks along world -Z -- so the camera can
       move through it. */
    V3 origin = g_lead_on ? g_lead_pos : v3(0.0f, gy, 2.0f);
    V3 back = v3(0.0f, 0.0f, -1.0f);

    for (int i = 0; i < count; ++i) {
        const int row = i / 8, col = i % 8;
        const unsigned h = (unsigned)i * 2654435761u;
        const float jr = (float)((h >> 8) & 255) / CROWD_BYTE_MAX - 0.5f;
        const float jd = (float)((h >> 16) & 255) / CROWD_BYTE_MAX - 0.5f;
        /* ALONG THE STREET, NOT INTO IT. Rows were laid straight back from the hero, which on this shot means into the
           shopfront: the ranks measured a 28% x 17% bbox exactly over the facade strip and never once showed a body. The
           row axis is the lens's right vector (the street runs across the frame), the rank axis is the back vector. */
        const int side_axis = getenv("WU_CROWD_AXIS") && getenv("WU_CROWD_AXIS")[0] == 's';
        /* FOREGROUND RANKS. Behind-the-hero ranks at 4-6 m in a night street are 2.3 % of frame and read as nothing
           (measured three palettes: delta 37, 38, 64). Bodies between the lens and the subject need no detail to read --
           a dark shoulder at each edge is a crowd, because that is how a crowd is normally framed. */
        const int fg = getenv("WU_CROWD_FG") && getenv("WU_CROWD_FG")[0] == '1';
        /* A RING, NOT A SLAB. Half the ranks stand between the lens and the subject, half behind: the front bodies need no
           detail to read as people (a shoulder at the edge is enough) and the back ones give the street depth. Measured
           before the split: behind-only ranks changed 2.3 % of frame and read as nothing; foreground-only filled 49 % of
           the frame and put bodies on both edges of a shot that the hero still owned. */
        const int front = fg ? 1 : (i & 1);
        /* QUEUE MODE (WU_CROWD_AXIS=s): a single file receding in depth from beside the lead —
           the endless-line evidence (GAPS G). The old side-axis spread figures along X at the
           lead's own depth, so all but the front rank fell outside the frame: measured, only
           the lead + 1 foreground figure showed. Depth grows linearly; perspective does the rest. */
        float depth = side_axis ? (1.5f + (float)i * 0.55f + jd * 0.3f) : (dist0 + (float)row * dz + jd * 0.4f);
        if (front && !side_axis) depth = -(1.5f + (float)(row % 2) * 0.8f + jd * 0.2f);
        /* CHARGE: the ranks surge toward the lens over the shot (parody batch 5, B2 upgrade).
           Speed from pedestrian research: free-flow walk 1.2-1.5 m/s, dense crowd <0.5 m/s at
           4 ppl/m^2 — a hurried charge in a packed street sits between, 0.45-0.70 m/s per figure
           (hash-jittered), capped at 2.4 m of travel so a long shot does not empty the ranks into
           the lens. Queue mode (side_axis) stays static: the line shuffles, it does not charge.
           WU_CROWD_STATIC=1 freezes it for measurement renders. */
        float fig_spd = 0.0f;   /* this figure's surge speed (batch 9: drives its walk phase below) */
        if (!side_axis && tm > 0.0f && !(getenv("WU_CROWD_STATIC") && getenv("WU_CROWD_STATIC")[0] == '1')) {
            fig_spd = CROWD_SURGE_BASE + CROWD_SURGE_SPAN * (float)((h >> 10) & 63) / 63.0f;
            float adv = tm * fig_spd;
            if (adv > CROWD_SURGE_CAP) adv = CROWD_SURGE_CAP;
            depth -= adv;
        }
        const float along = 0.0f;
        /* A FAN, NOT A FIXED PITCH. A 9:16 frame's half-width is 0.235 x depth, so a fixed 0.9 m spacing puts the outer
           columns 3.3 m off-axis at 1 m depth -- measured u -2365 px, i.e. miles outside the frame. Scaling the lateral
           offset with depth keeps every rank inside the wedge the lens actually sees, which is also how a real crowd
           recedes. */
        const float lat = side_axis ? jr * 0.5f : ((float)col - 3.5f) * spacing * (0.06f * depth) + jr * 0.30f;
        /* BODIES BREATHE. Twenty-four statues in a row read as scenery, not as a crowd -- reference 11's ranks shift weight
           and turn their heads. Two centimetres of sway at 0.3 Hz per figure, phase from the same hash that sets the tint,
           so the motion is stable frame to frame and identical across rebuilds. */
        const float ph = (float)(h >> 24) / CROWD_BYTE_MAX * 6.2831853f;
        const float sway = 0.02f * sinf(1.9f * tm + ph) + 0.008f * sinf(4.1f * tm + 2.0f * ph);
        const float swayz = 0.015f * sinf(1.4f * tm + 1.7f * ph);
        V3 p = v3(origin.x + (lat + along) + sway, gy,
                  origin.z + back.z * depth + swayz);
        /* COATS, NOT SWATCHES. The first palette threw saturated primaries at a night street and the ranks read as coloured
           slabs (measured: crop diff showed green/yellow/red blocks behind the hero). A crowd wears dark, desaturated
           clothing; the variation should be in value and a little in hue, not in chroma. */
        static const float coats[6][3] = {
            /* MID-TONE, LOW CHROMA. Two measured failures bracket this: saturated primaries at 0.22-0.77 read as coloured
               slabs (max delta 64), and dark coats at 0.09-0.17 read as nothing at all (max delta 37, invisible in the
               crop). A night crowd is silhouetted against whatever is lit behind it, so its value has to sit just above
               the street: 0.20-0.34, chroma under a tenth. */
            { 0.215f, 0.220f, 0.235f },   /* charcoal */
            { 0.185f, 0.205f, 0.265f },   /* navy */
            { 0.245f, 0.205f, 0.170f },   /* brown */
            { 0.200f, 0.220f, 0.185f },   /* olive */
            { 0.255f, 0.180f, 0.180f },   /* maroon */
            { 0.300f, 0.300f, 0.310f },   /* light grey */
        };
        g_npc_s = 0.93f + 0.14f * (float)((h >> 20) & 15) / 15.0f;   /* height variation: identical figures read as stamps */
        const int ci = (int)((h >> 4) % 6u);
        const float vshake = 0.90f + 0.22f * (float)((h >> 12) & 15) / 15.0f;
        const float tint[3] = { coats[ci][0] * vshake, coats[ci][1] * vshake, coats[ci][2] * vshake };
        {   /* never draw a figure the surge carried through the lens plane */
            V3 pv = cam_view(cam, p);
            if (pv.z < CROWD_LENS_GUARD) { g_npc_s = 1.0f; continue; }
        }
        /* WALK CYCLE (batch 9): a surging figure walks — phase rate matched to its own surge
           speed so feet do not skate: stride length 0.68 m (research: 70-82 cm at comfortable
           speed; the 0.17 m leg offset draws a 0.68 m stride), phase = 2*pi*v/0.68 * tm.
           Static/queue figures keep phase 0 (standing). Per-figure hash phase offsets the ranks. */
        const float wph = fig_spd > 0.0f ? (tm * fig_spd * CROWD_WALK_RATE + (float)((h >> 8) & 255) / CROWD_BYTE_MAX * 6.28318f) : 0.0f;
        npc_at(f, cam, t, p.x, p.z, yaw, tint, gy, wph);
        g_npc_s = 1.0f;
        { float u = 0, v = 0, zz = 0;
          /* cam_project takes a VIEW-SPACE point -- every other caller wraps with cam_view(). Handed a world point it returns
             nonsense (u -2365 px, v -344 px) and the counter reported 0 of 24 on a frame where the crowd was plainly
             standing in shot. */
          cam_project(cam, cam_view(cam, v3(p.x, gy + 0.9f, p.z)), &u, &v, &zz);
          if (getenv("WU_CROWD_DEBUG") && i < 3)
              fprintf(stderr, "  fig %d lat %.2f depth %.2f wph %.2f spd %.2f -> u %.3f v %.3f z %.2f\n", i, (double)lat, (double)depth,
                      (double)wph, (double)fig_spd, (double)u, (double)v, (double)zz);
          /* cam_project's u,v are NORMALISED (about -1..1), not pixels: a counter written against cam->w reported 0 of 20
             on a frame where nine figures were plainly standing in shot. */
          if (zz > 0.1f && u >= 0.0f && u < (float)cam->w && v >= 0.0f && v < (float)cam->h) in_frame++; }
    }
    if (getenv("WU_CROWD_DEBUG"))
        fprintf(stderr, "crowd_massing: %d of %d figures project inside the frame (lead %d, depth0 %.1f)\n",
                in_frame, count, g_lead_on, (double)dist0);
}

