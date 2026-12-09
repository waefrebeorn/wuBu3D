/* toon_props.h -- shot-record prop staging (dog, monitor, keyboard), split out of toon_stage.c
   by the size gate. pre() runs before the actors draw (carry collider registration, keyboard
   ground raise), post() after (the draws themselves). Scratch between the two rides the ctx. */

#ifndef TOON_PROPS_H
#define TOON_PROPS_H

#include "toon_stage.h"
#ifndef TOON_SCRIPT_FILE
#define TOON_SCRIPT_FILE "toon_script.h"
#endif
#include TOON_SCRIPT_FILE   /* the per-film ToonShot (canonical or inline copy): same include the stage uses, guarded both ways */

void toon_stage_props_pre(ToonStageCtx *x, const ToonShot *sh, float t);
void toon_stage_props_post(ToonStageCtx *x, const ToonShot *sh, float t);
void toon_tet_prop(ToonStageCtx *x, const ToonShot *sh, float t);  /* F17 volumetric prop (WU_TET_TEST) */

#endif /* TOON_PROPS_H */
