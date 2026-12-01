/* toon_ink — the film's line work: a device-pixel silhouette hull and an interior edge pass.
   Split out of tools/toon.c when that file went 19 lines past the 600-line limit; the settings have four renders of
   evidence behind them, which is too much commentary for a render loop. */
#ifndef TOON_INK_H
#define TOON_INK_H

#include "../src/wu_frame.h"
#include "../src/wu_camera.h"

/* Width of the silhouette outline in DEVICE pixels (WU_INK, default 1.6, 0 turns it off). */
float toon_ink_width(void);

/* Interior edges on the shaded frame (WU_INKEDGE, default 0.5, 0 turns it off). Call after shade_pass, before grading. */
void  toon_ink_interior(Frame *f);

#endif /* TOON_INK_H */
