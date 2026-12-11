/* film_desc — the film this repository ships, as data.

   Three shots: a wide establishing shot at 1.6 s, the sign closer on twos at 1.2 s, and out on the props at 1.2 s. They
   were written inline in `film_cut.c`'s main between the argument parse and the render loop, which made the film's
   *content* indistinguishable from the renderer's plumbing — and the plumbing is what you read when the picture is wrong.

   Every field is stated, not inherited: `s` is reused between shots, and leaving `light.strength` out of shot 2 meant it
   silently carried shot 1's exposure while the Lua record, which memsets each shot, did not. The two descriptions
   disagreed on the field that matters most, and only stating it made them agree.

   The old guard sat in the middle of this list (`if (!fl || film_count(fl) == 0) {`, after shot 1's fields were already
   assigned), so extracting the block verbatim produced a function with one unmatched brace. It is an early return here,
   which is what it always meant.

   Adding a shot here changes the picture and therefore every baseline hash; that is the point of it being data.
*/
#include "film_desc.h"
#include "../src/wu_sky.h"   /* sky_film_default: the record's backdrop starts from the same dusk the Lua does */
#include "ref_profile.h"

#include <stdio.h>

#include <string.h>

/* Shared rig values across the stated shots (values unchanged): the lamp strength/dist
   both descriptions state for the stage/sign setups, and the shipped film's lens. Shot
   cameras/looks stay stated per shot by design (see the header doctrine). */
#define DESC_LAMP_STRENGTH  0.34f
#define DESC_LAMP_DIST      14.0f
#define DESC_FOV_DEG        58.0f
#define DESC_CUE_HALL_GAIN   0.55f /* per-cue gains, shared by both shot lists */
#define DESC_CUE_THUD_GAIN   0.85f
#define DESC_CUE_WHOOSH_GAIN 0.7f
#define DESC_PROPS_STRENGTH  0.75f /* props-shot light: lifts the floor until contact shadows read */
#define DESC_PROPS_DIST      9.0f
#define DESC_DUR_ESTABLISH   1.6f  /* establishing-shot duration, both lists */
#define DESC_DUR_CU          1.2f  /* close-shot duration, both lists */

void film_desc_words(WuFilm *fl)
{
    if (!fl) return;
    static const char *words[] = {
        "THE", "ROOM", "IS", "LIT", "BY", "ONE", "LAMP",
        "AND", "NOBODY", "IS", "IN", "IT",
        "YET",
    };
    const int n = (int)(sizeof words / sizeof words[0]);
    /* 0.42 s per word, starting at 0.10 s: the first three words land inside shot 1, the fourth crosses the 1.6 s cut,
       which is exactly the case a per-shot caption field cannot express. */
    for (int i = 0; i < n; ++i)
        film_caption(fl, words[i], 0.10f + 0.42f * (float)i, 0.40f);
}

/* Portrait. `cam_make` keeps the VERTICAL field and narrows the horizontal as h/w grows, so a 9:16 canvas sees roughly a
   35-degree slice of what the 4:3 camera saw. The landscape shot list puts the sign off to one side of that slice and the
   establishing shot looks at an empty wall — which is exactly the frame this produced the first time it was rendered.

   This branch composes for the slice: closer cameras, aimed at the thing the shot is about, with the camera low enough
   that the subject sits in the middle third rather than at the bottom edge. It is a different shot list, not the same one
   with a different lens, and that is the whole point of the aspect comment. */
static void describe_portrait(WuFilm *fl)
{
    FilmShot s;
    memset(&s, 0, sizeof s);
    s.fov_deg = DESC_FOV_DEG;
    /* The room's backdrop, stated per shot. `s` is reused between shots (the exposure bug above came from relying on
       that), and the sky is the newest field that could inherit silently — so it is set here, once, from the named
       dusk, with the opt-in made explicit. A shot that wanted a different sky states it after this line; nothing is
       copied from the shot before it. */
    sky_film_default(&s.sky);
    s.sky.on = 1;

    /* 1. the room, close enough that the far wall and the floor read as a space, not a swatch of paint */
    s.set = WU_SET_STAGE;  s.cam[0] = 0.0f;  s.cam[1] = 1.0f; s.cam[2] = 3.6f;
    s.look[0] = 0.0f; s.look[1] = 0.85f; s.look[2] = -2.0f;
    s.cue = WU_CUE_HALL; s.cue_gain = DESC_CUE_HALL_GAIN;
    s.light.strength = DESC_LAMP_STRENGTH; s.light.dist = DESC_LAMP_DIST;
    if (film_add(fl, DESC_DUR_ESTABLISH, 1, &s) < 0) printf("film_desc: shot REJECTED (record full/OOM)\n");

    /* 2. the sign, centred: in portrait the sign is the subject, and a subject at the edge of a narrow slice is a crop */
    s.set = WU_SET_SIGN;   s.cam[0] = -0.5f; s.cam[1] = 1.05f; s.cam[2] = 2.2f;
    s.look[0] = -0.35f; s.look[1] = 1.0f; s.look[2] = -3.0f;
    s.light.strength = DESC_LAMP_STRENGTH; s.light.dist = DESC_LAMP_DIST;
    s.cue = WU_CUE_THUD; s.cue_gain = DESC_CUE_THUD_GAIN;
    if (film_add(fl, DESC_DUR_CU, 2, &s) < 0) printf("film_desc: shot REJECTED (record full/OOM)\n");

    /* 3. the props, from low: looking slightly up at boxes on the floor keeps the floor from eating the bottom half */
    /* first attempt put the box hard against the right edge of the slice: the camera aimed at x=0 while the props sit
       off-axis in this set. Aim at where the boxes actually are. */
    s.set = WU_SET_BOXES;  s.cam[0] = 0.15f; s.cam[1] = 0.85f; s.cam[2] = 2.4f;
    s.look[0] = 0.35f; s.look[1] = 0.60f; s.look[2] = -2.2f;
    s.light.strength = DESC_PROPS_STRENGTH; s.light.dist = DESC_PROPS_DIST;
    s.cue = WU_CUE_WHOOSH; s.cue_gain = DESC_CUE_WHOOSH_GAIN;
    if (film_add(fl, DESC_DUR_CU, 1, &s) < 0) printf("film_desc: shot REJECTED (record full/OOM)\n");
}

int film_ref_shot_at(float t)
{
    for (int i = 0; i < REF_SHOT_COUNT; ++i)
        if (t >= REF_SHOTS[i].t0 && t < REF_SHOTS[i].t1) return i;
    return -1;
}

void film_desc_ref(WuFilm *fl, int w, int h)
{
    if (!fl || film_count(fl) != 0) return;
    static const int sets[3] = { WU_SET_STAGE, WU_SET_SIGN, WU_SET_BOXES };   /* the ref rotation stays three sets */
    for (int i = 0; i < REF_SHOT_COUNT; ++i) {
        FilmShot s;
        memset(&s, 0, sizeof s);
        s.fov_deg = DESC_FOV_DEG;
        s.set = sets[i % 3];
        if (s.set == WU_SET_SIGN) {
            s.cam[0] = -0.5f; s.cam[1] = 1.05f; s.cam[2] = 2.2f;
            s.look[0] = -0.35f; s.look[1] = 1.0f; s.look[2] = -3.0f;
            s.light.strength = DESC_LAMP_STRENGTH; s.light.dist = DESC_LAMP_DIST;
        } else if (s.set == WU_SET_BOXES) {
            s.cam[0] = 0.15f; s.cam[1] = 0.85f; s.cam[2] = 2.4f;
            s.look[0] = 0.35f; s.look[1] = 0.60f; s.look[2] = -2.2f;
            s.light.strength = DESC_PROPS_STRENGTH; s.light.dist = DESC_PROPS_DIST;
        } else {
            s.cam[0] = 0.0f; s.cam[1] = 1.0f; s.cam[2] = (h > w) ? 3.6f : 6.2f;
            s.look[0] = 0.0f; s.look[1] = 0.85f; s.look[2] = -2.0f;
            s.light.strength = DESC_LAMP_STRENGTH; s.light.dist = DESC_LAMP_DIST;
        }
        s.cue = WU_CUE_HALL; s.cue_gain = DESC_CUE_HALL_GAIN;
        float dur = REF_SHOTS[i].t1 - REF_SHOTS[i].t0;
        if (dur <= 0.0f) dur = 1.0f;
        /* A rejected shot must be visible. Twenty of twenty-eight were dropped once because the record's capacity was
           smaller than the list and nobody read the return value. */
        if (film_add(fl, dur, 1, &s) < 0) printf("film_desc: shot %d of %d REJECTED (record full)\n", i, REF_SHOT_COUNT);
    }
}

void film_describe_c(WuFilm *fl, int w, int h)
{
    if (!fl || film_count(fl) != 0) return;    /* a script supplied the edit; the C list is the fallback */
    if (h > w) { describe_portrait(fl); return; }

    FilmShot s;
    memset(&s, 0, sizeof s);
    s.fov_deg = DESC_FOV_DEG;
    /* The room's backdrop, stated per shot. `s` is reused between shots (the exposure bug above came from relying on
       that), and the sky is the newest field that could inherit silently — so it is set here, once, from the named
       dusk, with the opt-in made explicit. A shot that wanted a different sky states it after this line; nothing is
       copied from the shot before it. */
    sky_film_default(&s.sky);
    s.sky.on = 1;

    s.set = WU_SET_STAGE;  s.cam[0] = 0.0f;  s.cam[1] = 0.9f; s.cam[2] = 6.2f;
    s.look[0] = 0.0f; s.look[1] = 0.7f; s.look[2] = -2.0f;
    s.cue = WU_CUE_HALL; s.cue_gain = DESC_CUE_HALL_GAIN;
    s.light.strength = DESC_LAMP_STRENGTH; s.light.dist = DESC_LAMP_DIST;      /* the wide shot: dimmer, the room reads as a room */
    /* the C description is skipped when a script supplied the film */
    if (film_add(fl, DESC_DUR_ESTABLISH, 1, &s) < 0) printf("film_desc: shot REJECTED (record full/OOM)\n"); /* a wide establishing shot */

    s.set = WU_SET_SIGN;   s.cam[0] = -1.2f; s.cam[1] = 1.1f; s.cam[2] = 3.4f;
    s.look[0] = -0.4f; s.look[1] = 1.0f; s.look[2] = -3.0f;
    /* stated, not inherited: `s` is reused between shots, so leaving this out meant shot 2 silently carried shot 1's
       exposure. The Lua record memsets each shot, so the two descriptions disagreed on the field that matters most. */
    s.light.strength = DESC_LAMP_STRENGTH; s.light.dist = DESC_LAMP_DIST;
    s.cue = WU_CUE_THUD; s.cue_gain = DESC_CUE_THUD_GAIN;
    if (film_add(fl, DESC_DUR_CU, 2, &s) < 0) printf("film_desc: shot REJECTED (record full/OOM)\n"); /* on twos, closer, on the sign */

    s.set = WU_SET_BOXES;  s.cam[0] = 0.9f;  s.cam[1] = 1.5f; s.cam[2] = 4.2f;
    s.look[0] = 0.0f; s.look[1] = 0.55f; s.look[2] = -2.0f;
    /* the props shot needs its own exposure: 0.75 lifts the floor until the contact shadows read, without touching
       the establishing shot, which is the whole reason exposure moved into the record */
    s.light.strength = DESC_PROPS_STRENGTH; s.light.dist = DESC_PROPS_DIST;
    s.cue = WU_CUE_WHOOSH; s.cue_gain = DESC_CUE_WHOOSH_GAIN;
    if (film_add(fl, DESC_DUR_CU, 1, &s) < 0) printf("film_desc: shot REJECTED (record full/OOM)\n"); /* and out on the props */

    /* 4. OUT ON THE WORLD, under a sky. The three room shots never show a background pixel: the stage wall fills the
       frame from top to bottom, so a backdrop in the record has nothing to paint on. The first attempt at this item
       wired the sky to all three and the render printed no count at all — sky_apply found 0 of 110,592 pixels at the
       far plane. The gap list's own lesson ("a sun that is never in shot is not a backdrop") applies to the whole
       pass: a sky the film never shows is not wired either. The film therefore ends outside, where the canopy leaves
       open sky, and the shot is the proof the field reached the picture. */
    s.set = WU_SET_WOODS;  s.cam[0] = 0.0f;  s.cam[1] = 1.55f; s.cam[2] = 6.0f;
    /* The dusk sky's default disc sits 14 degrees up and 9.5 degrees right, which in THIS shot lands inside the
       canopy: the first render of the closing wide printed "disc 0 px" with 34,884 sky pixels. Raised to 25 degrees and
       19 degrees right it clears the leaves on the right third — the same lesson as item 16's default, one layer of
       geometry further in. */
    s.sky.sun[0] = 0.30f; s.sky.sun[1] = 0.42f; s.sky.sun[2] = -0.85f;
    s.look[0] = 0.0f; s.look[1] = 1.40f; s.look[2] = -8.0f;
    s.light.strength = DESC_LAMP_STRENGTH; s.light.dist = DESC_LAMP_DIST;
    s.cue = WU_CUE_HALL; s.cue_gain = DESC_CUE_HALL_GAIN;
    if (film_add(fl, 2.4f, 1, &s) < 0) printf("film_desc: shot REJECTED (record full/OOM)\n"); /* the closing wide */
}
