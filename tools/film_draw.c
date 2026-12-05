#include "film_draw.h"
#include "film_light.h"
#include "film_post.h"
#include "film_gait.h"

#include <stdio.h>      /* fprintf: the visibility instrument reports through stderr */

void film_draw_subframe(Frame *f, Cam *cam, const FilmDrawReq *r, float *lin, int w, int h)
{
    /* POSED FIRST, then the set. The set builds the shadow map from the mesh it is handed, and it used to be handed
       the mesh before this frame's pose was applied — so the character's shadow was one frame behind his body. At an
       idle's amplitude that is invisible; at a stride it is 2 cm of lag on every frame, and it showed up the moment
       the walk existed to be measured. */
    /* The subject's displacement from the point it was BUILT on: the shot's staging, plus the stride when it walks.
       ONE number, handed to the shadow pass and to the draw, because a body and its shadow on different marks was a real
       defect here before the walk existed. A zero displacement is m4_trs(0,0,1) — the identity, bit for bit — so a film
       that stages nothing takes the arithmetic it has always taken. */
    V3 shift = r->stage;
    if (r->cast) {
        if (r->cast_walk) {
            GaitFrame gf;
            /* PER-SHOT PHASE SEED. gait time is already per-shot (cut_local_at subtracts the shot start), so the old
               ledger claim that a cut "jumps the cycle" was wrong -- but the opposite artifact is real: every shot starts
               at clip time 0, so consecutive cuts of a walking actor land on the SAME footfall and read as a stutter.
               The phase moves the joints only; `advance` stays a function of r->local so the body never teleports. */
            static int seed_on = -1;
            if (seed_on < 0) { const char *e = getenv("WU_GAIT_SEED"); seed_on = (e && e[0] == '0') ? 0 : 1; }
            float phase = 0.0f;
            if (seed_on) {
                float u = 0.37f * (float)r->shot;
                u -= (float)(int)u;
                phase = gait_cycle() * u;
            }
            if (getenv("WU_GAITDBG"))
                fprintf(stderr, "gaitdbg shot %d local %.3f phase %.3f\n", r->shot, r->local, phase);
            gait_pose_phased(r->cast, r->local, phase, &gf);
            shift = v3(shift.x + gf.body.x, shift.y + gf.body.y, shift.z + gf.body.z);
        } else {
            cast_pose_idle(r->cast, r->t);
        }
        /* the lead talks, so he carries the full gesture; the second actor carries a fraction of it */
        if (r->cast) cast_gesture(r->cast, r->local, 1.0f);
    }

    film_build_set(f, cam, r->shot, r->sets, r->local, r->dur, r->glow_gain,
                   r->cast ? cast_mesh(r->cast) : NULL, shift, r->night);

    /* SUBJECT VISIBILITY, measured against the SET ONLY -- this runs before the cast is drawn, so the scene depth here
       contains no part of the actor and the comparison needs no epsilon to compensate for self-intersection. The same
       probe in toon.c runs after the actor, where self-comparison shows up as a few millimetres and had to be filtered
       out with a 10 cm threshold; here it is exact. */
    if (r->cast && getenv("WU_VIS")) {
        long seen = 0, hidden = 0, below = 0, fit = 0;
        float fh = 0.0f;
        /* yaw 0: cast_draw_shift draws at yaw 0, so the mask here IS the body the lens drew. fit_px is unused on this
           path -- the probe runs before the cast is drawn, on purpose, so the set is the only thing in the depth
           buffer and the comparison needs no epsilon. */
        if (cast_visibility(r->cast, cam, w, h, shift, 0.0f, f, &seen, &hidden, &below, &fit, &fh)) {
            fprintf(stderr, "vis frame %d set %d local %.2f: %.2f visible (%ld/%ld) height %.2f, hidden %ld (%ld below midline)\n",
                    (int)r->frame, r->shot->set, (double)r->local,
                    (double)((float)seen / (float)(seen + hidden)), seen, seen + hidden, (double)fh, hidden, below);
        } else {
            fprintf(stderr, "vis frame %d set %d local %.2f: SUBJECT NOT IN FRAME\n",
                    (int)r->frame, r->shot->set, (double)r->local);
        }
    }

    /* drawn after the set, before shading, so the character is lit and shadowed like the ground it stands on */
    if (r->cast) cast_draw_shift(r->cast, f, cam, shift);
    /* The second body, after the set and after the lead, holding a pose rather than running a clip. Its shadow is not
       cast: film_build_set receives one mesh and this is drawn past that call. A two-hander therefore wants a light setup
       whose key does not need its shadow to read -- or the mesh list grows, which is a job for when a film needs it. */
    if (r->cast2 && r->pose2) {
        if (getenv("WU_YAWDBG"))
            fprintf(stderr, "yawdbg frame %d shot %d: B stage (%.2f,%.2f) yaw2 %.4f rad (%.1f deg) pose2 %d\n",
                    (int)r->frame, (int)(r->shot - r->shot0), (double)r->stage2.x, (double)r->stage2.z,
                    (double)r->yaw2, (double)(r->yaw2 * 57.2958f), (int)r->pose2);
        cast_pose_at(r->cast2, r->pose2, r->t);
        cast_gesture(r->cast2, r->local, 0.45f);
        cast_draw_at(r->cast2, f, cam, r->stage2, r->yaw2);
    }

    shade_pass(f, cam);

    /* THE BACKDROP, between the shade pass and the post chain. The depth buffer is final here and nothing has been
       graded yet, which is the only window where "no geometry reached this pixel" is still known and the sky can
       receive the same look as everything else. v1 of the sky body shipped this ordering in the demo and the item-16
       gate hashed it; this is the film record's route to the same call.
       sky_apply refuses a frame with no depth buffer and fills nothing where geometry exists, so the pass owns both
       edge cases and this caller does not restate them. */
#ifndef WU_FILM_NO_SKY
    Sky sky;
    if (film_light_sky(r->shot, &sky)) sky_apply(f, cam, &sky, r->sky_st);
#else
    /* The negative control `make film_sky_gate` builds: the record still carries its sky, film_light_sky still says
       yes, and the pass is compiled out. The gate must fail on exactly the printed count and the frame hash — which is
       the only way to know the count it checks is the pass's and not a number the tool prints on its own. */
    (void)r; (void)f; (void)cam;
#endif

    /* The post chain, including the sRGB decode that has to happen BEFORE ACES — and the calibrated exposure — lives in
       film_post. Getting that order wrong turned the first render into a grey wash, and it cost a day to find. */
    film_post_frame(f, lin, w, h, r->shot->set, r->night, r->expo, r->seed);
}
