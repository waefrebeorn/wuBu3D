/* toon_dial — the two environment-backed dials the toon host reads.

   They are `static inline` for the same reason wu_num.h's helpers are: both translation units that need them
   (the host's loop and the actor's poses) get the same definition with no exported symbol and no chance of the
   two copies drifting. A dial is a pure function of the environment, so there is nothing to own. */
#ifndef TOON_DIAL_H
#define TOON_DIAL_H

#include <stdlib.h>

/* Reframing a shot that hides its subject is ON by default. A fix that only runs when someone remembers an environment
   variable is not a fix: the 0.01 shot shipped every time nobody set it. WU_NO_AUTOFIX is the escape hatch for gates
   that need the authored camera exactly (the street gate compares byte-for-byte against an unsplit build, and a
   reframe that depends on a depth measurement is not byte-stable across build layouts). */
static inline int toon_autofix_on(void)
{
    return getenv("WU_NO_AUTOFIX") == NULL;
}

/* One dial for everything that moves inside a shot: the lens travel, the handheld sway and the body's idle.
   5.0, and the number it buys is the point: 2.86 mean absolute frame difference inside a shot, against a form floor of
   2.67 and a median of 6.80. Five is where the picture starts moving like a film instead of a still with a camera on it;
   ten would reach the median and look like an earthquake, because what moves in the references is the PERFORMANCE --
   hands, weight shifts, cloth -- not the lens. The remaining gap to 6.8 is animation work, and buying it with camera
   travel would be gaming my own instrument. */
static inline float toon_motion_dial(void)
{
    const char *e = getenv("WU_MOTION");
    return (e && *e) ? (float)atof(e) : 5.0f;
}

#endif /* TOON_DIAL_H */
