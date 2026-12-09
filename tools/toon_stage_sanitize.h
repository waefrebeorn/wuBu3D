/* toon_stage_sanitize.h - see toon_stage_sanitize.c. Included AFTER the per-film script header
   (which defines ToonShot) by both the definition and its one caller. */
#ifndef TOON_STAGE_SANITIZE_H
#define TOON_STAGE_SANITIZE_H

/* Snap placeholder marks ((40,40)-style rows) to the shot's look point, in place.
   Returns 1 if the row was a placeholder (both marks outside the set). */
int toon_stage_sanitize(ToonShot *shc, int shot);

#endif
