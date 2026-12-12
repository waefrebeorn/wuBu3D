/* props_probe.h — five city shots that switch the street's props on and off, for street_gate (WORKQUEUE item 22).

   Not a film and not a generated script: nothing in the tree renders the school bus today. `film9_script.h` is
   written by tools/film9_build.py, which needs a TTS pass and a whisper alignment, so the bus was untested code in
   the box before this header existed. Each pair below differs in NOTHING but one prop switch, which is what makes a
   pixel count between the two attributable to the prop and not to the camera, the light or the clock:

     shot 0   bus 0   bus lens        the street with neither prop
     shot 1   bus 1   bus lens        National School Bus Glossy Yellow
     shot 2   bus 3   bus lens        green: a repaint has to reach the pixel, not just the record
     shot 3   bus 0   crossing lens   the crossing with the 1934 beacons off
     shot 4   bus 0   crossing lens   ... and on, the only difference between shots 3 and 4

   Two lenses because this is a 540x960 frame at 58 degrees vertical: no single camera here holds a 7 m crossing and
   a bus in the same shot without both shrinking to a few hundred pixels, and a prop test whose subject is a few
   hundred pixels measures the dither. The bus lens looks at the coach, the crossing lens looks up a beacon pole.

   Frames 15, 45, 75, 105, 135 are the midpoints. Frame 0 is black in every film in this tree — the opening fade —
   which is how the first version of this check "proved" the bus drew nothing: it compared two black frames.
*/
#ifndef PROPS_PROBE_H
#define PROPS_PROBE_H

#define TOON_HAS_COVER 1
#define TOON_HAS_CENTRE 1
#define TOON_HAS_HYDRANT 1
#define TOON_HAS_CROSSWALK 1
#define TOON_HAS_BUS 1
/* a probe, not a film: the camera stays exactly where the shot list puts it, so a pair differs only in the switch */
#define TOON_NO_CAM_MOTION 1
#define TOON_SHOT_N 5
#define TOON_W 540
#define TOON_H 960
#define TOON_ENV_RATE 60
#define TOON_TOTAL 5.000f
#define TOON_ENV_N 0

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
    int cover_on;
    int signmode;
    int centre_mode;
    int hy_body, hy_cap;
    int cross_on, beacon_on;
    int bus_mode;
    /* appended fields toon.c reads (canonical order in tools/toon_shot.h): this hand header's layout differs from
       the canonical record in the middle (cover_on/signmode/...) and cannot take the include, so the missing
       fields go last, and PROBE_SHOT appends their defaults in the same order. */
    float want;
    int crowd;
    int post;
    float key[3], fill[3], rim[3];
    int head_frame;
    float head_fill;
    float bus_x, bus_z;
    float ayaw1;
    int   dog_pose;
    float dog_x, dog_z, dog_yaw;
    float dog_wag, dog_pitch, dog_phase;
    float grasp;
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
    int   head_b;   /* 1 = head close-up frames actor B (canonical toon_shot.h tail append) */
    int   halo_on;  /* 1 = gold halo over the lead (toon_props) */
    int   cloth_on; /* 1 = cloth banner beside the lead (toon_props) */
    int   footprint_on; /* persistent footprint trail (toon_props) */
    int   tet_on;    /* 1 = F17 volumetric body prop beside the lead (toon_tet.c) */
    float byaw1;    /* B in-shot turn end yaw (radians); 0 = hold byaw. LAST field */
    float whiteline;
    float bx2, bz2;
} ToonShot;

typedef struct { int off, n; } ToonEnvSpan;
typedef struct { const char *text; float t0, t1; } ToonCaption;

/* The actors are parked at 40 m (off the set): a body in a prop test is a second variable. */
#define PROBE_SHOT(camx, camy, camz, lookx, looky, lookz, bus, beacon, busx, busz) \
    { 5, 1.000f, {camx, camy, camz}, {lookx, looky, lookz}, 58.0f, \
      40.0f,40.0f, 40.0f,40.0f, 0.0f, 40.0f,40.0f, 0.0f, 0,0,0, 0, 0.000f, 0, \
      0.850f, 14.0f, 0.680f, "", "", "", 0, 0, 0,0, "", {0.0f,0.0f,0.0f}, -80.0f, \
      0, 0, 0, 0, 1, 3, 1, (beacon), (bus), 0.0f, 0, 0, {0.0f,0.0f,0.0f}, {0.0f,0.0f,0.0f}, {0.0f,0.0f,0.0f}, 0, 0.0f, (busx), (busz), 0.0f, 0.0f }

static const ToonShot TOON_SHOT[5] = {
    /* bus_x/bus_z EXPLICIT (-6.50,-7.50, the staging street_gate's floors were measured against): the appended
       fields used to default to 0.0 and toon_camera places the bus unconditionally, so the coach stood at x=0
       behind the probe subject and only its end slivers painted (3569 px, repaint 676). */
    PROBE_SHOT(0.000f, 1.600f, 0.000f, -3.100f, 1.000f, -4.600f, 0, 0, -6.500f, -7.500f),
    PROBE_SHOT(0.000f, 1.600f, 0.000f, -3.100f, 1.000f, -4.600f, 1, 0, -6.500f, -7.500f),
    PROBE_SHOT(0.000f, 1.600f, 0.000f, -3.100f, 1.000f, -4.600f, 3, 0, -6.500f, -7.500f),
    PROBE_SHOT(-3.000f, 2.000f, 1.200f, -3.600f, 1.500f, -1.700f, 0, 0, 0.000f, 0.000f),
    PROBE_SHOT(-3.000f, 2.000f, 1.200f, -3.600f, 1.500f, -1.700f, 0, 1, 0.000f, 0.000f),
};
#undef PROBE_SHOT

static const ToonEnvSpan TOON_ENV_SPAN[1] = { { 0, 0 } };
static const float TOON_ENV[1] = { 0.0f };
#define TOON_CAPTION_N 0
static const ToonCaption TOON_CAPTION[1] = { { "", 0.0f, 0.0f } };

#endif
