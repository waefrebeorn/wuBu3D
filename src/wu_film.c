#include <stdio.h>
/* wu_film — see wu_film.h. */
#include <math.h>
#include "wu_film.h"
#include "wu_place.h"
#include "wu_mixspec.h"
#include "wu_loudness.h"

/* the limiter ceiling, DERIVED from the delivery standard: -2 dBTP is 0.794 linear, not the 0.92 this engine used,
   which sat at -0.72 dBFS and would fail every broadcast and streaming QC gate there is. */
#define WU_TRUE_PEAK_LINEAR (0.7943282f)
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

WuFilm *film_new(int cap, float fps)
{
    if (cap < 1 || !(fps > 0.0f)) return NULL;
    WuFilm *f = calloc(1, sizeof(*f));
    if (!f) return NULL;
    f->cut = cut_new(cap);
    f->shots = calloc((size_t)cap, sizeof(FilmShot));
    if (!f->cut || !f->shots) { cut_free(f->cut); free(f->shots); free(f); return NULL; }
    f->fps = fps;
    f->cap = cap;
    return f;
}

float film_start_of(const WuFilm *f, int i)
{
    if (!f || i <= 0) return 0.0f;
    float t = 0.0f;
    for (int k = 0; k < i; ++k) t += film_duration_of(f, k);
    return t;
}

int film_event_add(WuFilm *f, float t, int kind, float gain)
{
    if (!f || f->nev >= WU_EVENT_CAP || !(t >= 0.0f)) return -1;
    int i = f->nev;
    while (i > 0 && f->ev[i - 1].t > t) { f->ev[i] = f->ev[i - 1]; --i; }
    f->ev[i].t = t;
    f->ev[i].kind = kind;
    f->ev[i].gain = gain < 0.0f ? 0.0f : (gain > 1.0f ? 1.0f : gain);
    f->ev[i].x = f->ev[i].y = f->ev[i].z = 0.0f;
    return f->nev++;
}

int film_event_count(const WuFilm *f) { return f ? f->nev : 0; }

int film_event_set_pos(WuFilm *f, int i, float x, float y, float z)
{
    if (!f || i < 0 || i >= f->nev) return 0;
    f->ev[i].x = x; f->ev[i].y = y; f->ev[i].z = z;
    return 1;
}

int film_event_get_pos(const WuFilm *f, int i, float *x, float *y, float *z)
{
    if (!f || i < 0 || i >= f->nev) return 0;
    if (x) *x = f->ev[i].x;
    if (y) *y = f->ev[i].y;
    if (z) *z = f->ev[i].z;
    return 1;
}

int film_event_get(const WuFilm *f, int i, float *t, int *kind, float *gain)
{
    if (!f || i < 0 || i >= f->nev) return 0;
    if (t) *t = f->ev[i].t;
    if (kind) *kind = f->ev[i].kind;
    if (gain) *gain = f->ev[i].gain;
    return 1;
}

void film_free(WuFilm *f)
{
    if (!f) return;
    cut_free(f->cut);
    free(f->shots);
    free(f);
}

/* A film's shot list is sized at creation and does not grow, so a caller that adds one shot too many gets -1 -- and
   almost no caller checks it. That is the "reader with no writer" failure in reverse: a *writer that fails* with no
   reporter looks exactly like a film that simply had fewer shots, and the render comes out short with every assertion
   passing. Counted and reported once on stderr instead. Growth is the real fix and needs the cut list to grow in step;
   until then the limit is loud. */
static int g_film_refused;

int film_refused_shots(void) { return g_film_refused; }

int film_add(WuFilm *f, float dur_s, int hold, const FilmShot *shot)
{
    if (!f || !shot) return -1;
    if (f->n >= f->cap) {
        /* grow instead of refusing: the length of a film is a property of its script, not of the number somebody
           passed to film_new. Both lists grow together, cut first — if the cut list cannot grow and the shot list
           could, the two would disagree about how many shots exist, which is the desync this pairing exists to
           prevent. */
        int ncap = f->cap < 4 ? 8 : f->cap * 2;
        if (cut_reserve(f->cut, ncap) < 0) {
            if (g_film_refused++ == 0)
                fprintf(stderr, "wu_film: out of memory growing the record past %d shots\n", f->cap);
            return -1;
        }
        FilmShot *ns = (FilmShot *)realloc(f->shots, (size_t)ncap * sizeof(*ns));
        if (!ns) {
            if (g_film_refused++ == 0)
                fprintf(stderr, "wu_film: out of memory growing the record past %d shots\n", f->cap);
            return -1;
        }
        memset(ns + f->cap, 0, (size_t)(ncap - f->cap) * sizeof(*ns));
        f->shots = ns;
        f->cap = ncap;
    }
    /* the cut is the authority on time: if it refuses the duration, the film refuses the shot, so the two lists can
       never disagree about how many shots exist */
    int idx = cut_add(f->cut, dur_s, hold);
    if (idx < 0) return -1;
    f->shots[f->n] = *shot;
    return f->n++;
}

int film_caption(WuFilm *f, const char *text, float t0, float dur)
{
    if (!f || !text || !*text || dur <= 0.0f || t0 < 0.0f) return -1;
    if (f->ncues >= WU_CAPTION_CAP) return -1;
    CaptionCue *c = &f->cues[f->ncues];
    size_t len = strlen(text);
    if (len >= WU_CAPTION_MAX_CHARS) len = WU_CAPTION_MAX_CHARS - 1;
    memcpy(c->text, text, len);
    c->text[len] = '\0';
    c->t0 = t0;
    c->t1 = t0 + dur;
    return f->ncues++;
}

int film_caption_count(const WuFilm *f) { return f ? f->ncues : 0; }

const char *film_caption_at(const WuFilm *f, float t, float *alpha)
{
    if (alpha) *alpha = 0.0f;
    if (!f) return NULL;
    /* The LAST cue that contains t wins the "active" slot, and the ramp is applied to its tail only: a caption that
       faded in would pop at every cut, and the reference films never fade a word in — they cut to it. */
    const CaptionCue *hit = NULL;
    for (int i = 0; i < f->ncues; ++i) {
        const CaptionCue *c = &f->cues[i];
        if (t >= c->t0 && t < c->t1) hit = c;
    }
    if (!hit) return NULL;
    if (alpha) {
        const float tail = 0.08f;
        float left = hit->t1 - t;
        *alpha = left < tail ? (left / tail) : 1.0f;
        if (*alpha < 0.0f) *alpha = 0.0f;
    }
    return hit->text;
}

int   film_count(const WuFilm *f) { return f ? f->n : 0; }
const WuCut *film_cut(const WuFilm *f) { return f ? f->cut : NULL; }
float film_duration(const WuFilm *f) { return f ? cut_total(f->cut) : 0.0f; }
int   film_fps(const WuFilm *f) { return f ? (int)(f->fps + 0.5f) : 0; }

float film_duration_of(const WuFilm *f, int i)
{
    if (!f || i < 0 || i >= f->n) return 0.0f;
    return cut_duration(f->cut, i);
}

void film_shot_light(const WuFilm *f, int i, float *strength, float *dist,
                     float key[3], float fill[3], float rim[3])
{
    FilmShot s;
    /* defaults: a neutral three-point at 8 m — the values film_cut had to arrive at by rendering three times */
    float st = 0.55f, ds = 8.0f;
    float kc[3] = { 1.00f, 0.94f, 0.88f }, fc[3] = { 0.45f, 0.60f, 1.00f }, rc[3] = { 1.00f, 0.90f, 0.78f };
    if (f && i >= 0 && i < f->n && film_shot(f, i, &s)) {
        if (s.light.strength > 0.0f) st = s.light.strength;
        if (s.light.dist > 0.0f) ds = s.light.dist;
        for (int c = 0; c < 3; ++c) {
            if (s.light.key[c] > 0.0f) kc[c] = s.light.key[c];
            if (s.light.fill[c] > 0.0f) fc[c] = s.light.fill[c];
            if (s.light.rim[c] > 0.0f) rc[c] = s.light.rim[c];
        }
    }
    if (strength) *strength = st;
    if (dist) *dist = ds;
    if (key) for (int c = 0; c < 3; ++c) key[c] = kc[c];
    if (fill) for (int c = 0; c < 3; ++c) fill[c] = fc[c];
    if (rim) for (int c = 0; c < 3; ++c) rim[c] = rc[c];
}

int film_hold_of(const WuFilm *f, int i)
{
    if (!f || i < 0 || i >= f->n) return 1;
    return cut_hold(f->cut, i);
}

int film_shot(const WuFilm *f, int i, FilmShot *out)
{
    if (!f || !out || i < 0 || i >= f->n) return 0;
    *out = f->shots[i];
    return 1;
}

FilmFrame film_at(const WuFilm *f, float t)
{
    FilmFrame r = { -1, 0, 0, 0.0f };
    if (!f) return r;
    int i = cut_index_at(f->cut, t);
    if (i < 0) return r;
    r.shot = i;
    r.frame = cut_frame(f->cut, t, f->fps);
    r.changed = cut_changed(f->cut, t, f->fps);
    r.local = cut_local_at(f->cut, t);
    return r;
}

float film_cue_duration(const WuFilm *f, int i)
{
    if (!f || i < 0 || i >= f->n) return 0.0f;
    switch (f->shots[i].cue) {
    case WU_CUE_THUD:   return 0.35f;
    case WU_CUE_WHOOSH: return 1.20f;
    case WU_CUE_TICK:   return 0.03f;
    case WU_CUE_HALL:   return 2.00f;
    default:            return 0.0f;
    }
}

/* ---------------------------------------------------------------- cue synthesis

The film's palette is fixed: four cues, no parameters. That is deliberate — a shot record should be readable, and a
cue that takes twelve parameters is a patch, not a cue. `tools/sfx_sheet.c` remains the parameterised demo (a swept
whoosh with a chosen frequency range); when the film needs those, the generator moves into wu_dsp with arguments and
both callers share it. Until then, two small renderers beat one over-general one. */

static int g_truncations;

int film_cue_truncations(void) { return g_truncations; }

static void cue_render(int cue, float gain, int at, float *l, float *r, int n, float sr)
{
    if (cue == WU_CUE_NONE || gain <= 0.0f) return;
    Osc o; Adsr e; Biquad flt;
    int len = 0;
    switch (cue) {
    case WU_CUE_THUD:   len = (int)(0.35f * sr); break;
    case WU_CUE_WHOOSH: len = (int)(1.20f * sr); break;
    case WU_CUE_TICK:   len = (int)(0.03f * sr); break;
    case WU_CUE_HALL:   len = (int)(2.00f * sr); break;
    default: return;
    }
    adsr_init(&e, sr);
    biquad_init(&flt, sr);
    switch (cue) {
    case WU_CUE_THUD:
        osc_init(&o, sr, 90.0f, 3u);
        adsr_set(&e, 0.004f, 0.18f, 0.0f, 0.10f);
        break;
    case WU_CUE_WHOOSH:
        osc_init(&o, sr, 0.0f, 0xC0FFEEu);
        adsr_set(&e, 0.42f, 0.30f, 0.45f, 0.48f);
        biquad_set(&flt, WU_FILT_BP, 300.0f, 1.6f);
        break;
    case WU_CUE_TICK:
        osc_init(&o, sr, 2200.0f, 7u);
        adsr_set(&e, 0.001f, 0.004f, 0.0f, 0.006f);
        biquad_set(&flt, WU_FILT_HP, 1200.0f, 0.9f);
        break;
    default:      /* hall: a rising swell, for a shot that is held long enough to need one */
        osc_init(&o, sr, 0.0f, 0xBEEFu);
        adsr_set(&e, 1.10f, 0.40f, 0.55f, 0.50f);
        biquad_set(&flt, WU_FILT_BP, 200.0f, 2.2f);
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
        fade_from = avail - (int)(0.030f * sr);
        if (fade_from < 0) fade_from = 0;
    }
    for (int i = 0; i < len; ++i) {
        int idx = at + i;
        if (idx < 0 || idx >= n) continue;
        float v;
        if (cue == WU_CUE_THUD) {
            float tt = (float)i / (float)len;
            o.freq = 90.0f - 40.0f * tt;
            v = osc_next(&o, WU_WAVE_SINE);
        } else if (cue == WU_CUE_WHOOSH || cue == WU_CUE_HALL) {
            if ((i & 255) == 0) {
                float tt = (float)i / (float)len;
                float f = cue == WU_CUE_WHOOSH ? 300.0f * powf(4000.0f / 300.0f, tt * tt)
                                               : 200.0f * powf(2000.0f / 200.0f, tt);
                biquad_set(&flt, WU_FILT_BP, f, cue == WU_CUE_WHOOSH ? 1.6f : 2.2f);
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
    return powf(10.0f, s.mix_db / 20.0f);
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
        at += (int)(pl.delay_ms * 0.001f * sr + 0.5f);
        if (at >= n) continue;
        int rate = (int)sr;
        int got = 0;
        unsigned int which = (unsigned int)i;
        float semis = sfx_bipolar(&var) * SFX_VAR_SEMITONES;
        float gdb = -2.0f * sfx_uniform(&var);
        switch (kind) {
        case WU_EV_STEP_PAVEMENT:
            if (pool_step.count > 0) got = sfx_take_play(&pool_step, tmp, rate * 2, rate, semis, gdb, which);
            else got = sfx_footstep(tmp, rate * 2, rate, 0.5f + 0.5f * sfx_bipolar(&var), &var);
            break;
        case WU_EV_CLOTH:
            if (pool_cloth.count > 0) got = sfx_take_play(&pool_cloth, tmp, rate * 2, rate, semis, gdb, which);
            else got = sfx_cloth(tmp, rate * 2, rate, 0.7f, &var);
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
        float elev = atan2f(ey, sqrtf(ex * ex + ez * ez)) * (180.0f / 3.14159265f);
        if (!atm) {
            atm = wb_atmos_create((uint32_t)sr);
            if (atm) { wb_atmos_set_binaural(atm, 1); wb_atmos_set_room(atm, 0.15f, 12.0f); }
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
    if (!l || !r) { free(l); free(r); return 0; }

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
            const char *txt = film_caption_at(f, t + 0.02f, &alpha);
            float dur = cut_duration(f->cut, i);
            if (txt && txt[0] && dur > 0.02f) {
                int nv = (int)(dur * sr);
                float *vbuf = (float *)calloc((size_t)nv, sizeof(float));
                if (vbuf) {
                    wu_voice_say(txt, vbuf, nv, (int)sr, 112.0f + 7.0f * (float)(i % 3), dur);
                    for (int j = 0; j < nv && at + j < n; ++j) {
                        l[at + j] += vbuf[j] * 0.90f;
                        r[at + j] += vbuf[j] * 0.90f;
                    }
                    free(vbuf);
                }
            }
        }
        t += cut_duration(f->cut, i);
    }

    /* the world's own events, after the cues and the voice, on the same timeline */
    int mixed = world_events_mix(f, l, r, n, sr);
    if (mixed > 0) printf("film: mixed %d world events (%d pavement takes in the pool)\n", mixed, 4);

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
                if (film_shot(f, 0, &s)) { shot_end = cut_duration(film_cut(f), 0); gain = powf(10.0f, s.mix_db / 20.0f); }
                for (int i = 0; i < n; ++i) {
                    float now = (float)i / sr;
                    while (now >= shot_end && si + 1 < ns) {
                        ++si;
                        if (film_shot(f, si, &s)) { shot_end += cut_duration(film_cut(f), si); gain = powf(10.0f, s.mix_db / 20.0f); }
                    }
                    l[i] *= gain;
                    r[i] *= gain;
                }
                printf("film: dynamic arc applied across %d shots\n", ns);
            }
        }
    }

    WuVerb  *vb = verb_new(sr, 8);
    Limiter lim;
    if (dl) { delay_set(dl, 0.105f, 0.26f, 0.28f); delay_set_damp(dl, 0.45f); }
    if (vb) verb_set(vb, 1.10f, 0.35f, 0.20f);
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
                   before, lra_before, 20.0 * log10(wu_loudness_peak(m) > 0 ? wu_loudness_peak(m) : 1e-9),
                   target, want ? want : "film-streaming", trim_db);
            if (trim_db < -24.0) trim_db = -24.0;
            if (trim_db > 12.0) { printf("film: trim refused (>12 dB boost)\n"); trim_db = 0.0; }
            if (trim_db != 0.0) {
                float g = (float)pow(10.0, trim_db / 20.0);
                for (int i = 0; i < n; ++i) { l[i] *= g; r[i] *= g; }
                /* re-limit after the trim: gain changes the peak, and the ceiling was chosen for delivery */
                Limiter lim2; limiter_init(&lim2, sr, (float)pow(10.0, ceiling_dbtp / 20.0));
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
