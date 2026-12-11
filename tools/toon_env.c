/* toon_env -- the word-window and voice-envelope lookups, moved out of toon.c by the size gate. They read
   the script header tables (TOON_WORD / TOON_CARD / TOON_ENV) exactly as they did inside toon.c, so this
   TU is compiled with the same TOON_SCRIPT_FILE define as its host (it travels in TOONSRC). env_at takes
   const void *because the shot argument has been ignored since the absolute-time fix, and a typed
   ToonShot* here would force this header to include whichever script header defines the struct. */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../src/wu_film.h"      /* FilmSky: script headers name it in TOON_SKY (toon.c includes this first too) */
#ifndef TOON_SCRIPT_FILE
#define TOON_SCRIPT_FILE "toon_script.h"
#endif
#include TOON_SCRIPT_FILE

const char *film_word_window(int i)
{
    /* THE WORD TRACK IS THE FRAGMENT SOURCE. This is what actually reached the screen: the spoken word plus the next one
       whenever they were back to back, which is why "of us." appeared on a shot whose cue was NOBODY, and why two
       rewrites of the cue track left the frame byte-identical -- the cue track was never the one drawing. With
       WU_LABELS the label track owns the caption, so the word window stands down. */
#ifdef TOON_WORD_N
    static char buf[96];
    if (i < 0 || i >= TOON_WORD_N || !TOON_WORD[i].text) return NULL;
    snprintf(buf, sizeof buf, "%s", TOON_WORD[i].text);
    /* ONE WORD, AND IT IS THE WORD BEING SAID. The join below used to glue the next word on whenever the gap was under
       0.20 s, which is where "of us." and "here but" came from; and the hand-authored cue track, which is not tied to the
       audio at all, was allowed to replace it. Text on screen must be the spoken word at the moment it is spoken, so the
       window returns exactly one word and the cue track no longer draws. */
    return buf;
#else
    (void)i;
    return NULL;
#endif
}

/* THE CARD, UNJOINED. In card mode the entry IS the phrase, so `film_word_window`'s append-two-words rule would glue
   "RAIN" to "NOBODY *ELSE*" wherever the gap is under 0.20 s and the pair fits 20 characters. Card mode reads the entry
   as written. */
const char *film_card_at(float t)
{
#ifdef TOON_CARD_N
    for (int i = 0; i < TOON_CARD_N; ++i) {
        if (TOON_CARD[i].text && TOON_CARD[i].text[0] && t >= TOON_CARD[i].t0 && t < TOON_CARD[i].t1)
            return TOON_CARD[i].text;
    }
#endif
#ifdef TOON_WORD_N
    for (int i = 0; i < TOON_WORD_N; ++i) {
        if (TOON_WORD[i].text && TOON_WORD[i].text[0] && t >= TOON_WORD[i].t0 && t < TOON_WORD[i].t1)
            return TOON_WORD[i].text;
    }
#endif
    (void)t;
    return NULL;
}

const char *film_word_at(float t)
{
#ifdef TOON_WORD_N
    /* A WORD HOLDS UNTIL THE NEXT ONE STARTS. The word track is one entry per spoken word with a short gap between them,
       and a lookup that returns nothing in that gap blinks the caption off for two or three frames between every word --
       at 39.3 s the last line's blank fell on a sampled frame and the gate read it as a missing caption. The lane keeps
       a word on screen until the next word begins, so the gap belongs to the word before it. */
    for (int i = 0; i < TOON_WORD_N; ++i) {
        if (TOON_WORD[i].text && TOON_WORD[i].text[0] && t >= TOON_WORD[i].t0 && t < TOON_WORD[i].t1)
            return film_word_window(i);
        /* BUT ONLY ACROSS A SHORT GAP, NOT ACROSS A SILENCE. Holding a word until the next one starts is right between
           words (35-50 ms) and wrong across the 1.8 s pause after a line, where it left "nine" on screen for the whole
           pause while the mouth was shut -- the caption and the audio visibly on two clocks. The hold is capped at 0.16 s. */
        if (TOON_WORD[i].text && TOON_WORD[i].text[0] && t >= TOON_WORD[i].t1
            && t < TOON_WORD[i].t1 + 0.16f
            && (i + 1 >= TOON_WORD_N || t < TOON_WORD[i + 1].t0))
            return film_word_window(i);
    }
#else
    (void)t;
    (void)film_word_window;      /* a film with no word track compiles the lane out; this keeps the definition used */
#endif
    return NULL;
}

/* VISEME FROM THE WORD TRACK (GAPS E: mouth is an envelope, not phonemes). Preston Blair classes from the
   current word's letters: the letter under the playhead (proportional within the word span, vowels weighted
   double) blended into the next letter, so the mouth anticipates instead of snapping. Jaw is a target the
   draw multiplies by sqrt(envelope) -- silence (no word, or env ~ 0) still closes the mouth. No word track
   compiles to neutral (jaw 1, round 0, wide 0): the old envelope-only mouth, bit-identical. */
static void viseme_class(const char *w, int i, float *jaw, float *round, float *wide)
{
    char c = w[i] ? w[i] : '\0';
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    char n = w[i + 1] ? w[i + 1] : '\0';
    if (n >= 'A' && n <= 'Z') n = (char)(n - 'A' + 'a');
    *jaw = 0.30f; *round = 0.0f; *wide = 0.15f;                    /* B: slightly open (k s t d n ...) */
    if (c == 'o' && (n == 'o' || n == 'u')) { *jaw = 0.35f; *round = 0.70f; *wide = 0.10f; return; }  /* F pucker */
    if ((c == 'e' && (n == 'e' || n == 'a')) || (c == 'i' && n == 'e')) { *jaw = 0.40f; *wide = 0.80f; return; } /* H ee */
    if (c == 'a' && (n == 'w' || n == 'u')) { *jaw = 0.85f; *wide = 0.20f; return; }                    /* D aw */
    if (c == 'a') { *jaw = 0.85f; *wide = 0.20f; return; }                                              /* D */
    if (c == 'e') { *jaw = 0.60f; *wide = 0.40f; return; }                                              /* C */
    if (c == 'i' || c == 'y') { *jaw = 0.40f; *wide = 0.85f; return; }                                  /* H */
    if (c == 'o') { *jaw = 0.45f; *round = 0.55f; *wide = 0.10f; return; }                              /* E */
    if (c == 'u') { *jaw = 0.45f; *round = 0.40f; *wide = 0.15f; return; }                              /* E */
    if (c == 'm' || c == 'b' || c == 'p') { *jaw = 0.06f; *wide = 0.0f; return; }                       /* A closed */
    if (c == 'f' || c == 'v') { *jaw = 0.22f; *wide = 0.45f; return; }                                  /* G teeth */
    if (c == 'w') { *jaw = 0.30f; *round = 0.65f; *wide = 0.05f; return; }                              /* F */
}

void film_viseme_at(float t, float *jaw, float *round, float *wide)
{
    *jaw = 1.0f; *round = 0.0f; *wide = 0.0f;
#ifdef TOON_WORD_N
    for (int i = 0; i < TOON_WORD_N; ++i) {
        if (!TOON_WORD[i].text || !TOON_WORD[i].text[0]) continue;
        if (t < TOON_WORD[i].t0 || t >= TOON_WORD[i].t1) continue;
        const char *w = TOON_WORD[i].text;
        int len = 0;
        while (w[len]) ++len;
        float span = TOON_WORD[i].t1 - TOON_WORD[i].t0;
        if (span <= 0.0f || len == 0) { *jaw = 0.30f; return; }
        /* proportional letter position: vowels carry double weight (they are the loud, long part of a word) */
        float pos = (t - TOON_WORD[i].t0) / span;
        float acc = 0.0f, tot = 0.0f;
        for (int j = 0; j < len; ++j) {
            char c = w[j];
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            tot += (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y') ? 2.0f : 1.0f;
        }
        float at = pos * tot;
        int li = len - 1;
        for (int j = 0; j < len; ++j) {
            char c = w[j];
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            float wt = (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y') ? 2.0f : 1.0f;
            if (at < acc + wt) { li = j; break; }
            acc += wt;
        }
        float j0, r0, w0, j1, r1, w1;
        viseme_class(w, li, &j0, &r0, &w0);
        if (li + 1 < len) {
            viseme_class(w, li + 1, &j1, &r1, &w1);
            char c = w[li];
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            float wt = (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y') ? 2.0f : 1.0f;
            float f = (at - acc) / wt;
            if (f < 0.0f) f = 0.0f;
            if (f > 1.0f) f = 1.0f;
            *jaw = j0 + (j1 - j0) * f; *round = r0 + (r1 - r0) * f; *wide = w0 + (w1 - w0) * f;
        } else { *jaw = j0; *round = r0; *wide = w0; }
        return;
    }
    *jaw = 0.0f;   /* between words: closed (X), the envelope does the rest */
#endif
}/* after the script header: this one needs ToonShot and, where the table has one, its `want` class */

static int g_env_probe = -1;
/* THE STAND-IN VOICE. Half-sine syllables at 4.6 Hz so the mouth opens and closes rather than blinking on and off. */
float toon_syllable(float t)
{
    float p = t * 4.6f;
    float f = p - floorf(p);
    if (f >= 0.62f) return 0.0f;
    return sinf(3.14159265f * (f / 0.62f));
}

/* ENVELOPE FOLLOWER (stateless pure function of t; iterating past steps keeps any frame reproducible from any
   start frame -- det-safe). The raw term (caption window x 4.6 Hz syllable gate) is 0/full at syllable rate:
   driving jaw, arm gesture, bob and anticipation with it made the talker flap -- hand teleporting every 2 frames,
   mouth snapping shut mid-word (measured contact sheets, twobit f132-143). Attack <=0.30/step, release x0.80/step
   (~5-frame tail) locks the jaw/gesture through syllable gaps; motion becomes phrase-rate. WU_ENVRAW=1 = old raw. */
static float env_raw_at(const void *fl, float t)
{
    float al = 0.0f;
    const char *cap = film_caption_at((const WuFilm *)fl, t, &al);
    return (cap && cap[0] && al > 0.0f) ? 0.85f * al * toon_syllable(t) : 0.0f;
}
float env_smooth_at(const void *fl, float t)
{
    if (getenv("WU_ENVRAW")) return env_raw_at(fl, t);
    float s = env_raw_at(fl, t - 12.0f / 30.0f);
    for (int k = 11; k >= 0; k--) {
        float r = env_raw_at(fl, t - (float)k / 30.0f);
        if (r > s) { float d = r - s; s += d < 0.30f ? d : 0.30f; }
        else { float rel = s * 0.80f; s = r > rel ? r : rel; }
    }
    return s;
}
/* JAW follower: same shape over the viseme track (its own steps are phoneme-rate pops). */
float jaw_smooth_at(float t)
{
    if (getenv("WU_ENVRAW")) { float j, r, w; film_viseme_at(t, &j, &r, &w); return j; }
    float tj, tr, tw;
    film_viseme_at(t - 10.0f / 30.0f, &tj, &tr, &tw);
    float s = tj;
    for (int k = 9; k >= 0; k--) {
        film_viseme_at(t - (float)k / 30.0f, &tj, &tr, &tw);
        if (tj > s) { float d = tj - s; s += d < 0.13f ? d : 0.13f; }
        else { float rel = s * 0.84f; s = tj > rel ? tj : rel; }
    }
    return s;
}

float env_at(const void *sh, float t_abs)
{
    if (g_env_probe < 0 && getenv("WU_ENVDBG")) {
        g_env_probe = 1;
        fprintf(stderr, "envprobe: N=%d first=%d samples: %.3f %.3f %.3f %.3f\n",
                (int)(sizeof(TOON_ENV) / sizeof(TOON_ENV[0])),
#ifdef TOON_ENV_N
                (int)TOON_ENV_N,
#else
                -1,
#endif
                (double)TOON_ENV[0], (double)TOON_ENV[1], (double)TOON_ENV[2], (double)TOON_ENV[3]);
    }
    /* ABSOLUTE TIME: the table is the whole film at 60 Hz. Indexed by (local - line_t0) it read a different part of the
       film on every shot -- voice correlation 0.031, 150 of 306 silent frames with an open mouth (tools/audio_rms.c). */
    (void)sh;
    int n = (int)(sizeof(TOON_ENV) / sizeof(TOON_ENV[0]));
    int k = (int)(t_abs * (float)TOON_ENV_RATE);
    if (k < 0 || k >= n) return toon_syllable(t_abs);
    {
        float v = TOON_ENV[k];
        /* THE TABLE IS A CUE TRACK, AND THE CUE TRACK IS SILENT. env.wav measures -91 dB, so every value in TOON_ENV is
           zero and the mouth sat shut on 150 of 306 talking frames (tools/audio_rms.c had already measured the
           correlation at 0.031). Until there is a voice to read, the envelope is synthesised from the clock: 4.6
           syllables a second, 62% open duty, shaped by a half sine so the mouth opens and closes instead of switching.
           It is gated by the shot's talker flag at the call site, so a silent shot still has a shut mouth - the shape is
           a stand-in for a voice, not a substitute for the document. */
        if (v < 0.02f) v = toon_syllable(t_abs);
        return v;
    }
}

/* PHASE TIMER. gprof on this binary has twice named a function for time that belonged to inlined code next to
   it (a stale gmon.out, and an audio mixer that film10 never calls). These are wall-clock numbers taken inside the
   frame, so they cannot be attributed to the wrong symbol: WU_PROF=1 ./film10 ... prints one line per frame. */
double wu_now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9; }
