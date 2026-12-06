/* wu_sfx.h -- WORLD SOUND: the public interface.
 *
 * SCOPE. This is not speech. filmsay.c speaks the dialogue with piper and bed_synth.c makes the music; this module is for
 * things HAPPENING -- a heel on paving, cloth on a shoulder, a bus settling, a door sealing, the street itself. Keep it
 * that way: anything that carries words belongs in filmsay, anything that carries melody belongs in bed_synth.
 *
 * NO CLOCK INSIDE. Every generator takes (rate, seed) and returns samples. The caller decides when. That is deliberate:
 * a footstep requested at the phase that swings the leg cannot drift from the walk, because there is one clock and it is
 * the world's, not the mixer's.
 *
 * DESIGN, from published foley practice rather than taste (Krotos: attack / body / space; GameDesignerX: 3-layer impacts,
 * 4-6 variations per surface, +/-2 semitones, -3..0 dB):
 *   1  every impact is built from named layers, each with its own decay -- a transient 5-20 ms, a body 100-400 ms, and a
 *      tail that is the room, not the object;
 *   2  no event repeats: a take is pitch-shifted and gain-shifted per seed, so four footsteps are four footsteps;
 *   3  the room is a real reverb, because a step with no space floats in front of the picture instead of in it.
 */
#ifndef WU_SFX_H
#define WU_SFX_H

#define SFX_SAMPLE_RATE 22050

/* Everything is decided in decibels and converted once, so a level is a level and not a magic float. */
float sfx_db_to_gain(float db);

/* --- named levels: the mix, as a spec rather than a habit ------------------------------------------------------- */
#define SFX_LVL_FOOTSTEP   (-14.0f)   /* frequent, so low: it must never fatigue                           */
#define SFX_LVL_CLOTH      (-24.0f)   /* a detail under the step, never a subject                          */
#define SFX_LVL_BUS        (-10.0f)   /* the largest object in the scene                                    */
#define SFX_LVL_DOOR       (-11.0f)   /* a door is not louder than a bus, and last time it was             */
#define SFX_LVL_AMBIENCE   (-26.0f)
#define SFX_LVL_WORLD      (-9.0f)    /* an event mixed into the film soundtrack, under the voice by design */   /* the floor of the scene: always there, never noticed                */

/* --- named layers: the shape of an impact ---------------------------------------------------------------- */
#define SFX_STEP_TRANSIENT_MS  9.0f
#define SFX_STEP_BODY_HZ       98.0f
#define SFX_STEP_BODY_DECAY    30.0f
#define SFX_STEP_SLAP_DECAY    85.0f
#define SFX_STEP_GRIT_DECAY   140.0f

/* --- variation: what stops four steps sounding like one step played four times ----------------------------- */
#define SFX_VAR_SEMITONES      2.0f
#define SFX_VAR_GAIN_DB        3.0f
#define SFX_VAR_TIMING_MS      12.0f

typedef struct {
    unsigned int state;
} SfxSeed;

float sfx_db_to_gain(float db);
void  sfx_seed_init(SfxSeed *s, unsigned int seed);
float sfx_uniform(SfxSeed *s);
float sfx_bipolar(SfxSeed *s);

/* Each writes up to max samples and returns how many. weight 0 = toe, 1 = planted heel. */
int sfx_footstep(float *out, int max, int rate, float weight, SfxSeed *var);
int sfx_cloth(float *out, int max, int rate, float amount, SfxSeed *var);
int sfx_bus_idle(float *out, int max, int rate, float level);
int sfx_door(float *out, int max, int rate);
int sfx_ambience(float *out, int max, int rate, float level);

/* The room. Applied to a whole mix, not to an event: the space is shared or it is not a place. */
void sfx_space(float *buf, int n, int rate, float wet);

#endif
