/* WHAT SIZE THE FRAME ACTUALLY GETS, printed once per shot.

   The generator's ladder is a camera distance, and three things stand between that distance and the picture: the
   framing guard's re-aim, backing the eye out of the shopfront stand, and the travel/sway in toon_lens_at. The guard
   decides with toon_framing_holds, so the landed number is measured with the same function on the final camera.

   This lives in its own header because tools/toon.c is at the 600-line ceiling (size_gate) and the measurement is
   not the render loop's business: the loop says when, this says what.

   `want` is the class the script asked for, carried in the shot table behind TOON_SHOT_WANT (film2 writes it; the
   older tables do not, and print 0.000, which a gate reads as "no class asked"). */
#ifndef TOON_SIZE_H
#define TOON_SIZE_H

#include <stdio.h>
#include <stdlib.h>

#include "toon_actor.h"

static inline void toon_report_size(const Cam *c, const ToonShot *sh, int shot)
{
    static char done[128];
    if (!getenv("WU_SHOTSIZE") || done[shot & 127]) return;
    done[shot & 127] = 1;
    float fa = 0.0f, fb = 0.0f, want = 0.0f;
    toon_framing_holds(c, sh->ax, sh->az, &fa);
    /* the third mark is not always a body: the table writes 40.000 for a mark the beat does not use */
    if ((sh->cx * sh->cx + sh->cz * sh->cz) < 225.0f) toon_framing_holds(c, sh->cx, sh->cz, &fb);
#ifdef TOON_SHOT_WANT
    want = sh->want;
#endif
    fprintf(stderr, "size shot %d want %.3f a %.3f b %.3f fov %.1f\n", shot, (double)want, (double)fa, (double)fb,
            (double)sh->fov);
}

#endif /* TOON_SIZE_H */
