/* wu_film_local.h -- constants shared by wu_film.c (the record API) and wu_film_render.c (cue synthesis +
   the mix render), split out of wu_film.c by the size gate. Every value is the exact literal it replaced in
   the hardcode pass (tools/hardcode_scan.c), so the mix renders bit-identically (audio_regress is the proof).
   Internal to the two TUs; not part of the public wu_film.h API. */
#ifndef WU_FILM_LOCAL_H
#define WU_FILM_LOCAL_H

#include "wu_film.h" /* FilmShot/WuCut/WuEvent/WU_EVENT_CAP used by struct WuFilm below */

/* the limiter ceiling, DERIVED from the delivery standard: -2 dBTP is 0.794 linear, not the 0.92 this engine used,
   which sat at -0.72 dBFS and would fail every broadcast and streaming QC gate there is. */
#define WU_TRUE_PEAK_LINEAR (0.7943282f)

/* Named in the hardcode pass (tools/hardcode_scan.c): every value below is the exact literal it replaced, so
   the mix renders bit-identically (audio_regress is the proof). Units and roles are in the names; the same
   numeric value with a different meaning gets a different name (0.45f is three different things in this file). */
#define DB_LINEAR_BASE_F     10.0f   /* powf(base, db / divisor): the dB-to-linear formula, base 10 */
#define DB_LINEAR_DIVISOR_F  20.0f
#define RGB_CHANNELS         3
#define THUD_DURATION_S      0.35f
#define WHOOSH_DURATION_S    1.20f
#define TICK_DURATION_S      0.03f
#define THUD_FREQ_HZ         90.0f
#define THUD_FREQ_DROP_HZ    40.0f
#define WHOOSH_FILTER_HZ     300.0f
#define WHOOSH_SWEEP_TOP_HZ  4000.0f
#define WHOOSH_Q             1.6f
#define HALL_FILTER_HZ       200.0f
#define HALL_SWEEP_TOP_HZ    2000.0f
#define HALL_Q               2.2f
#define MIN_TRIM_DB          -24.0
#define MAX_TRIM_BOOST_DB    12.0
#define LOUDNESS_PEAK_EPSILON 1e-9
#define HALF_TURN_DEG        180.0f
#define PI_APPROX_F          3.14159265f
#define CAPTION_FADE_TAIL_S  0.08f
#define DEFAULT_LIGHT_STRENGTH 0.55f
#define DEFAULT_LIGHT_DIST_M 8.0f
#define DEFAULT_KEY_G        0.94f
#define DEFAULT_KEY_B        0.88f
#define DEFAULT_FILL_R       0.45f
#define DEFAULT_FILL_G       0.60f
#define DEFAULT_RIM_G        0.90f
#define DEFAULT_RIM_B        0.78f
#define FILM_MIN_CAPACITY    4
#define FILM_FIRST_CAPACITY  8
#define THUD_SEED            3u
#define THUD_ATTACK_S        0.004f
#define THUD_DECAY_S         0.18f
#define THUD_RELEASE_S       0.10f
#define WHOOSH_ATTACK_S      0.42f
#define WHOOSH_DECAY_S       0.30f
#define WHOOSH_SUSTAIN       0.45f
#define WHOOSH_RELEASE_S     0.48f
#define TICK_FREQ_HZ         2200.0f
#define TICK_SEED            7u
#define TICK_ATTACK_S        0.001f
#define DELAY_MS_TO_S        0.001f   /* place delay: milliseconds to seconds */
#define TICK_DECAY_S         0.004f
#define TICK_RELEASE_S       0.006f
#define TICK_HP_HZ           1200.0f
#define TICK_HP_Q            0.9f
#define HALL_ATTACK_S        1.10f
#define HALL_DECAY_S         0.40f
#define HALL_SUSTAIN         0.55f
#define TRUNCATION_FADE_S    0.030f
#define SWEEP_UPDATE_MASK    255
#define CLOTH_SYNTH_LEVEL    0.7f
#define WORLD_REVERB_LEVEL   0.15f
#define WORLD_ROOM_SIZE_M    12.0f
#define VOICE_LOOKAHEAD_S    0.02f
#define VOICE_MIN_SHOT_S     0.02f
#define VOICE_PITCH_BASE_HZ  112.0f
#define VOICE_PITCH_STEP_HZ  7.0f
#define VOICE_PITCH_CYCLE    3
#define VOICE_MIX_GAIN       0.90f
#define REVERB_LINES         8
#define DELAY_TIME_S         0.105f
#define DELAY_FEEDBACK       0.26f
#define DELAY_MIX            0.28f
#define DELAY_DAMP           0.45f
#define REVERB_DECAY_S       1.10f
#define REVERB_DAMPING       0.35f
#define REVERB_MIX           0.20f
#include "www/wb_atmos.h"
#include "wu_sfx.h"
#include "wu_sfx_sample.h"
#include "wu_cut.h"
#include "wu_dsp.h"
#include "wu_space.h"
#include "wu_audio.h"
#include <stdlib.h>
#include <string.h>

/* Captions are stored in their own array with their own capacity: a 3-shot film can need 40 caption cues, so tying the
   cue count to the shot count would make every caption-bearing film allocate shot slots it will never use. */
#define WU_CAPTION_CAP 256
#define WU_CAPTION_MAX_CHARS 96

typedef struct {
    char  text[WU_CAPTION_MAX_CHARS];
    float t0, t1;
} CaptionCue;

struct WuFilm {
    WuCut    *cut;
    FilmShot *shots;
    float     fps;
    int       cap, n;
    CaptionCue cues[WU_CAPTION_CAP];
    int       ncues;
    WuEvent   ev[WU_EVENT_CAP];
    int       nev;
};


#endif /* WU_FILM_LOCAL_H */
