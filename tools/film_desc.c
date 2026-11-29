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
#include "ref_profile.h"

#include <stdio.h>

#include <string.h>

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
    s.fov_deg = 58.0f;

    /* 1. the room, close enough that the far wall and the floor read as a space, not a swatch of paint */
    s.set = WU_SET_STAGE;  s.cam[0] = 0.0f;  s.cam[1] = 1.0f; s.cam[2] = 3.6f;
    s.look[0] = 0.0f; s.look[1] = 0.85f; s.look[2] = -2.0f;
    s.cue = WU_CUE_HALL; s.cue_gain = 0.55f;
    s.light.strength = 0.34f; s.light.dist = 14.0f;
    film_add(fl, 1.6f, 1, &s);

    /* 2. the sign, centred: in portrait the sign is the subject, and a subject at the edge of a narrow slice is a crop */
    s.set = WU_SET_SIGN;   s.cam[0] = -0.5f; s.cam[1] = 1.05f; s.cam[2] = 2.2f;
    s.look[0] = -0.35f; s.look[1] = 1.0f; s.look[2] = -3.0f;
    s.light.strength = 0.34f; s.light.dist = 14.0f;
    s.cue = WU_CUE_THUD; s.cue_gain = 0.85f;
    film_add(fl, 1.2f, 2, &s);

    /* 3. the props, from low: looking slightly up at boxes on the floor keeps the floor from eating the bottom half */
    /* first attempt put the box hard against the right edge of the slice: the camera aimed at x=0 while the props sit
       off-axis in this set. Aim at where the boxes actually are. */
    s.set = WU_SET_BOXES;  s.cam[0] = 0.15f; s.cam[1] = 0.85f; s.cam[2] = 2.4f;
    s.look[0] = 0.35f; s.look[1] = 0.60f; s.look[2] = -2.2f;
    s.light.strength = 0.75f; s.light.dist = 9.0f;
    s.cue = WU_CUE_WHOOSH; s.cue_gain = 0.7f;
    film_add(fl, 1.2f, 1, &s);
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
        s.fov_deg = 58.0f;
        s.set = sets[i % 3];
        if (s.set == WU_SET_SIGN) {
            s.cam[0] = -0.5f; s.cam[1] = 1.05f; s.cam[2] = 2.2f;
            s.look[0] = -0.35f; s.look[1] = 1.0f; s.look[2] = -3.0f;
            s.light.strength = 0.34f; s.light.dist = 14.0f;
        } else if (s.set == WU_SET_BOXES) {
            s.cam[0] = 0.15f; s.cam[1] = 0.85f; s.cam[2] = 2.4f;
            s.look[0] = 0.35f; s.look[1] = 0.60f; s.look[2] = -2.2f;
            s.light.strength = 0.75f; s.light.dist = 9.0f;
        } else {
            s.cam[0] = 0.0f; s.cam[1] = 1.0f; s.cam[2] = (h > w) ? 3.6f : 6.2f;
            s.look[0] = 0.0f; s.look[1] = 0.85f; s.look[2] = -2.0f;
            s.light.strength = 0.34f; s.light.dist = 14.0f;
        }
        s.cue = WU_CUE_HALL; s.cue_gain = 0.55f;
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
    s.fov_deg = 58.0f;

    s.set = WU_SET_STAGE;  s.cam[0] = 0.0f;  s.cam[1] = 0.9f; s.cam[2] = 6.2f;
    s.look[0] = 0.0f; s.look[1] = 0.7f; s.look[2] = -2.0f;
    s.cue = WU_CUE_HALL; s.cue_gain = 0.55f;
    s.light.strength = 0.34f; s.light.dist = 14.0f;      /* the wide shot: dimmer, the room reads as a room */
    /* the C description is skipped when a script supplied the film */
    film_add(fl, 1.6f, 1, &s);                       /* a wide establishing shot */

    s.set = WU_SET_SIGN;   s.cam[0] = -1.2f; s.cam[1] = 1.1f; s.cam[2] = 3.4f;
    s.look[0] = -0.4f; s.look[1] = 1.0f; s.look[2] = -3.0f;
    /* stated, not inherited: `s` is reused between shots, so leaving this out meant shot 2 silently carried shot 1's
       exposure. The Lua record memsets each shot, so the two descriptions disagreed on the field that matters most. */
    s.light.strength = 0.34f; s.light.dist = 14.0f;
    s.cue = WU_CUE_THUD; s.cue_gain = 0.85f;
    film_add(fl, 1.2f, 2, &s);                       /* on twos, closer, on the sign */

    s.set = WU_SET_BOXES;  s.cam[0] = 0.9f;  s.cam[1] = 1.5f; s.cam[2] = 4.2f;
    s.look[0] = 0.0f; s.look[1] = 0.55f; s.look[2] = -2.0f;
    /* the props shot needs its own exposure: 0.75 lifts the floor until the contact shadows read, without touching
       the establishing shot, which is the whole reason exposure moved into the record */
    s.light.strength = 0.75f; s.light.dist = 9.0f;
    s.cue = WU_CUE_WHOOSH; s.cue_gain = 0.7f;
    film_add(fl, 1.2f, 1, &s);                       /* and out on the props */
}
