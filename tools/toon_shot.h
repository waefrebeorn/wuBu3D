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
} ToonShot;

typedef struct { int off, n; } ToonEnvSpan;
typedef struct { const char *text; float t0, t1; } ToonCaption;

#endif
