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
            gait_pose(r->cast, r->local, &gf);
            shift = v3(shift.x + gf.body.x, shift.y + gf.body.y, shift.z + gf.body.z);
        } else {
            cast_pose_idle(r->cast, r->t);
        }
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
