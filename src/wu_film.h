/* wu_film — the shot record: what a shot contains, from where, and what it sounds like.

`wu_cut` answers "which frame is this"; nothing answered "what is in it". Every film so far was a hand-written loop in
a probe program — `for (i = 0; i < 48; ++i) { draw a box; }` — which means the edit existed only as C control flow and
could not be inspected, re-ordered, or driven by data. This module is the missing half: a `FilmShot` names a set, a
camera and a sound cue, a `WuFilm` holds an ordered list of them over its own `WuCut`, and `film_at()` turns a wall
clock into "(shot, frame, did the frame change)".

The separation is the point:
  * **wu_cut owns time** — durations, boundaries, on-twos quantisation. Unchanged, and still the only thing that knows
    how boundaries work.
  * **wu_film owns content** — which set, which camera, which cue. It calls into `wu_cut` for the schedule rather than
    reimplementing the half-open interval, because two modules that both know how a cut at 1.0 s is classified is
    exactly the double-coding this tree keeps trying to avoid.
  * **The renderer owns pixels.** Nothing here draws. `film_at()` is what a renderer calls in its frame loop.

Sound is part of the record, not an afterthought: each shot carries a cue id, and `film_cues_to_wav()` synthesises the
whole soundtrack from the same list that drives the picture — so the picture and the sound cannot drift apart when a
shot's duration changes, because there is only one set of durations.

Sets are an enum of scenes the renderer knows how to build, not a scene graph: a film is a list of shots, and a shot
names one of a handful of stages. When the stages need to be dynamic, that is a different module.
*/
#ifndef WU_WU_FILM_H
#define WU_WU_FILM_H

typedef struct WuFilm WuFilm;
/* The film owns a cut and this header does not include wu_cut.h: the record must stay small enough to read, and a
   reader that only wants "which shot, what set" should not pay for the timeline. Forward-declared for the accessor. */
typedef struct WuCut WuCut;

/* The stages a shot can be set in. Adding one is a line here and a case in the renderer, which is the cost of keeping
   the record small enough to read. */
enum {
    WU_SET_STAGE = 0,     /* a floor and a back wall, empty */
    WU_SET_SIGN,          /* a wall with a sign on it */
    WU_SET_BOXES,         /* a floor with two boxes */
    WU_SET_WOODS,         /* grass, trunks, canopy, a vine lattice — 19 of the 28 shots in the build target */
    WU_SET_WORKSHOP,      /* the same room with the floor covered in stacked boxes — the render farm */
    WU_SET_CITY,          /* MAIN STREET: road, sidewalk, glass towers, a sign, a stand, a car that keeps driving past */
    WU_SET_RAIL,          /* a railway at dusk: ballast, two rails, a signal in any of three lamp states, a signal box, a train */
    WU_SET_CLASSROOM,     /* a dressed classroom down -Z: chalkboard, rules poster, clock, desk rows facing the board */
    WU_SET_MUSHROOM,     /* blockout mushroom meadow: green ground, red caps, pipes, blocks */
    WU_SET_DESERT,       /* blockout desert temple: sand, pyramids, palms, cacti */
    WU_SET_ICE,          /* blockout ice cave: snow, blue pillars, pines */
    WU_SET_CASTLE,       /* blockout castle courtyard: stone, towers, flags */
    WU_SET_SWAMP,        /* blockout swamp: murk, trees, lily pads, reeds */
    WU_SET_FACTORY,      /* blockout factory floor: metal, chimneys, gears, conveyor */
    WU_SET_COUNT
};

/* Sound cues, synthesised on demand — no sample library. */
enum {
    WU_CUE_NONE = 0,
    WU_CUE_THUD,
    WU_CUE_WHOOSH,
    WU_CUE_TICK,
    WU_CUE_HALL          /* a rising swell, for a held shot */
};

/* The shot's own lighting. A set has one albedo, but two shots look at it from different angles and distances, so
   one exposure cannot serve both: brightening the floor until a shadow reads in the props shot blew out the
   establishing shot that sees the same floor at a grazing angle near the key. Exposure belongs to the shot.
   strength <= 0 means "use the renderer's default", so shots written before this field existed are unchanged. */
typedef struct {
    float strength;       /* the key's contribution on a white surface facing it; 0 = default */
    float dist;           /* the rig's working distance in metres; 0 = default */
    float key[3], fill[3], rim[3];
} FilmLight;

/* The shot's backdrop, as data. `docs/GAPS.md` item 16 built the sky body (`src/wu_sky.c`) but left it unwired: the
   film record could say where the camera is and what lights the set, and had no way to say what is BEHIND the set. So
   every shot was the set's clear colour, and a clear colour is a studio, not a place.

   This is the missing field, and it is deliberately a copy of Sky's own numbers rather than a `Sky`: wu_film is the
   record, and it must not drag the frame, the camera and the raster into every caller that only wants to read a shot.
   `sky_from_film()` (wu_sky.h) is the one conversion, so the record and the pass cannot disagree about a field.

   Zero is OFF — a FilmShot that was memset (every record written before this field existed) is byte-for-byte the film
   it was, which is why adding the field does not move a single baseline hash. Colours are sRGB levels 0..255, the
   space `shade_pixel` writes; angles are radians (the Lua binding takes degrees, because a script should not have to
   know pi). */
typedef struct {
    int   on;              /* 0 = the set's clear colour, exactly as before; 1 = evaluate the sky body */
    float strength;        /* 0..1: how much of the sky replaces the background. 0 is a byte no-op even when on */
    float zenith[3];       /* sRGB levels at y = +1 */
    float horizon[3];      /* sRGB levels at y = 0 */
    float ground[3];       /* sRGB levels at y = -1 (below-horizon haze, not a ground plane) */
    float gamma;           /* elevation exponent: k = |y|^gamma */
    float sun[3];          /* direction TOWARD the disc, world space; zero = no disc */
    float sun_radius;      /* angular radius, radians */
    float sun_soft;        /* width of the antialiased rim, radians */
    float sun_col[3];      /* sRGB levels at the disc centre */
    float glow;            /* peak level added at the disc centre by the halo */
    float glow_pow;        /* halo falloff exponent */
    /* THE SKY COLOURS THE LIGHT, not only the backdrop. Zero keeps every film that predates this field byte-identical;
       1 tints the set's ambient by the sky's horizon colour, so a document can warm a room or cool a street without a
       new set or a grade pass. A lamp that emits but lights nothing is the defect this tree keeps paying for. */
    int   amb_from_sky;
} FilmSky;

/* The shot's focus, as data — the other half of depth of field.

   `src/wu_dof.c` has had a pass since the PCF split: three fixed radii composited by circle of confusion, and a unit
   test that measures the focal plane keeping 100% of its stripe contrast while a card four metres in front loses 45%.
   None of it reached a film, because a shot had no way to say what the camera was focused on — every film this tree can
   render is sharp from the floor to the back wall, which is the one look both reference shorts never use. That is the
   same shape as the unconnected LUT and the EXR pasted into the wrong loop: a correct unit with no caller.

   So this is the missing field. Zero is OFF, and off is a byte no-op: with `on` at zero the pass is not called at all,
   which is why adding this field does not move a single baseline hash. The numbers are the pass's own (DofParams, in
   view-space metres and pixels), copied rather than included for the same reason FilmSky copies Sky — a record must not
   drag the raster into every reader. `film_light_dof()` (tools/film_light.h) is the one conversion, so the record and
   the pass cannot disagree about a field. */
typedef struct {
    int   on;             /* 0 = the shot is sharp, exactly as before; 1 = run the pass with these numbers */
    float focus_z;        /* depth of the focal plane, view-space metres forward; <= 0 is refused, not guessed */
    float band;           /* metres from focus to fully blurred: the f-stop knob; <= 0 is refused */
    float max_radius;     /* radius of the widest blur level, in pixels; < 1 is refused */
    int   levels;         /* 1..WU_DOF_LEVELS; clamped by the converter rather than trusted */
} FilmDof;

/* Is this record a whole focus pull? The record answers that about itself, because the renderer must not guess: a band
   of zero divides the CoC by its 1e-4 floor and blurs every pixel to the widest rung, and a focus of zero is not "the
   camera", it is a field nobody set. `static inline`, so the answer costs no symbol and cannot drift between the two
   places that ask (the film host's converter and the unit suite). */
static inline int film_dof_ready(const FilmDof *d)
{
    return d && d->on && d->focus_z > 0.0f && d->band > 0.0f && d->max_radius >= 1.0f;
}

/* WHERE THE CAST STANDS.

   `film_cut` drew its one character at a mark written into the renderer twice — the `cast_new` call and the
   derived-framing call — so a shot could not say where its subject was, and the two copies could only disagree by
   accident. That is the same shape as the exposure and the sky before they moved into the record.

   Zero is OFF: `at` is ignored, the film uses its own mark, and every record written before this field existed renders
   the same picture. The gate measures that no-op instead of assuming it.

   The mark is where the subject's FEET stand, world metres. Facing is deliberately not in this field: the body faces
   +z, every shot in the tree shoots from the front, and a mark plus the shot's authored camera axis is the whole
   placement. A camera placed behind the subject would need a yaw, and a yaw with no caller is the dormant-unit mistake
   this tree keeps finding — it gets its own field and its own gate the day a shot needs one. */
typedef struct {
    int   on;             /* 0 = the film's own mark, exactly as before; 1 = stand the subject at `at` */
    float at[3];          /* the mark: the subject's feet, world space, metres */
} FilmStage;

typedef struct {
    int   set;            /* WU_SET_* */
    float cam[3];         /* eye position */
    float look[3];        /* look-at point */
    float fov_deg;
    int   cue;            /* WU_CUE_* */
    float cue_gain;       /* 0..1 */
    FilmLight light;      /* this shot's exposure */
    FilmSky   sky;        /* this shot's backdrop; zero = the clear colour */
    FilmDof   dof;        /* this shot's focus; zero = sharp from the floor to the wall */
    FilmStage stage;      /* where the cast stands; zero = the film's own mark */

    /* THIS SHOT'S PLACE IN THE DYNAMIC ARC, in dB relative to the film's reference level. Zero = the old behaviour, so
       every record written before this field existed mixes exactly as it did. It exists because the measured Loudness
       Range of this film was 4.7 LU against the 15-20 LU that drama carries: the soundtrack never breathes, and that is
       an AUTHORING fact, not a metering one. A compressor cannot restore a quiet moment; only the document can say that
       this shot is the quiet one. */
    float mix_db;
} FilmShot;

/* Fill `out` with the rig for shot i: the shot's own strength/distance/colours, or the defaults when unset. Kept out of
   wu_film proper so the record stays data — wu_film does not include wu_light, and a caller that never lights anything
   does not link it. */
void  film_shot_light(const WuFilm *f, int i, float *strength, float *dist,
                      float key[3], float fill[3], float rim[3]);

/* TIMED EVENTS: a foot landing at 1.37 s is not a shot property and cannot be a shot cue. A film's soundtrack is
   rendered from one cue per SHOT, so a cue can say "this shot sounds like this" and never "a foot lands here". Events
   carry their own time, in seconds on the film's clock, and the renderer walks them beside the cues. Kept sorted on
   insert so the renderer sees one ordered pass and never has to sort at draw time.
   KINDS name a POOL, not a sound: the pool is what the manifest supplies, so an event never hardcodes a file. */
typedef struct {
    float t;              /* seconds on the film's clock */
    int   kind;           /* WU_EV_* */
    float gain;           /* 0..1, relative to the pool's own level */
    float x, y, z;        /* WHERE it happened, metres, listener at the origin facing -Z. Zero means the listener's own
                             feet, which is what every event was before this field existed. */
} WuEvent;

#define WU_EVENT_CAP 256
#define WU_EV_STEP_PAVEMENT 0
#define WU_EV_STEP_GRASS    1
#define WU_EV_CLOTH         2
#define WU_EV_DOOR_BUS      3
#define WU_EV_KIND_COUNT    4

/* Append one event; returns its index, or -1 when full or the time is negative. */
int  film_event_add(WuFilm *f, float t, int kind, float gain);
int  film_event_count(const WuFilm *f);
/* Read event i (0-based, in time order). Returns 1 on success. */
int  film_event_get(const WuFilm *f, int i, float *t, int *kind, float *gain);
int  film_event_set_pos(WuFilm *f, int i, float x, float y, float z);
int  film_event_get_pos(const WuFilm *f, int i, float *x, float *y, float *z);

typedef struct {
    int   shot;           /* live shot index, or -1 outside the film */
    int   frame;          /* quantised frame within the shot */
    int   changed;        /* 1 when this frame is a new update (on-twos/threes: often 0) */
    float local;          /* seconds into the live shot */
} FilmFrame;

/* A caption is a cue, not a shot property.

   The reference shorts time captions to the NARRATION, so a sentence routinely runs across a cut ("ONE PERSON AT" over
   shot 4, "LOOKING" over shot 5). Hanging a string off FilmShot cannot express that, so the caption lives on the film's
   own timeline and is asked for by wall-clock time, exactly like the picture. */
typedef struct {
    float t0, t1;         /* wall-clock window, seconds */
} FilmCaptionSpan;

WuFilm *film_new(int cap, float fps);
void    film_free(WuFilm *f);

/* Append a shot of dur_s seconds. Returns its index, or -1 when full or when dur_s <= 0. */
int     film_add(WuFilm *f, float dur_s, int hold, const FilmShot *shot);
/* Shots refused because the record was full. Non-zero means the film is shorter than the script that built it — which
   used to be invisible, since film_add returned -1 and nearly every caller ignored it. */
int     film_refused_shots(void);
int     film_count(const WuFilm *f);
float   film_duration(const WuFilm *f);
int     film_fps(const WuFilm *f);
/* Duration of shot i in seconds (0 when out of range) — what a renderer needs to normalise motion within a shot. */
float   film_duration_of(const WuFilm *f, int i);
/* Start of shot i on the FILM's clock, in seconds: the sum of every shot before it. An event time is a film time. */
float   film_start_of(const WuFilm *f, int i);
/* The hold of shot i, 1 when out of range. */
int     film_hold_of(const WuFilm *f, int i);

/* Read back a shot: 1 on success, 0 when i is out of range. */
int     film_shot(const WuFilm *f, int i, FilmShot *out);
/* The schedule itself, read-only. A gate that wants the frames of every shot asks the cut, not the film's length:
   cut_plan() is the only arithmetic that agrees with film_at() about where a shot starts. */
const WuCut *film_cut(const WuFilm *f);

/* Add a caption cue covering [t0, t0+dur). Text is copied; returns the cue index, or -1 when full/invalid.
   Overlapping cues are allowed and draw together — the reference films show two words of one phrase at a cut. */
int     film_caption(WuFilm *f, const char *text, float t0, float dur);
/* The cue live at t (NULL when none), and its opacity: 1.0 inside, ramping over the last 80 ms so a word does not
   vanish mid-eye-fix. Text is never owned by the caller. */
const char *film_caption_at(const WuFilm *f, float t, float *alpha);
int     film_caption_count(const WuFilm *f);

/* The schedule. t == a shot's start belongs to that shot; t == the total belongs to nothing (shot -1). */
FilmFrame film_at(const WuFilm *f, float t);

/* Duration of the cue at shot i (seconds), and how many seconds until the next cue fires after t (0 when one fires
   at t). A scheduler uses the second to sleep instead of polling every frame. */
float   film_cue_duration(const WuFilm *f, int i);

/* Synthesise the soundtrack from the record: every shot's cue, placed at the shot's own start time, through a short
   room and a limiter, written as a 48 kHz stereo WAV. Returns 1 on success. */
int     film_cues_to_wav(const WuFilm *f, float sr, const char *path);

/* How many cues had to be cut short because they outlived the buffer — i.e. the last shot's cue rings past the end
   of the film. They are faded over the last 30 ms rather than chopped, but a truncation is still information: a
   1.2 s whoosh on a 0.4 s final shot is a cue the edit never had room for. */
int     film_cue_truncations(void);

#endif /* WU_WU_FILM_H */
