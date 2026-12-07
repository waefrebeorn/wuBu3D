/* toon_hud.h - the screen-space overlays toon.c draws after the tonemap.

The nametag, the system panel and the glitch tear share one scratch buffer and one blitter, and they share
nothing with the staging in toon.c: no Actor, no shot list, no camera. They were 90 of the 602 lines that put
toon.c over the 600-line gate (item 24), and they are the only part of that host drawn in pixels rather than in
the world.
*/
#ifndef TOON_HUD_H
#define TOON_HUD_H

#include "../src/wu_frame.h"

/* A nametag pinned over a character: dark plate, white type, one accent rule. */
void toon_hud_tag(Frame *f, const char *s, int cx, int cy, int accent);

/* The system panel: three lines of type on a near-black plate. hot turns it red. */
void toon_hud_panel(Frame *f, const char *line1, const char *line2, const char *line3, int hot);
void toon_hud_loccard(Frame *f, const char *line1, const char *line2, float fade);
void toon_hud_bumper(Frame *f, const char *title, float fade);

/* The glitch: bands of rows shifted sideways plus a channel split, deterministic in seed. */
void toon_hud_glitch(Frame *f, unsigned seed);

/* --- the score badge ---------------------------------------------------------------------------------
   Reference 8 is a running counter: a white "IQ: <brain>" plate held at the top of frame for the whole clip with the
   number under it changing sign across cuts -- red when negative, green when positive, gold when it is a joke number.
   The badge is the whole joke of that clip and nothing in this renderer could draw one. `score` is signed; the colour
   follows the sign, and the sign is always printed so a "+" is not mistaken for a typo. */
void toon_hud_score(Frame *f, const char *label, int score);
/* countdown/FINISH bar plate (GAPS B): elapsed mm:ss over a progress bar, film-time driven */
void toon_hud_bar(Frame *f, float t, float t0, float span);

#endif
