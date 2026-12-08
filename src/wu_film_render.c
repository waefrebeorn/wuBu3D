/* wu_film_render.c -- cue synthesis and the film mix render, split out of wu_film.c by the size gate.
   The record API (film_new/add/caption/at) stays in wu_film.c; this half renders it to wav.
   Split is inert: audio_regress hashes the rendered mix bit-for-bit. */
#include <stdio.h>
/* wu_film — see wu_film.h. */
#include <math.h>
#include "wu_place.h"
#include "wu_mixspec.h"
#include "wu_loudness.h"

#include "wu_film_local.h"

/* ---------------------------------------------------------------- cue synthesis

The film's palette is fixed: four cues, no parameters. That is deliberate — a shot record should be readable, and a
cue that takes twelve parameters is a patch, not a cue. `tools/sfx_sheet.c` remains the parameterised demo (a swept
whoosh with a chosen frequency range); when the film needs those, the generator moves into wu_dsp with arguments and
both callers share it. Until then, two small renderers beat one over-general one. */

static int g_truncations;
static int g_pool_takes;   /* pavement takes actually loaded (the mix print used to hardcode 4) */

int film_cue_truncations(void) { return g_truncations; }

static void cue_render(int cue, float gain, int at, float *l, float *r, int n, float sr)
{
    if (cue == WU_CUE_NONE || gain <= 0.0f) return;
    Osc o; Adsr e; Biquad flt;
    int len = 0;
    switch (cue) {
    case WU_CUE_THUD:   len = (int)(THUD_DURATION_S * sr); break;
    case WU_CUE_WHOOSH: len = (int)(WHOOSH_DURATION_S * sr); break;
    case WU_CUE_TICK:   len = (int)(TICK_DURATION_S * sr); break;
    case WU_CUE_HALL:   len = (int)(2.00f * sr); break;
    default: return;
    }
    adsr_init(&e, sr);
    biquad_init(&flt, sr);
    switch (cue) {
    case WU_CUE_THUD:
        osc_init(&o, sr, THUD_FREQ_HZ, THUD_SEED);
        adsr_set(&e, THUD_ATTACK_S, THUD_DECAY_S, 0.0f, THUD_RELEASE_S);
        break;
    case WU_CUE_WHOOSH:
        osc_init(&o, sr, 0.0f, 0xC0FFEEu);
        adsr_set(&e, WHOOSH_ATTACK_S, WHOOSH_DECAY_S, WHOOSH_SUSTAIN, WHOOSH_RELEASE_S);
        biquad_set(&flt, WU_FILT_BP, WHOOSH_FILTER_HZ, WHOOSH_Q);
        break;
    case WU_CUE_TICK:
        osc_init(&o, sr, TICK_FREQ_HZ, TICK_SEED);
        adsr_set(&e, TICK_ATTACK_S, TICK_DECAY_S, 0.0f, TICK_RELEASE_S);
        biquad_set(&flt, WU_FILT_HP, TICK_HP_HZ, TICK_HP_Q);
        break;
    default:      /* hall: a rising swell, for a shot that is held long enough to need one */
        osc_init(&o, sr, 0.0f, 0xBEEFu);
        adsr_set(&e, HALL_ATTACK_S, HALL_DECAY_S, HALL_SUSTAIN, 0.50f);
        biquad_set(&flt, WU_FILT_BP, HALL_FILTER_HZ, HALL_Q);
        break;
    }
    adsr_on(&e);
    /* A cue that outlives the buffer would otherwise be chopped mid-waveform, and a hard edge from whatever the
       envelope happened to be at to zero is a click — the one thing an audience hears instantly and a level meter
       never shows. Fade the last 30 ms into the edge and count it: the truncation is real information (the edit gave
       the cue less room than the cue needs), but it must not be audible as a defect. */
    int avail = at >= 0 ? n - at : 0;
    int fade_from = avail;
    if (avail < len) {
        g_truncations++;
        fade_from = avail - (int)(TRUNCATION_FADE_S * sr);
        if (fade_from < 0) fade_from = 0;
    }
    for (int i = 0; i < len; ++i) {
        int idx = at + i;
        if (idx < 0 || idx >= n) continue;
        float v;
        if (cue == WU_CUE_THUD) {
            float tt = (float)i / (float)len;
            o.freq = THUD_FREQ_HZ - THUD_FREQ_DROP_HZ * tt;
            v = osc_next(&o, WU_WAVE_SINE);
        } else if (cue == WU_CUE_WHOOSH || cue == WU_CUE_HALL) {
            if ((i & SWEEP_UPDATE_MASK) == 0) {
                float tt = (float)i / (float)len;
                float f = cue == WU_CUE_WHOOSH ? WHOOSH_FILTER_HZ * powf(WHOOSH_SWEEP_TOP_HZ / WHOOSH_FILTER_HZ, tt * tt)
                                               : HALL_FILTER_HZ * powf(HALL_SWEEP_TOP_HZ / HALL_FILTER_HZ, tt);
                biquad_set(&flt, WU_FILT_BP, f, cue == WU_CUE_WHOOSH ? WHOOSH_Q : HALL_Q);
            }
            v = biquad_next(&flt, osc_noise(&o));
        } else {
            v = biquad_next(&flt, osc_next(&o, WU_WAVE_SQUARE));
        }
        float s = v * adsr_next(&e) * gain;
        if (i >= fade_from && avail > 0 && i < avail) {
            float u = (float)(avail - i) / (float)(avail - fade_from + 1);
            s *= u * u;                     /* squared: a linear ramp still has a corner, a squared one does not */
        }
        l[idx] += s;
        r[idx] += s;
    }
}

float wu_voice_say(const char *text, float *out, int n, int rate, float f0, float seconds);   /* src/wu_voice.c */

/* WHERE THE POOLS LIVE. A path, not a name: the manifest is the asset folder's business, and a film with no manifest
   simply falls back to synthesis for every event. */
#define WU_SFX_MANIFEST "assets/sfx/manifest.txt"
#define DUCK_ATTACK_S  0.015f /* sidechain attack (broadcast practice) */
#define DUCK_RELEASE_S 0.300f /* sidechain release */
#define DUCK_ENV_SCALE 4.0f   /* voice-envelope -> duck amount saturation */

/* WORLD EVENTS: a foot landing at 1.37 s becomes a recorded take at 1.37 s. The pool is chosen by the event's KIND, the
   take is chosen per firing (never twice running), and the pitch/gain shift is per firing, so eight steps across four
   takes are eight different steps. If a pool is empty -- no manifest, no wavs, a name the manifest does not carry -- the
   synthesis in wu_sfx.c fills in, which is why this can ship before the asset library is complete. */
/* Per-shot mix level, resolved from the shot containing time t. This is the dynamic arc made real: the document says
   which shot is quiet, and the event bus is scaled by it, so the range exists BEFORE any meter or limiter sees the file.
   Unwritten (mix_db 0 in every shot) resolves to 1.0 and changes nothing. */
static float shot_mix_gain(const WuFilm *f, float t)
{
    int i = cut_index_at(film_cut(f), t);          /* which shot is live at this event's time */
    if (i < 0) return 1.0f;
    FilmShot s;
    if (!film_shot(f, i, &s)) return 1.0f;
    return powf(DB_LINEAR_BASE_F, s.mix_db / DB_LINEAR_DIVISOR_F);
}

static int world_events_mix(const WuFilm *f, float *l, float *r, int n, float sr)
{
    int nev = film_event_count(f);
    if (nev <= 0 || !l || !r) return 0;
    static SfxPool pool_step, pool_cloth, pool_door;
    static int loaded = 0;
    if (!loaded) {
        sfx_pool_init(&pool_step); sfx_pool_init(&pool_cloth); sfx_pool_init(&pool_door);
        sfx_pool_load_manifest(&pool_step, WU_SFX_MANIFEST, "step_pavement");
        g_pool_takes = pool_step.count;
        sfx_pool_load_manifest(&pool_cloth, WU_SFX_MANIFEST, "cloth_coat");
        sfx_pool_load_manifest(&pool_door, WU_SFX_MANIFEST, "door_bus");
        loaded = 1;
    }
    static float tmp[SFX_SAMPLE_RATE * 2];
    static float stL[SFX_SAMPLE_RATE * 2], stR[SFX_SAMPLE_RATE * 2];
    static wb_atmos *atm = NULL;
    SfxSeed var; sfx_seed_init(&var, 0x5eed5eedu);
    int mixed = 0;
    for (int i = 0; i < nev; ++i) {
        float t = 0.0f, g = 1.0f; int kind = 0;
        if (!film_event_get(f, i, &t, &kind, &g)) continue;
        int at = (int)(t * sr + 0.5f);
        if (at < 0 || at >= n) continue;
        /* THE SOUND TAKES TIME TO ARRIVE, and the event carries where it happened. 2.9 ms per metre at 343 m/s: a door on
           the far side of an eight metre gap lands 23 ms after the frame that opened it, and an inverse-square loss rides
           with it. Both are what makes a distant thing sound distant before its level does. Panning stays with the
           binaural stage, which already owns the ear maths. */
        float ex = 0.0f, ey = 0.0f, ez = 0.0f;
        film_event_get_pos(f, i, &ex, &ey, &ez);
        WuPlace pl = wu_place_from(ex, ey, ez);
        at += (int)(pl.delay_ms * DELAY_MS_TO_S * sr + 0.5f);
        if (at >= n) continue;
        int rate = (int)sr;
        int got = 0;
        unsigned int which = (unsigned int)i;
        float semis = sfx_bipolar(&var) * SFX_VAR_SEMITONES;
        float gdb = -(2.0f * sfx_uniform(&var));
        switch (kind) {
        case WU_EV_STEP_PAVEMENT:
            if (pool_step.count > 0) got = sfx_take_play(&pool_step, tmp, rate * 2, rate, semis, gdb, which);
            else got = sfx_footstep(tmp, rate * 2, rate, 0.5f + 0.5f * sfx_bipolar(&var), &var);
            break;
        case WU_EV_CLOTH:
            if (pool_cloth.count > 0) got = sfx_take_play(&pool_cloth, tmp, rate * 2, rate, semis, gdb, which);
            else got = sfx_cloth(tmp, rate * 2, rate, CLOTH_SYNTH_LEVEL, &var);
            break;
        case WU_EV_DOOR_BUS:
            if (pool_door.count > 0) got = sfx_take_play(&pool_door, tmp, rate * 2, rate, semis, gdb, which);
            else got = sfx_door(tmp, rate * 2, rate);
            break;
        default:
            got = sfx_footstep(tmp, rate * 2, rate, 0.5f, &var);
            break;
        }
        float kg = g * sfx_db_to_gain(SFX_LVL_WORLD) * shot_mix_gain(f, t);
        /* THE LAST JOIN: the event is now placed, not merely timed. Its world position becomes azimuth and elevation and
           the take runs through the binaural stage, so a footstep on the left of frame arrives on the left of the head,
           with the interaural delay, the frequency-dependent shadow and the moving pinna notch that the research set.
           The distance is handed over rather than pre-applied, because the stage owns the 1/r^2 law and applying it twice
           would double-count it. Reverb amount is the street, not the concert hall. */
        float elev = atan2f(ey, sqrtf(ex * ex + ez * ez)) * (HALF_TURN_DEG / PI_APPROX_F);
        if (!atm) {
            atm = wb_atmos_create((uint32_t)sr);
            if (atm) { wb_atmos_set_binaural(atm, 1); wb_atmos_set_room(atm, WORLD_REVERB_LEVEL, WORLD_ROOM_SIZE_M); }
        }
        if (atm && got > 0) {
            wb_atmos_set_position(atm, pl.az_deg, elev, pl.dist_m);
            wb_atmos_process(atm, tmp, stL, stR, (uint32_t)got);
            for (int j = 0; j < got && at + j < n; ++j) { l[at + j] += stL[j] * kg; r[at + j] += stR[j] * kg; }
        } else {
            for (int j = 0; j < got && at + j < n; ++j) { l[at + j] += tmp[j] * kg; r[at + j] += tmp[j] * kg; }
        }
        ++mixed;
    }
    return mixed;
}

int film_cues_to_wav(const WuFilm *f, float sr, const char *path)
{
    if (!f || !path || !(sr > 0.0f)) return 0;
    int n = (int)(film_duration(f) * sr) + 1;
    if (n < 2) return 0;
    float *l = calloc((size_t)n, sizeof(float));
    float *r = calloc((size_t)n, sizeof(float));
    /* ducking sidechain stem: the voice alone, so the bed (cues+world) can be
       pulled down under speech without touching the voice. Allocated always;
       only USED (and only audible) when WU_DUCK_DB is set at render time. */
    float *vl = calloc((size_t)n, sizeof(float));
    float *vr = calloc((size_t)n, sizeof(float));
    if (!l || !r || !vl || !vr) { free(l); free(r); free(vl); free(vr); return 0; }

    /* each cue goes at its shot's own start, taken from the cut — not from a second copy of the durations */
    float t = 0.0f;
    for (int i = 0; i < f->n; ++i) {
        int at = (int)(t * sr + 0.5f);
        cue_render(f->shots[i].cue, f->shots[i].cue_gain, at, l, r, n, sr);
        /* THE VOICE, AT LAST. Everything above draws a marker; this makes a sound. The text spoken is THE CAPTION LIVE AT
           THAT INSTANT - film_caption_at, the same function the picture asks for its word - so the syllable that opens
           the mouth, the word on screen and the sound in the mix are one thing. The shot's own cue is a WU_CUE_* id, not
           text; an earlier attempt passed it here and the compiler said so in one line instead of inventing a word.
           Pitch walks a little shot to shot so the two men never sound like the same machine. */
        {
            float alpha = 0.0f;
            const char *txt = film_caption_at(f, t + VOICE_LOOKAHEAD_S, &alpha);
            float dur = cut_duration(f->cut, i);
            if (txt && txt[0] && dur > VOICE_MIN_SHOT_S) {
                int nv = (int)(dur * sr);
                float *vbuf = (float *)calloc((size_t)nv, sizeof(float));
                if (vbuf) {
                    wu_voice_say(txt, vbuf, nv, (int)sr, VOICE_PITCH_BASE_HZ + VOICE_PITCH_STEP_HZ * (float)(i % VOICE_PITCH_CYCLE), dur);
                    for (int j = 0; j < nv && at + j < n; ++j) {
                        l[at + j] += vbuf[j] * VOICE_MIX_GAIN;
                        r[at + j] += vbuf[j] * VOICE_MIX_GAIN;
                        vl[at + j] += vbuf[j] * VOICE_MIX_GAIN;
                        vr[at + j] += vbuf[j] * VOICE_MIX_GAIN;
                    }
                    free(vbuf);
                }
            }
        }
        t += cut_duration(f->cut, i);
    }

    /* the world's own events, after the cues and the voice, on the same timeline */
    int mixed = world_events_mix(f, l, r, n, sr);
    if (mixed > 0) printf("film: mixed %d world events (%d pavement takes in the pool)\n", mixed, g_pool_takes);

    /* DUCKING (WU_DUCK_DB, dB of bed reduction under speech; staging gate until a
       film field carries it): sidechain from the voice stem envelope -- 15 ms
       attack, 300 ms release (broadcast practice) -- scaling only the bed
       (programme minus voice) so the voice itself is untouched. Unset = the
       programme above is written bit-identical. */
    {
        const char *dk = getenv("WU_DUCK_DB");
        if (dk && dk[0]) {
            float db = strtof(dk, NULL);
            float depth = 1.0f - powf(DB_LINEAR_BASE_F, db / DB_LINEAR_DIVISOR_F);
            if (depth > 0.0f && depth < 1.0f) {
                float ca = expf(-1.0f / (DUCK_ATTACK_S * sr)), cr = expf(-1.0f / (DUCK_RELEASE_S * sr));
                float env = 0.0f;
                for (int i = 0; i < n; ++i) {
                    float mag = (fabsf(vl[i]) + fabsf(vr[i])) * 0.5f;
                    env = mag > env ? ca * env + (1.0f - ca) * mag : cr * env + (1.0f - cr) * mag;
                    float amt = env * DUCK_ENV_SCALE; if (amt > 1.0f) amt = 1.0f;
                    float gd = 1.0f - depth * amt;
                    l[i] = vl[i] + (l[i] - vl[i]) * gd;
                    r[i] = vr[i] + (r[i] - vr[i]) * gd;
                }
                printf("film: ducking %.1f dB under voice (sidechain)\n", (double)db);
            }
        }
    }
    free(vl); free(vr);

    WuDelay *dl = delay_new(sr, 1.0f);
    /* THE DYNAMIC ARC APPLIES TO THE WHOLE PROGRAMME, not just the event bus. It was wired into world_events_mix first
       and changed nothing at all: this film has NO world events - its audio is voice and cues - so the per-shot level
       reached no sample. A gain that only reaches one stem is not a dynamic arc, it is a stem trim. Applied here, on the
       summed programme, it reaches everything, and the shot boundaries come from the film's own cut list rather than from
       a sample counter. */
    {
        int ns = film_count(f);
        if (ns > 0) {
            int any = 0;
            for (int i = 0; i < ns; ++i) { FilmShot s; if (film_shot(f, i, &s) && s.mix_db != 0.0f) { any = 1; break; } }
            if (any) {
                int si = 0;
                FilmShot s;
                float shot_end = 0.0f, gain = 1.0f;
                if (film_shot(f, 0, &s)) { shot_end = cut_duration(film_cut(f), 0); gain = powf(DB_LINEAR_BASE_F, s.mix_db / DB_LINEAR_DIVISOR_F); }
                for (int i = 0; i < n; ++i) {
                    float now = (float)i / sr;
                    while (now >= shot_end && si + 1 < ns) {
                        ++si;
                        if (film_shot(f, si, &s)) { shot_end += cut_duration(film_cut(f), si); gain = powf(DB_LINEAR_BASE_F, s.mix_db / DB_LINEAR_DIVISOR_F); }
                    }
                    l[i] *= gain;
                    r[i] *= gain;
                }
                printf("film: dynamic arc applied across %d shots\n", ns);
            }
        }
    }

    WuVerb  *vb = verb_new(sr, REVERB_LINES);
    Limiter lim;
    if (dl) { delay_set(dl, DELAY_TIME_S, DELAY_FEEDBACK, DELAY_MIX); delay_set_damp(dl, DELAY_DAMP); }
    if (vb) verb_set(vb, REVERB_DECAY_S, REVERB_DAMPING, REVERB_MIX);
    limiter_init(&lim, sr, WU_TRUE_PEAK_LINEAR);
    for (int i = 0; i < n; ++i) {
        float a = l[i], b = r[i];
        if (dl) { a = delay_next(dl, a); b = delay_next(dl, b); }
        if (vb) verb_frame(vb, &a, &b);
        l[i] = limiter_next(&lim, a);
        r[i] = limiter_next(&lim, b);
    }
    delay_free(dl); verb_free(vb);

    /* LOUDNESS NORMALISATION, because peak compliance is not loudness compliance. The mix measured -20.5 LUFS against a
       -27 LKFS delivery target: legal at the peak, 6.5 LU too loud on average, which is the difference a listener hears
       as "the ad is louder than the film". Measure the program, derive one trim, apply it, and print both the before and
       the after so the number is a measurement of THIS file and not a claim about the code. A trim that would have to
       boost more than 12 dB is refused, because normalising near-silence is how a quiet scene becomes a noise floor. */
    {
        WU_Loudness *m = wu_loudness_new((double)sr);
        if (m) {
            wu_loudness_feed(m, l, r, n);
            double before = wu_loudness_integrated(m);
            /* DELIVERY TARGET IS A CHOICE, NOT A CONSTANT: WU_LKFS_TARGET names a row of the table (film-streaming,
               ebu-r128, spotify, loud-web ...), and the true-peak ceiling follows it. Unset means the streaming film
               target, which is where this engine's own output goes first. */
            double target = (double)WU_LKFS_NETFLIX;
            double ceiling_dbtp = (double)WU_TRUE_PEAK_DBTP;
            const char *want = getenv("WU_LKFS_TARGET");
            if (want) {
                for (unsigned k = 0; k < sizeof WU_TARGETS / sizeof WU_TARGETS[0]; ++k)
                    if (!strcmp(want, WU_TARGETS[k].name)) {
                        target = (double)WU_TARGETS[k].lkfs;
                        ceiling_dbtp = (double)WU_TARGETS[k].true_peak_dbtp;   /* THE CEILING FOLLOWS THE TARGET */
                        break;
                    }
            }
            double trim_db = target - before;
            double lra_before = wu_loudness_range(m);
            printf("film: loudness %.1f LUFS, LRA %.1f LU, peak %.2f dBFS, target %.1f (%s), trim %+.1f dB\n",
                   before, lra_before, DB_LINEAR_DIVISOR_F * log10(wu_loudness_peak(m) > 0 ? wu_loudness_peak(m) : LOUDNESS_PEAK_EPSILON),
                   target, want ? want : "film-streaming", trim_db);
            if (trim_db < MIN_TRIM_DB) trim_db = MIN_TRIM_DB;
            if (trim_db > MAX_TRIM_BOOST_DB) { printf("film: trim refused (>12 dB boost)\n"); trim_db = 0.0; }
            if (trim_db != 0.0) {
                float g = (float)pow(DB_LINEAR_BASE_F, trim_db / DB_LINEAR_DIVISOR_F);
                for (int i = 0; i < n; ++i) { l[i] *= g; r[i] *= g; }
                /* re-limit after the trim: gain changes the peak, and the ceiling was chosen for delivery */
                Limiter lim2; limiter_init(&lim2, sr, (float)pow(DB_LINEAR_BASE_F, ceiling_dbtp / DB_LINEAR_DIVISOR_F));
                for (int i = 0; i < n; ++i) { l[i] = limiter_next(&lim2, l[i]); r[i] = limiter_next(&lim2, r[i]); }
                WU_Loudness *m2 = wu_loudness_new((double)sr);
                if (m2) { wu_loudness_feed(m2, l, r, n); printf("film: after trim %.1f LUFS, LRA %.1f LU\n", wu_loudness_integrated(m2), wu_loudness_range(m2)); wu_loudness_free(m2); }
            }
            wu_loudness_free(m);
        }
    }

    int16_t *pcm = calloc((size_t)n * 2, sizeof(int16_t));
    if (!pcm) { free(l); free(r); return 0; }
    for (int i = 0; i < n; ++i) {
        pcm[i * 2]     = audio_to_i16(l[i]);
        pcm[i * 2 + 1] = audio_to_i16(r[i]);
    }
    int ok = wav_save(path, pcm, n, 2, (int)sr);
    free(pcm); free(l); free(r);
    return ok;
}
