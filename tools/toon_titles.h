/* toon_titles.h - the title devices toon.c draws after the tonemap: the caption line, the nametag plates and
   the diagnostic panel.

   These are not scenery and not graphics: they are strings placed relative to the finished picture. The caption is
   the live one (bare white type with a thin dark outline, 0.755 down the frame, because the references carry no
   plate); the tag plates and the panel are OFF in the films - the references have no floating labels - but the code
   that positioned them stayed in the staging loop, projecting three head anchors into an empty block per frame.

   Item 25 moved the block out of toon.c: 621 lines against a 600-line gate, 43 of them this. The device reads no
   shot list, no actor and no film - it takes the anchors and the strings - which is why it is a translation unit
   and not another hundred lines of staging. */
#ifndef TOON_TITLES_H
#define TOON_TITLES_H

#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"

typedef struct {
    Cam        *cam;      /* the frame's camera: the tag anchors are projected through it */
    V3          a, b, c;  /* world anchors: actor A's head, actor B's head, a free tag point */
    const char *tag_a;    /* NULL or "" when the shot carries no tag */
    const char *tag_b;
    const char *tag_c;
    const char *panel;    /* "A|B|C" - one field in the generated header instead of a struct of strings */
    const char *cap;      /* the caption line for this frame, from the film's cue list, or NULL */
    float       cap_a;    /* 0..1 progress through that caption's own span, for one-word-at-a-time setting */
    /* WHERE THE BODY IS, in frame heights. A caption set at a fixed 0.60 sits on the character's legs in a wide and on
       his chest in a medium; on streetlight it covered his feet and hid the contact shadow -- the one thing the last
       pass added. The caller projects the figure and the device steps out of the way. */
    float       subj_top; /* head, 0 at the top of frame */
    float       subj_bot; /* feet */
    int         has_subj;
    /* CARD, NOT WORD. The user's own reference short (720x1280, 60 s, 36 shots: the yellow raincoat) sets 3-5 word
       PHRASES -- "keep your body dry", "you hit a puddle", "with a moving walkway," -- white with a black outline, no
       plate, lower third. The one-word lane this file measured first is a different sub-genre. Card is the default now;
       WU_CAP_WORD=1 asks for the one-word lane back. */
    int         card_mode;
    /* 0 = the setter's own default (0.072 tall, 0.84 wide). A probe that measures the ink needs to move them without
       touching the film's source, and a renderer that resizes a card must say what limit it used. */
    /* A FACE IS NOT A BODY. The band at 0.545 is right over a figure because the references keep their
       captions across the chest, but on a head close-up 0.545 IS the mouth -- the one shot built to show a
       mouth speaking had the word printed over the lips. Head shots push the line to the lower safe area. */
    int         head_shot;
    float       cap_max_h;
    float       cap_max_w;
    /* LOCATION/NAME CARD (lower third): "NAME|SUBTITLE" plate at the bottom, shot-local timing.
       Broadcast convention: inside the 5% title-safe, ~3 s hold (read twice), fast in, faster out. */
    const char *loc;
    float       loc_t0, loc_dur, local;
    /* LOGO BUMPER: static circular vignette + centred title — the recap's era-join device.
       An iris boundary travels; this holds still (vignette), measured on the corpus. */
    const char *bump;
    float       bump_t0, bump_dur;
} ToonTitles;

/* Draw whatever devices this build has switched on. Returns the number painted (0 on a shot with no caption and
   no plates), so a caller can tell "nothing to draw" from "drew something". */
int toon_titles_draw(Frame *f, const ToonTitles *q);

#endif /* TOON_TITLES_H */
