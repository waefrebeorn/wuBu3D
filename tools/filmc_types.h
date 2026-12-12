/* filmc_types.h -- the document model: one film, its beats, its shots, its planned cameras.

   Hoisted out of filmc.c so the emitter can be its own translation unit: a 1700-line tool compiles as one blob and
   nobody can see the seam between reading a document, checking it, and writing the header that caches it. */

#ifndef FILMC_TYPES_H
#define FILMC_TYPES_H

#include <stddef.h>
#include "../src/wu_film.h"   /* FilmSky: the document carries a backdrop */

#define CAP_CHARS 24

/* shared between the reader and the emitter: the caption chunking and the wav envelope are used on both sides of the
   seam, so they are the tool's own functions rather than either module's. */
void uppercase_into(char *dst, size_t cap, const char *src);
float *envelope_from_wav(const char *path, int env_n, int *got);

typedef struct { double t0, t1; char w[64]; } Word;

typedef struct {
    double dur;
    int has_dur;             /* the shot stated its own length; the document's number wins over the timing model */
    double size;             /* subject height as a fraction of frame height: the size class */
    double ang;              /* azimuth of the eye around the mark, degrees */
    int set;
    float mark[2];           /* where the actor stands at the cut */
    float to[2];             /* where he is walking to; equal to mark = a standing shot */
    int has_to;
    int pose;                /* 0 stand, 1 point, 2 shrug, 3 walk, 5/6 look -- the actor's pose index */
    int talker;              /* who speaks: 0 narration, 1 actor A, 2 actor B (mouth envelope + viseme) */
    int halo_on;             /* gold halo over the lead (toon_props) */
    const char *bump;        /* end-card bumper title ("bump": "..."), NULL = none */
    float bump_t0, bump_dur; /* shot-local start / hold seconds (0 = renderer defaults) */
    int cloth_on;            /* cloth banner beside the lead (toon_props) */
    int tet_on;              /* 1 = F17 volumetric body prop beside the lead (toon_tet.c) */
    int footprint_on;        /* persistent footprint trail (toon_props) */
    float look[3];           /* explicit look point, used by inserts; ignored otherwise */
    int has_look;
    /* PAN, in metres of subject displacement at the look distance. THE ONLY LEVER THAT MOVES A SUBJECT IN FRAME once the
       camera is built from the look point: cam_at derives the eye FROM the aim, so moving look.x moves both and the
       subject holds its screen position exactly - three attempts were wasted on that. A pan rotates the eye about the look
       point instead, which is a pan in the film sense: the rig's position is unchanged and the view turns. Positive moves
       the frame right, i.e. the subject left. */
    float pan;
    int crowd;      /* ranks of background figures, drawn from the camera basis */
    float b2[2];    /* the second person's mark, from {"b": {...}} */
    int   post;     /* the WOODS lamp post: 0 = none, 1..3 = head brightness */
    float key[3], fill[3], rim[3];   /* this shot's light colours; zero = the renderer's default */
    float b_yaw;    /* B's body yaw in degrees from the lens, like A's */
    float b_yaw1;   /* B's END yaw (degrees from lens) for an in-shot turn; 0 = no turn */
    float b_to[2];  /* B's END mark ({"b": {"to": [x,z]}}): B walks in-shot, as A does to his "to" */
    int has_b_to;
    int   b_pose;   /* B's held pose: 1 arms crossed, 2 hands in pockets, 3 turned away, 4 phone */
    int   has_b;    /* the shot declared a second person */
    int has_mark;
    float insert_h;          /* the object's real height in metres: the class distance is computed from it, not from a 2 m actor */
    float eye_y;             /* camera height: for an insert 0 = the object + 0.35; for a character shot an
                                override of the height derived from the lens distance (1.02 + 0.10 d, capped 1.55) */
    int has_eye_y;
    char insert[16];
    char cue[32];            /* the word this shot must start on, from the picture's own script */
    char why[96];            /* why the cut happens here -- the column the reference skill has and mine did not */
    int night;               /* 1 = the set is lit for night: no sky, lamps on, the story's own hour */
    int lamp, train_x10, train_two;
    int rain;                /* weather: -1 inherit the document, 0 off, 1 on */
    int score;               /* running counter badge for this shot, 0 = none */
    int chalk;               /* WOODS: 1 = this shot shows the mark on the near trunk */
    float yaw_deg;           /* A's body yaw in degrees: 0 faces the lens, +-90 is a profile */
    float yaw1_deg;          /* A's body yaw at the END of the shot, degrees. 0 = hold the start yaw */
    int pose_b;              /* the second person's held pose; 0 = nobody else in the shot */
    float byaw_deg;          /* B's body yaw, absolute like A's, in radians by the time it is emitted */
    float expo;              /* this shot's exposure scale; 0 = the film's own 0.660 */
    int bus;                 /* the prop adapter's landing field: a vehicle standing at the kerb, 0 = none */
    float bus_x, bus_z;      /* where the document puts it; the builder no longer decides */
    float whiteline;         /* 1 = paint the stop line on the pavement this shot */
    int head_frame;           /* 1 = frame the head, not the body: the lens solves distance from the skull
                                instead of a 2.57 m figure, which is the only way a close-up exists */
    float head_fill;          /* how much of the frame height the skull takes, 0.75 default */
    int head_b;               /* 1 = the head solve frames B (the other man), not A */
    float orbit;             /* camera orbit around the look point, in degrees. Every shot in every film was front-on
                                because the lens was solved from the mark and nothing else could move the eye; an
                                orbit lets the same set be shot from the side, which is also the cheapest proof that
                                the world is real 3-D and not a picture standing up. */
    float fov;               /* this shot's LENS, in degrees. The emitter hardcoded 40.0f into every shot of every film, so
                                focal length was not authorable and framing could only be changed by walking the camera
                                (which changes the background). 0 = keep the 40 degree default. */


    float mix;               /* parsed from the document, dB; carried to Shot by make_shots */
    int   has_mix;           /* 1 when the document names a level, 0 when it must be derived from the framing */
} ShotPlan;
typedef struct {
    char *line;
    double gap;
    char *object;
    double t0, dur;          /* filled from the voice track when present */
    Word *words;
    int nwords;
    ShotPlan *plan;
    int nplan;
} Beat;

typedef struct {
    int set;
    float ax, az;            /* where the actor stands at the cut */
    float bx, bz;            /* where he walks to: equal to (ax,az) is a standing shot */
    int pose_a;
    int talker;              /* 0 narration, 1 A, 2 B -- emitted into the talker slot */
    const char *bump;        /* bumper title, emitted as a quoted literal in the tail */
    float bump_t0, bump_dur;
    int head_b;              /* emitted in the tail extension, before halo_on */
    int halo_on;             /* emitted in the tail extension (after head_b) */
    int cloth_on;            /* emitted in the tail extension (after halo_on) */
    int tet_on;              /* emitted in the tail extension (after cloth_on) */
    int footprint_on;        /* emitted in the tail extension (after cloth_on) */
    float dur;
    int has_dur;
    float eye[3], look[3];
    float want;
    int line;
    char kind[12];
    int night;
    int lamp, train_x10, train_two;
    int rain;                /* weather for this shot, resolved at emit time */
    int score;               /* running counter badge, 0 = none */
    int chalk;               /* WOODS: 1 = this shot shows the mark on the near trunk */
    float yaw_deg;           /* A's body yaw in degrees: 0 faces the lens, +-90 is a profile */
    float yaw1_deg;          /* A's body yaw at the END of the shot, degrees. 0 = hold the start yaw */
    int crowd;               /* background figures in ranks, drawn from the camera basis; 0 = none */
    int pose_b;              /* the second person's held pose; 0 = nobody else in the shot */
    float b2[2];             /* the second person's own mark, emitted to cx,cz -- the field the renderer reads */
    int   post;              /* the WOODS lamp post; 0 = the set has none */
    float key[3], fill[3], rim[3];   /* this shot's light colours; zero = the renderer's default */
    float byaw_deg;          /* B's body yaw, baked from the lens exactly as A's is */
    float byaw1_auth;       /* B's end yaw in degrees from the lens; baked like byaw_auth */
    float byaw1_deg;        /* B's end yaw, absolute degrees (emit tail, after tet_on) */
    float byaw_auth;         /* the document's own B yaw, in degrees from the lens; byaw_deg is derived from it once the
                                eye is final (the bake used to run before the lens solver had placed the camera, and
                                atan2 against an eye of (0,y,0) turned 168 degrees into 18) */
    float expo;              /* this shot's exposure scale, 0.85 unless the document says otherwise */
    float fov;               /* this shot's lens in degrees; 40 is the default every film used to be stuck with */
    int bus;                 /* a vehicle in this shot's prop set, 0 = none */
    float bus_x, bus_z;
    float whiteline;         /* emit tail, after byaw1: pavement stop line on/off */
    float bx2, bz2;          /* B's end mark (emit tail, after whiteline); 0,0 = B holds his mark */
    float orbit;
    int head_frame;
    float head_fill;
    /* THIS SHOT'S PLACE IN THE DYNAMIC ARC, dB. Zero = unmixed, exactly as every film rendered before the field existed.
       A property with no camera meaning, so it lives beside `pan` and `expo` and leaves as its own parallel table. */
    float mix;
    int   has_mix;           /* 1 when the document named a level for this shot */
} Shot;

typedef struct {
    char *name, *register_name, *text, *voice_wav;
    int lines_loaded;
    int asr_clock;             /* measured word timings supplied: beats take the ASR clock, not the share model */
    int w, h;
    double seconds;          /* measured voice length, or the estimate */
    double wps;
    Beat *beats;
    int nbeats;
    Shot *shots;
    int nshots;
    int fails;
    int rain;                /* the document's weather: 1 when "weather" names rain */
    float accent_deg;        /* one accent hue, degrees; < 0 = off (default) */
    float accent_keep;       /* degrees either side of the accent that keep their colour */
    float accent_world;      /* saturation multiplier for everything outside the accent cone */
    FilmSky sky;             /* the document's backdrop; zero = the set's clear colour */
} Film;

#endif
