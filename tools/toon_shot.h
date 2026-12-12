/* THE SHOT RECORD, DEFINED ONCE.

   It used to be emitted into every generated script header, and every hand-written demo script (tools/toon_script.h,
   film2, film10) carried its own copy. The copies drifted: when the woods lamp post, the sky record and the light
   colours were added to the emitted struct, the demo scripts kept the old layout and stopped compiling -- and with them
   seven make targets (vis_gate, subject_gate, lua_gate, film_sky_gate, stage_gate, dof_gate, flags_gate), all of which
   build `./toon`. Because `make check` stops at size_gate before any of them run, nothing said so.

   One definition. Scripts supply data; the layout lives here. A field added here reaches every film, generated or not,
   and a script that does not set it gets zero -- which is what "off" should mean. */
#ifndef TOON_SHOT_H
#define TOON_SHOT_H

typedef struct {
    int set;
    float dur;
    float cam[3], look[3];
    float fov;
    float ax, az, bx, bz, ayaw;
    float cx, cz, byaw;
    int pose_a, pose_b, talker;
    int line;
    float line_t0;
    int night;
    float light_strength, light_dist, expo;
    const char *tag_a, *tag_b, *panel;
    int fx;
    int lamp, train_x10, train_two;
    const char *tag_c;
    float tagc[3];
    float car_x;
    int stand_on;
    float want;
    int crowd;
    int post;                        /* the WOODS lamp post: 0 = none, 1..3 = head brightness */
    float key[3], fill[3], rim[3];   /* this shot's light colours; zero = the renderer's default */
    int bus_mode;                    /* LEGACY, LAST IN THE RECORD ON PURPOSE. A vehicle is not a schema field: the
                                        document asks for it in props[] and the adapter lands here until the prop
                                        table is the only door. 0 = no vehicle, 1..3 = the three parked variants. */
    int head_frame;                  /* 1 = this shot is a head close-up: the lens is placed and aimed from the
                                        actor's OWN position each frame, not from the authored mark -- at half a
                                        metre an error the author cannot see is the whole picture */
    float head_fill;                 /* fraction of frame height the skull takes, 0.75 default */
    float bus_x, bus_z;              /* WHERE the vehicle stands. It used to be the literal (-6.50,-4.60) inside the
                                        builder -- a prop whose place is baked into its own body cannot be staged, which
                                        is why setting the mode and re-rendering changed nothing on camera. */
    float ayaw1;                     /* WHERE THE TURN ENDS, radians. yaw used to be one number per shot, so a head
                                        could point left or right but never TURN -- the beat this film exists for
                                        ("He turned his head about an inch") had no way to happen. 0 = no turn.
                                        LAST, because the emitter writes bus_x, bus_z, ayaw1 in that order and a
                                        positional initialiser follows the declaration, not the comment. */
    float grasp;                     /* POSE GRASP AMOUNT 0..1: intent curl for both hands, clamped at contact
                                        by toon_grasp (the fingers feel the prop and stop). 0 = contact-driven
                                        only (open hands that conform when they touch). WU_GRASP_POSE overrides. */
    int   dog_pose;                  /* THE DOG (film_dog): 0 = no dog in shot, 1 stand, 2 walk, 3 carry (by
                                        actor A at the chest, spine level, torso registered as a grasp
                                        collider), 4 lying still. WU_DOG_TEST=<pose> stages one for tests. */
    float dog_x, dog_z, dog_yaw;     /* the dog's mark (ground point + facing radians); carry ignores x/z */
    float dog_wag, dog_pitch, dog_phase;   /* tail envelope, head pitch (lick/dying drop), gait clock offset */
    int   mon_on;
    int   mon_state;
    float mon_x, mon_z, mon_yaw;
    float mon_tilt, mon_scale;
    int   kb_on;
    float kb_x, kb_z, kb_yaw;
    float kb_tilt, kb_press;
    float kb_y;
    float uw;                    /* underwater amount 0..1 (film_underwater + bubbles) */
    float puff;                  /* mouth smoke puffs 0..1 (toon_props; gated by the speech envelope) */
float chart_on;   /* height-chart insert beside the lead (0/1) */
    float gag_on;     /* pocket-sign insert in front of the lead (0/1) */
    int gag_n;        /* the count on the pocket sign */
    float cal_on;     /* calendar insert beside the lead (0/1) */
float hud_on;     /* countdown/FINISH bar HUD (1 = show) */
    float hud_t0;     /* film time the countdown starts */
    float hud_span;   /* countdown length in seconds */
float roll;       /* Dutch tilt, degrees (camera roll about the lens axis) */
    float flash;      /* cut flash: +white / -black, seconds at the shot head */
    float fg_on;      /* foreground occluder slab at frame edge (+1 right, -1 left) */
const char *loc;    /* lower-third card "NAME|SUBTITLE" (toon_hud_loccard), NULL = none */
    float loc_t0;       /* card start, shot-local seconds */
    float loc_dur;      /* card hold seconds (0 = 3.0, read-twice rule) */
const char *bump;   /* logo bumper title text (circular vignette join), NULL = none */
    float bump_t0;      /* bumper start, shot-local seconds */
    float bump_dur;     /* bumper hold seconds (0 = 2.0) */
float poster_on;  /* held-poster insert: card in the lead's hands (film_gag_poster) */
float sit_on;   /* ledge-seat root raise, actor-scale metres (0 = standing) */
    int   head_b;   /* 1 = the head close-up frames actor B instead of A (same solve, B's mark/yaw) */
    int   halo_on;  /* 1 = gold halo over the lead (toon_props) */
    int   cloth_on; /* 1 = cloth banner beside the lead (toon_props) */
    int   footprint_on; /* persistent footprint trail (toon_props) */
    int   tet_on;    /* 1 = F17 volumetric body prop staged beside the lead (toon_tet.c) */
    float byaw1;     /* B's END yaw (radians) for an in-shot turn; 0 = hold byaw. Kept LAST: positional rows in older headers zero-fill it */
    float whiteline; /* 1 = paint the stop's white line on the pavement (film_street_whiteline): the story's
                        boundary object. It was missing from the engine, so a script about a line had no line to
                        cross -- the actors crossed a paving joint the viewer could not tell from the others. */
    float bx2, bz2;  /* B's END mark for an in-shot walk: B used to be pinned to (cx,cz) for the whole shot
                        (gait rate hard-coded 0), so the second man's crossing could only glide between cuts.
                        0,0 = hold the authored mark. */
} ToonShot;

typedef struct { int off, n; } ToonEnvSpan;
typedef struct { const char *text; float t0, t1; } ToonCaption;

#endif
