/* toon_lens — the shot's camera at a time inside the shot, as one pure function.

   The host derives the lens in three steps: the authored eye and look point, a travel across the shot plus a
   handheld sway, and a gentle push. That derivation lived inline in the render loop, which was fine while the only
   caller was the loop. The reframe solver (toon_vis.c) needs the same lens at times the loop is not currently
   rendering -- the start, middle and end of a shot -- and a second hand-written copy of the arithmetic would be a
   second opinion about where the camera is, which is exactly the kind of drift this tree keeps deleting.

   `u` is the shot-local progress 0..1, `t` the absolute film time (the sway is on the global clock), and `motion`
   the dial. The return value is the authored eye-to-look distance BEFORE the 20 m clamp, so the caller can report a
   shot that was pulled back.

   TOON_NO_CAM_MOTION compiles the motion out for the props probes, whose shot pairs differ in nothing but a prop
   switch; it must switch off travel, sway and push here for the same reason it did in the loop. */
#ifndef TOON_LENS_H
#define TOON_LENS_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../src/wu_camera.h"
#include "../src/wu_math.h"
#include "film_framing.h"
#include "film_sets.h"

static inline float toon_lens_at(float cam[3], float look[3], float u, float t, float motion)
{
    float bx = cam[0] - look[0], by = cam[1] - look[1], bz = cam[2] - look[2];
    float bd = sqrtf(bx * bx + by * by + bz * bz);
    if (bd > 20.0f) {
        float k = 20.0f / bd;
        cam[0] = look[0] + bx * k; cam[1] = look[1] + by * k; cam[2] = look[2] + bz * k;
    }
    float dx = look[0] - cam[0], dy = look[1] - cam[1], dz = look[2] - cam[2];
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dist < 0.05f) dist = 0.05f;
    float fx = dx / dist, fz = dz / dist;
    float rx = fz, rz = -fx;                       /* horizontal right vector: cross(fwd, up) with up=+y */
    float rl = sqrtf(rx * rx + rz * rz);
    if (rl < 1e-4f) { rx = 1.0f; rz = 0.0f; rl = 1.0f; }
    rx /= rl; rz /= rl;
#ifndef TOON_NO_CAM_MOTION
    float truck = 0.12f * motion * dist * (u - 0.5f);
    float swayx = 0.020f * motion * sinf(6.2831853f * t / 2.70f);
    float swayy = 0.012f * motion * sinf(6.2831853f * t / 3.90f + 1.1f);
    cam[0] += rx * truck + swayx;  cam[1] += swayy;  cam[2] += rz * truck;
    look[0] += rx * truck * 0.45f; look[1] += swayy * 0.35f; look[2] += rz * truck * 0.45f;
    /* THE PUSH WAS NOT ON THE DIAL. Every shot pushed 2% of the camera-to-subject distance forward over its
       length, unconditionally -- so a shot with motion 0 still crept, and the harness measured 163k of 187k bytes
       changing across a shot nobody had asked to move. A push is a move like any other and belongs to the same
       dial: WU_MOTION=5 brings back exactly what the films used to do. */
    cam[0] += dx * 0.02f * u * motion; cam[1] += dy * 0.02f * u * motion; cam[2] += dz * 0.02f * u * motion;
#else
    (void)u; (void)t; (void)motion; (void)rx; (void)rz;
#endif
    return bd;
}

/* THE SHOT'S CAMERA AT u, guards included.

   The render loop does not use the authored eye directly: it first asks whether the authored lens holds either actor
   (toon_framing_holds) and, if not, re-aims along the authored ray at a fixed figure height unless the new eye stands
   in the shopfront stand; then it backs the eye out of the stand along its own view ray; then it applies the travel,
   the sway and the 20 m bound (toon_lens_at). Every one of those steps changes where the camera is, so a reframe
   solver that re-derived the lens from the authored values alone would measure a camera the film never draws -- which
   is what happened on the first version of item 30's fix: the solver cleared a shot at 1.00 and the rendered frame
   came back "SUBJECT NOT IN FRAME" because the render's camera had been pulled 30 cm further in by the derived-framing
   step the solver never ran.

   One function, called by the loop and by the solver, so there is one answer. verbose prints the 20 m clamp. */
static inline float toon_shot_cam(float cam[3], float look[3], float sx, float sz, float cx, float cz,
                                  float fov, int set, float u, float t, float motion,
                                  int W, int H, int insert, int verbose)
{
#ifndef TOON_NO_CAM_MOTION
    /* AN INSERT HAS NO SUBJECT IN FRAME BY CONSTRUCTION, so every guard below would fire on it: the re-aim exists to
       put the subject inside the lens, and an insert is the shot that deliberately leaves him out. Before this flag the
       camera was re-aimed onto the actor and the insert rendered as another portrait of him -- measured, not guessed:
       the tag insert came back as a chest crop with the car behind. The insert keeps the eye and the aim the writer
       authored and nothing else touches it. */
    if (insert) return 0.0f;
    float frac = 0.62f;
    int have_ask = 0;   /* 1 when `frac` was recovered from the authored lens rather than left at the fallback */
    /* THE GUARD PRESERVES THE ASK, IT DOES NOT SUBSTITUTE ITS OWN. The re-aim below targets `frac`, and `frac` was a
       constant 0.62 -- so every shot the guard rejected landed at 0.62 of frame height whatever size the beat asked
       for, and a four-class ladder arrived as one size. The ask is recoverable from the authored lens: the generator
       placed the eye at 2.11 / (2 tan(fov/2) frac) on the horizontal, so the same formula read backwards gives the
       class back. Only a number inside the range the guard can actually draw is accepted; anything else keeps 0.62. */
    {
        float dx0 = cam[0] - sx, dz0 = cam[2] - sz;
        float d0 = sqrtf(dx0 * dx0 + dz0 * dz0);
        if (d0 > 1e-3f) {
            float ask = 2.11f / (2.0f * tanf(fov * 3.14159265f / 360.0f) * d0);
            if (ask >= 0.15f && ask <= 2.60f) { frac = ask; have_ask = 1; }
        }
        /* THE OLD GUARD, RESTORED FOR THE CONTROL. tools/framing_gate.sh runs the film a second time with this set and
           requires it to FAIL: a gate that passes with the defect put back is not measuring the fix. have_ask stays 1
           (with frac forced to 0.62) so the measurement loop below actively re-aims every asked shot at the guard's
           own size. It used to clear have_ask instead, and once the generator's analytic placement got accurate the
           control went vacuous: nothing re-aimed, shots landed at their asks anyway, and the gate passed with the
           defect "restored" -- a control that cannot fail is decoration. */
        if (getenv("WU_GUARD_FIXED")) { frac = 0.62f; have_ask = 1; }
        /* WU_FORCE_FRAC: ask every shot for one size, so a single frame can be rendered at a class the ladder does not
           emit (it is how the 2.20 face crop was found to be blocked by the set rather than by the arithmetic). */
        { const char *ff = getenv("WU_FORCE_FRAC"); if (ff) { frac = (float)atof(ff); have_ask = 1; } }
    }
    V3 subj = v3(sx, 1.05f, sz);
    Cam hold = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), fov, W, H);
    /* ||, NOT &&. Reframing only when BOTH the subject and the look point fall outside the frame means one of them can be
       cropped by the edge while the shot passes -- which is what frame 900 shipped: actor B half out of frame at the right
       edge, composition test satisfied because it was only ever asked about the subject. Either body outside is a reframe. */
    /* A CLOSE-UP IS A SHOT THAT CROPS, so the whole-figure test cannot be the only door. hf is filled in even when the
       test fails, and a figure larger than 0.72 of the frame is a close-up by definition: it passes on its head instead.
       0.92 was the first threshold and it never fired, because a 0.88 class puts the figure at 0.88 -- under the line --
       and the feet, not the head, are what is outside.
       Without this every 0.88 class in film2 was re-aimed to the guard's own 0.62 and the film shipped 23 whole-body
       shots, one frame each measured at 0.60. */
    float hfa = 0.0f, hfb = 0.0f;
    int ok_a = toon_framing_holds(&hold, sx, sz, &hfa);
    /* THE THIRD MARK IS NOT ALWAYS A BODY. film2's generated table writes 40.000 for a mark a beat does not use, and 40 m
       behind the lens is not a subject: the test projected it at 28518 and reported "framing broke", so every shot with an
       unused third mark -- which is most of them -- was re-aimed to the guard's 0.62 no matter what size the beat asked
       for. Past the 15 m placeholder guard there is no body to protect. */
    int ok_b = (cx * cx + cz * cz) < 225.0f ? toon_framing_holds(&hold, cx, cz, &hfb) : 1;
    if (!ok_a && hfa >= 0.70f) ok_a = toon_head_framed(&hold, sx, sz);
    if (!ok_b && hfb >= 0.70f) ok_b = toon_head_framed(&hold, cx, cz);
    if (getenv("WU_CAMDBG"))
        fprintf(stderr, "camdbg subj(%.2f,%.2f) hfa %.3f hfb %.3f ok_a %d ok_b %d cam(%.2f,%.2f,%.2f) look(%.2f,%.2f,%.2f)\n",
                (double)sx, (double)sz, (double)hfa, (double)hfb, ok_a, ok_b,
                (double)cam[0], (double)cam[1], (double)cam[2],
                (double)look[0], (double)look[1], (double)look[2]);
    if (!ok_a || !ok_b) {
        /* AIM BY MEASURING, NOT BY ARITHMETIC. The analytic distance d = 2.11 / (2 tan(fov/2) ask) is exact only for a
           subject plane square to the lens and centred in it. A tight crop pitches the eye up at the face, and the
           projection stops being linear: asked for 2.20 the film framed 2.41 at one shot and 2.16 at another, a 0.21
           spread the gate caught as "outside 0.05". So place the eye with the formula and then CORRECT IT by what the
           camera measures -- up to four steps, each one scaling the eye's distance by measured/asked, because the
           height fraction goes as 1/d. The loop refuses a step the stand blocks, which is the only reason to stop early. */
        V3 d0 = v3(cam[0] - subj.x, cam[1] - subj.y, cam[2] - subj.z);
        float dl = sqrtf(d0.x * d0.x + d0.y * d0.y + d0.z * d0.z);
        if (dl > 1e-3f) {
            float want = 2.11f / (2.0f * tanf(fov * 3.14159265f / 360.0f) * frac);
            float nx = subj.x + d0.x / dl * want, ny = subj.y + d0.y / dl * want, nz = subj.z + d0.z / dl * want;
            if (!film_set_stand_blocks(set, nx, ny, nz)) {
                cam[0] = nx; cam[1] = ny; cam[2] = nz;
                look[0] = subj.x; look[1] = subj.y; look[2] = subj.z;
            }
        }
    }
#else
    (void)sx; (void)sz; (void)cx; (void)cz; (void)fov; (void)W; (void)H;
#endif
    /* BACK OUT OF THE STAND ALONG THE VIEW RAY, never toward the look point: stepping at the subject cannot leave an
       occluder standing between the two. */
    for (int guard = 0; guard < 20 && film_set_stand_blocks(set, cam[0], cam[1], cam[2]); ++guard) {
        cam[0] += (cam[0] - look[0]) * 0.10f;
        cam[1] += (cam[1] - look[1]) * 0.10f;
        cam[2] += (cam[2] - look[2]) * 0.10f;
    }
    /* EVERY SHOT THAT ASKED FOR A CLASS IS AIMED BY MEASUREMENT, and it is measured HERE -- after the eye has been
       backed out of the shopfront stand, because that loop moves the camera too and a correction taken before it is
       correcting a camera the film does not draw. The analytic distance is only exact for a subject plane square to
       the lens; a 2.20 crop pitches up at a face and framed 2.41. Each step scales the eye's distance by
       measured/asked (the fraction goes as 1/d); a step the stand refuses is retried at half and then a quarter, so a
       wall narrows the correction instead of cancelling it. */
    if (have_ask) {
        for (int it = 0; it < 6; ++it) {
            Cam probe = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), fov, W, H);
            float got = 0.0f;
            toon_framing_holds(&probe, sx, sz, &got);
            if (got < 0.02f) break;
            float ratio = got / frac;
            if (ratio > 0.985f && ratio < 1.015f) break;
            float ex = subj.x - cam[0], ey = subj.y - cam[1], ez = subj.z - cam[2];
            float el = sqrtf(ex * ex + ey * ey + ez * ez);
            if (el < 1e-3f) break;
            float step = 1.0f - ratio;
            int moved = 0;
            for (int try = 0; try < 3 && !moved; ++try) {
                float k = step * (try == 0 ? 1.0f : (try == 1 ? 0.5f : 0.25f));
                float tx = cam[0] + ex * k, ty = cam[1] + ey * k, tz = cam[2] + ez * k;
                if (!film_set_stand_blocks(set, tx, ty, tz)) { cam[0] = tx; cam[1] = ty; cam[2] = tz; moved = 1; }
            }
            if (!moved) break;
        }
    }
    (void)verbose;
    if (getenv("WU_CAMDBG2"))
        fprintf(stderr, "camdbg2 after guards cam(%.2f,%.2f,%.2f) look(%.2f,%.2f,%.2f) u %.2f\n",
                (double)cam[0], (double)cam[1], (double)cam[2], (double)look[0], (double)look[1], (double)look[2], (double)u);
    float bd_ret = toon_lens_at(cam, look, u, t, motion);
    if (getenv("WU_CAMDBG2"))
        fprintf(stderr, "camdbg2 drawn cam(%.2f,%.2f,%.2f) look(%.2f,%.2f,%.2f)\n",
                (double)cam[0], (double)cam[1], (double)cam[2], (double)look[0], (double)look[1], (double)look[2]);
    return bd_ret;
}


/* THE YAW THE LENS ACTUALLY DRAWS. A character whose facing disagrees with the direction to the eye by more than a
   right angle is turned to the lens, because a shot staged at 143 degrees put the back of a blank skull in frame for
   its whole length. That correction lived inside the render loop, so every measurement that was handed `sh->ayaw`
   built its silhouette from a body facing somewhere the frame does not contain: film2 shot 2 measured A at fit 0.81
   and B at 0.65 -- both below the 0.90 veto -- for a frame in which both actors were drawn facing the camera. The
   correction is a function of the yaw, the eye and the mark, so it lives here and both the loop and the solver use it. */
static inline float toon_yaw_to_lens(float yaw, float ex, float ez, float mx, float mz)
{
    float fx = sinf(yaw), fy = cosf(yaw);
    float dx = ex - mx, dz = ez - mz;
    float dl = sqrtf(dx * dx + dz * dz);
    if (dl > 1e-4f && (fx * dx + fy * dz) / dl < -0.15f) return atan2f(dx, dz);
    return yaw;
}


/* WHERE THE TWO BODIES STAND AT u, as one pure function.

   A walks his authored path (ax,az)->(bx,bz); B stands on the shot's look point (cx,cz); the reframe decision may
   shift the mark of the body it protects; and B is then kept a shoulder's width from A, because two bodies inside
   1.10 m of each other read as one broken body (item 25's "multiple people are inside one person").

   WHY THIS IS A FUNCTION AND NOT A BLOCK IN THE LOOP. The reframe solver has to measure the frames the film draws,
   and until item 31 it measured A at A's mark and never placed B at all -- so on `why` shot 3 it scored the shot
   0.93 on A while the frame's verdict measured B at 1.00, and orbited the camera -25 degrees to rescue a body the
   gate was not scoring. A solver with its own copy of the placement would measure a cast the loop had not staged,
   which is the same class of defect as the two-marks / yaw / camera drifts this tree has already paid for.

   `who` names the body the standing-room offset is applied to (0 = A, 1 = B); off_x/off_z are metres, and zero
   means "no standing room". The >15 m placeholder snap lives here too: an interpolated mark that lands outside the
   set is a missing value, not a position (see the loop's note on (40,40)). */
static inline void toon_cast_place(V3 *pa, V3 *pb, float ax, float az, float bx, float bz, float u,
                                   float cx, float cz, float stand_y, int who, float off_x, float off_z,
                                   float ex, float ez, float bx2, float bz2)
{
    pa->x = ax + (bx - ax) * u;  pa->y = stand_y;  pa->z = az + (bz - az) * u;
    /* B walks too when the shot gives him an end mark (bx2,bz2): same linear rule as A. 0,0 = hold. */
    if (bx2 != 0.0f || bz2 != 0.0f) { pb->x = cx + (bx2 - cx) * u; pb->z = cz + (bz2 - cz) * u; }
    else { pb->x = cx; pb->z = cz; }
    pb->y = stand_y;
    if (pa->x * pa->x + pa->z * pa->z > 225.0f) { pa->x = cx; pa->z = cz; }   /* 15 m: the placeholder guard */
    if (who == 0) { pa->x += off_x; pa->z += off_z; }
    if (who == 1) { pb->x += off_x; pb->z += off_z; }
    /* B IS KEPT A SHOULDER'S WIDTH FROM A, last, so the separation survives whichever mark the reframe moved.
       AND ACROSS THE LENS, NOT ALONG IT. When the two marks coincide -- which they do in every shot of film2's
       generated table, b defaults to a -- the fallback direction was world +x. From a camera looking down -z that is
       side by side and fine; from a camera looking down +-x it puts B directly behind A, and frame 1700 rendered as one
       actor's back with the other's cap and one yellow hand poking out of it. The camera's own right vector is the axis
       that always works: two people standing next to each other are separated across the picture whatever the angle. */
    float dx = pb->x - pa->x, dz = pb->z - pa->z;
    float d = sqrtf(dx * dx + dz * dz);
    const float need = 1.10f;
    /* AN AUTHORED MARK OUTRANKS THE SEPARATION CLAMP. cx,cz == 40,40 is the emitter's "the neighbour has no mark" placeholder;
       anything else is a place the document put him, and a man who was told to stand on the kerb must not be dragged along
       the pavement because the lead walked away from him. That clamp is why "He stayed at the stop" could not be staged:
       the one character whose function in the scene is not to move was welded to the one who does. */
    const int b_authored = (fabsf(cx) < 30.0f && fabsf(cz) < 30.0f);
    if (!b_authored && d < need) {
        float vx = pa->x - ex, vz = pa->z - ez;
        float vl = sqrtf(vx * vx + vz * vz);
        float rx = 1.0f, rz = 0.0f, side = 1.0f;
        if (vl > 1e-3f) { rx = -vz / vl; rz = vx / vl; }
        if (d > 1e-3f && dx * rx + dz * rz < 0.0f) side = -1.0f;   /* keep the side the shot asked for */
        pb->x = pa->x + rx * side * need;
        pb->z = pa->z + rz * side * need;
    }
}

/* OVER-THE-SHOULDER EYE (frame:'ots', head_frame==2; head_b names the SUBJECT, the other actor is the
   foreground). The head solve's camera stands FRONT-of-subject, so a partner placed between lens and subject
   is seen edge-on from his back-quarter: three tuned marks (twobit, measured) all rendered a fragmented
   head-lobe/neck-strip/shoulder-lobe with the subject's shoulder wedged in the notch. The OTS camera must
   sit BEHIND the foreground partner, on his facing axis stepped back and to one side, aimed past him at the
   subject's head centre. back/side defaults put the foreground ~14% of width at the head, ~33% at the
   shoulder (research: 20-33% occupancy, subject face protected); WU_OTS_BACK/WU_OTS_SIDE probe them. */
static inline void toon_ots_eye(V3 pa, V3 pb, float ayaw, float byaw, int head_b, float eye[3], float look[3])
{
    V3 sp = head_b ? pb : pa, fp = head_b ? pa : pb;
    float syaw = head_b ? byaw : ayaw;
    float hy = getenv("WU_HEAD_Y") ? (float)atof(getenv("WU_HEAD_Y")) : 1.76f;
    float shy = (sp.y > 0.05f ? sp.y : 0.0f) + hy, fhy = (fp.y > 0.05f ? fp.y : 0.0f) + hy;
    /* AXIS-based, not yaw-based: eye on the fg->subject axis, stepped back and to one side. A yaw-derived eye
       inherits every yaw lerp in flight (measured: shot4's eye landed 0.73 m off-axis, foreground actor out of
       frame entirely); the axis cannot drift because both heads are placed quantities. The foreground actor
       still faces the subject (document yaw) so we see his back; the axis only places the lens. */
    float ax = sp.x - fp.x, az = sp.z - fp.z;
    float al = sqrtf(ax * ax + az * az);
    if (al < 1e-3f) { ax = 1.0f; az = 0.0f; al = 1.0f; }
    ax /= al; az /= al;
    float back = getenv("WU_OTS_BACK") ? (float)atof(getenv("WU_OTS_BACK")) : 0.70f;
    float side = getenv("WU_OTS_SIDE") ? (float)atof(getenv("WU_OTS_SIDE")) : 0.38f;   /* 0.45 left the shoulder disconnected, 0.36 connected but head ~38% wide (both frame-verified) */
    eye[0] = fp.x - ax * back + az * side;
    eye[1] = fhy + 0.04f;
    eye[2] = fp.z - az * back - ax * side;
    look[0] = sp.x + sinf(syaw) * 0.03f;
    look[1] = shy;
    look[2] = sp.z + cosf(syaw) * 0.03f;
}

#endif /* TOON_LENS_H */
