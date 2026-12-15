/* toon_stage_sanitize - the shot-row sanitise block, split out of toon_stage.c when that file passed
   the 600-line size gate (house split pattern). Copies nothing: the caller owns the ToonShot copy;
   this snaps placeholder marks to the look point in place and reports whether the row was a
   placeholder. Verbatim body; only the address-of changed (shc -> shc->). */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/wu_sky.h"    /* FilmSky: the generated script header's shot record carries one */
#ifndef TOON_SCRIPT_FILE
#define TOON_SCRIPT_FILE "toon_script.h"
#endif
#include TOON_SCRIPT_FILE
#include "toon_stage_sanitize.h"

#define STAGE_PLACEHOLDER_R 15.0f

int toon_stage_sanitize(ToonShot *shc, int shot)
{
    /* SANITISE THE SHOT BEFORE ANYTHING USES IT. Several rows stage their cast at (40.00, 40.00) -- a placeholder, 56 m
       from a six-metre set. The camera block runs BEFORE the actor position is computed, so it derived the lens from that
       placeholder and put the eye 37 m out, where film_build_set drew nothing and every ground strip wrote zero pixels.
       Fixing it after the fact (clamping the eye, snapping pa) could not work: both read a value that had already been
       used. The row is copied once, placeholders are replaced with the shot's own look point, and every later consumer --
       camera, cast, shadow, debug -- sees the same corrected shot. */
    int placeholder = (sqrtf(shc->ax * shc->ax + shc->az * shc->az) > STAGE_PLACEHOLDER_R &&
                       sqrtf(shc->bx * shc->bx + shc->bz * shc->bz) > STAGE_PLACEHOLDER_R);
    /* BOTH MARKERS OUTSIDE THE SET is the (40,40) placeholder: no mark of the shot's own. The snap below puts the
       cast at the look point so the camera has a target; `placeholder` says the position is the renderer's, which
       is what lets the standing-room search move it and forbids it from touching an authored mark. */
    {
        float oa = sqrtf(shc->ax * shc->ax + shc->az * shc->az);
        float ob = sqrtf(shc->bx * shc->bx + shc->bz * shc->bz);
        if (oa > STAGE_PLACEHOLDER_R || ob > STAGE_PLACEHOLDER_R) {
            if (getenv("FILM_FRAMING_DEBUG"))
                printf("toon: shot %d stages its cast at (%.0f,%.0f)/(%.0f,%.0f); snapped to the look point\n",
                       shot, (double)shc->ax, (double)shc->az, (double)shc->bx, (double)shc->bz);
            if (oa > STAGE_PLACEHOLDER_R) { shc->ax = shc->look[0]; shc->az = shc->look[2]; }
            if (ob > STAGE_PLACEHOLDER_R) { shc->bx = shc->look[0]; shc->bz = shc->look[2]; }
            /* B'S OWN MARK STAYS A PLACEHOLDER WHEN IT WAS ONE. Snapping cx,cz to the look point (which is what this
               block used to do) turned a solo shot's "nobody declared" into an authored mark at the lead's feet: the
               draw test in toon_stage.c reads `pose_b > 0 || cx,cz in set`, so actor B -- the rust-shirted WUBU --
               was drawn INSIDE actor A on every solo beat of film2 (frames 322, 565, 760...: two torsos, one body).
               With cx,cz left at 40,40 the loop's placement leaves B out at the placeholder and the draw test skips
               him; the camera still gets its target from ax,az, snapped above. */
            (void)0;
        }
    }
    return placeholder;
}
