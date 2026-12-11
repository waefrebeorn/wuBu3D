/* filmc — the film compiler. films/<name>.json in, tools/<name>_script.h out, in C11.
 *
 * This replaces tools/build_film.py's header stage and tools/filmcheck.py in one binary: the film is a document, the
 * header is a cache, and both the grammar gate and the emitted cache are compiled from the same parse. No interpreter,
 * no numpy, no import cost: the whole film compiles in a few milliseconds.
 *
 * What it does NOT do any more: speak. Speech needs a network client, and the one on this box is Python (edge_tts). The
 * builder therefore takes a words file (one word per line, "start end WORD") produced from the voice track, and if there
 * is none it splits every line at its midpoint. Everything downstream of the voice — shot table, captions, word table,
 * envelope, checks — is here.
 *
 * usage: filmc <film.json> <out.h> [--words words.txt] [--check] [--quiet]
 *
 * Exit status: 0 all checks pass, 1 a check failed, 2 the film could not be read.
 */
#include <ctype.h>

/* Envelope clock (must match the 60 Hz blocks envelope_from_wav produces) and
   the per-line token cap (token storage and its reader bound). */
#define FC_ENV_HZ 60.0
#define FC_MAXTOK 64
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifndef PI
#define PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------------ arena */




#include "filmc_priv.h"   /* shared types, JSON API, helpers: filmc_priv.h; the TU split the size gate forced */

static void check(Film *f, int *fails, const char *fmt, ...);


/* THE HUD PLATE IS 24 CHARACTERS WIDE, AND EVERY FILM'S LINES ARE 30-37. `toon_script_check.py` has documented the 24-char
   limit for as long as the gate has existed, and filmc kept emitting whole sentences into a track the plate then clipped:
   "THE SIGNAL'S BEEN RED MY WHOLE LIFE." rendered as "the signal's", "AND A RED LIGHT..." as "a red", "TONIGHT I..." as
   "night I". Measured on the finished masters of THE GREEN and NOT FOR ME, one frame sampled just after each of 18 and 16
   cuts. A caption split is standard practice -- the cue is broken at word boundaries to fit the safe area, and its share of
   the line's time follows its share of the characters. */


/* THE LINE TIMES COME FROM THE VOICE, NOT FROM A DISTRIBUTION. filmsay measured every line it spoke and wrote the
   result to lines.txt; filmc used to re-derive the same numbers from the total length and the word counts, which put
   each line a few hundred milliseconds off the audio. Word assignment then matched almost nothing -- the header came out
   with 3 words in a 154-word film -- and the renderer fell back to whole-line captions. Reading the manifest removes the
   guess: line start, duration and gap are the ones the synthesiser produced. */
/* ------------------------------------------------------------------ checks */
static void check(Film *f, int *fails, const char *fmt, ...)
{
    va_list ap;
    (void)f;
    va_start(ap, fmt);
    fprintf(stderr, "filmc: FAIL ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    (*fails)++;
}

/* the 13 deterministic rules from docs/research/STORY_GEN.md, the ones a checker can enforce */
static int is_function_word(const char *w)
{
    static const char *bad[] = { "the", "a", "an", "and", "or", "but", "of", "to", "in", "on", "at", "for", "with",
                                 "that", "my", "his", "her", "their", "its", "is", "was", "it", "i", "he", "she",
                                 "they", "we", "you", NULL };
    char low[64];
    size_t i = 0;
    for (; w[i] && i + 1 < sizeof low; ++i) low[i] = (char)tolower((unsigned char)w[i]);
    low[i] = 0;
    /* strip trailing punctuation so "the," is still caught */
    size_t n = strlen(low);
    while (n && (low[n-1] == ',' || low[n-1] == '.' || low[n-1] == '!' || low[n-1] == '?' || low[n-1] == ';')) low[--n] = 0;
    for (int k = 0; bad[k]; ++k) if (!strcmp(low, bad[k])) return 1;
    return 0;
}

static void run_checks(Film *f)
{
    int fails = 0;
    int dense = !strcmp(f->register_name, "dense");
    int label = !strcmp(f->register_name, "label");
    printf("filmc: %s [%s] %d lines", f->name, f->register_name, f->nbeats);
    if (!dense && !label && (f->nbeats < 9 || f->nbeats > 11))
        check(f, &fails, "sparse register wants 9-11 lines, found %d", f->nbeats);
    if (label && f->nbeats < 8)
        check(f, &fails, "label register wants at least 8 lines, found %d", f->nbeats);
    if (dense && f->nbeats < 14)
        check(f, &fails, "dense register wants at least 14 lines, found %d", f->nbeats);

    double silence = 0;
    for (int i = 0; i < f->nbeats; ++i) {
        Beat *b = &f->beats[i];
        int last = (i == f->nbeats - 1);
        int nw = count_words(b->line);
        if (label) {
            /* 1-4, not 1-3: the reference's cards are short but not uniform, and a card that has to be
               rewritten to fit an arbitrary ceiling stops being the word the shot needs. */
            if (nw < 1 || nw > 4)
                check(f, &fails, "label line %d has %d words (1-4): \"%s\"", i + 1, nw, b->line);
        } else if (nw < 4 || nw > (last ? 14 : 8))
            check(f, &fails, "line %d has %d words (4-8, last line 4-14): \"%s\"", i + 1, nw, b->line);
        if (i > 0 && !last && !label) {
            /* the last word of a line must not be a function word: a sentence that ends on "the" is a fragment */
            const char *s = b->line;
            const char *lastsp = NULL;
            for (const char *p = s; *p; ++p) if (*p == ' ') lastsp = p;
            if (lastsp && is_function_word(lastsp + 1))
                check(f, &fails, "line %d ends on a function word: \"%s\"", i + 1, b->line);
        }
        if (!dense && b->gap > 0) silence += b->gap;
        if (dense && b->gap > 0.7)
            check(f, &fails, "dense register allows gaps up to 0.7 s, line %d has %.2f s", i + 1, b->gap);
    }
    printf("  %s\n", fails ? "CHECKS FAILED" : "checks pass");
    f->fails = fails;
}

/* --------------------------------------------------------------- envelope */
/* THE ENVELOPE IS THE VOICE'S OWN LOUDNESS at 60 Hz: the renderer's mouth weight reads it, so a flat value makes every
   line mumble at the same rate. Reads a 16-bit PCM wav (any channel count, 24 or 48 kHz), mixes to mono and takes the RMS
   of each 1/60 s block. Returns a malloc'd array of env_n floats, or NULL if the file is unreadable. */

/* ------------------------------------------------------- words on the audio */
/* THE CAPTIONS ARE PLACED ON THE MEASURED ENVELOPE, INSIDE THE SPEECH.
   whisper does not give word onsets: it snaps words to the segment it decoded, and on the delivered mix it put "go out
   at" at 1.53 / 1.87 / 2.38 s while silencedetect and the RMS envelope both say the line's speech ENDS at 1.27 s and the
   next starts at 3.124 s. The mouth is driven by that same envelope, so the caption kept talking for 1.8 s after the mouth
   stopped -- two clocks in one film, which is exactly the complaint. Here the only clock is the voice: each line's words
   are laid out inside the span where the line is actually audible, weighted by how long each word takes to say. */
/* Rotate the eye about the look point by the shot's pan, so a subject can be composed inside the frame. A pan is not a
   translation: the rig stays where it is and the view turns. cam_at cannot do this because it builds the eye FROM the aim -
   moving look.x moves both and the subject holds its screen position, which is why three reframe attempts by look did nothing. */

static void place_words_on_audio(Film *f, const float *env, int nn)
{
    if (f->asr_clock) return;   /* measured word timings beat letter-proportion placement on a detected envelope */
    if (!env || nn < 10) return;
    const float thresh = 0.055f;
    char tok[FC_MAXTOK][64];
    for (int b = 0; b < f->nbeats; ++b) {
        Beat *be = &f->beats[b];
        int n = script_tokens(be->line ? be->line : "", tok, FC_MAXTOK);
        if (n <= 0) continue;
        double lo = be->t0, hi = (b + 1 < f->nbeats) ? f->beats[b + 1].t0 : f->seconds;
        if (hi <= lo + 0.05) hi = lo + 0.4;
        int a = (int)((lo - 0.25) * FC_ENV_HZ);
        int z = (int)((hi - 0.02) * FC_ENV_HZ);
        if (a < 0) a = 0;
        if (z > nn - 1) z = nn - 1;
        int first = -1, last = -1;
        for (int k = a; k <= z; ++k) if (env[k] > thresh) { if (first < 0) first = k; last = k; }
        double t0, t1;
        if (first >= 0) { t0 = first / FC_ENV_HZ; t1 = (last + 1) / FC_ENV_HZ; }
        else { t0 = lo; t1 = hi; }             /* no speech found: keep the synthesiser's slot */
        if (t1 - t0 < 0.18) t1 = t0 + 0.18;

        int wsum = 0;
        int wl[64];
        for (int k = 0; k < n; ++k) { wl[k] = (int)strlen(tok[k]) + 1; wsum += wl[k]; }
        double gap = (n > 1) ? 0.035 : 0.0;
        double usable = (t1 - t0) - gap * (n - 1);
        if (usable < 0.10) { usable = t1 - t0; gap = 0; }
        free(be->words);
        be->words = NULL;
        be->nwords = 0;
        double t = t0;
        for (int k = 0; k < n; ++k) {
            double d = usable * (double)wl[k] / (double)wsum;
            char up[64];
            uppercase_into(up, sizeof up, tok[k]);
            word_push(be, up, t - be->t0, t + d - be->t0);
            t += d + gap;
        }
    }
}

/* ------------------------------------------------------------------ layout */
static void timeline(Film *f, double voice_seconds)
{
    if (f->asr_clock) {
        /* measured words supplied: the beats already carry ASR times (load_words_file). The film ends at the measured
           voice length when given (last beat absorbs the tail), else at the last word's end. */
        if (voice_seconds > 0 && f->nbeats > 0) {
            Beat *lb = &f->beats[f->nbeats - 1];
            double d = voice_seconds - lb->t0;
            if (d > lb->dur) lb->dur = d;
            f->seconds = voice_seconds;
        } else if (f->nbeats > 0) {
            Beat *lb = &f->beats[f->nbeats - 1];
            f->seconds = lb->t0 + lb->dur;
        }
        return;
    }
    if (f->lines_loaded) {
        /* the manifest is the timeline; just take its end as the film's length */
        double end = 0;
        for (int i = 0; i < f->nbeats; ++i) {
            double e = f->beats[i].t0 + f->beats[i].dur + f->beats[i].gap;
            if (e > end) end = e;
        }
        f->seconds = end;
        return;
    }
    /* the voice length, if known, is distributed over the lines in proportion to their word counts; the gaps are the
       script's, unchanged. Without a measured length the estimate is words / words-per-second. */
    double total_words = 0;
    for (int i = 0; i < f->nbeats; ++i) total_words += count_words(f->beats[i].line);
    /* THE MEASURED LENGTH INCLUDES THE GAPS. It is the length of the voice track the builder muxes, which already has
       the script's silence in it, so the speech to distribute is that length minus the gaps -- adding the gaps back on
       top produced a 47.06 s film from a 38.81 s script and the shots no longer lined up with the audio. */
    double gap_total = 0;
    for (int i = 0; i < f->nbeats; ++i) gap_total += f->beats[i].gap;
    double speech = voice_seconds > 0 ? (voice_seconds - gap_total) : total_words / f->wps;
    if (speech < 1.0) speech = total_words / f->wps;
    double t = 0;
    for (int i = 0; i < f->nbeats; ++i) {
        Beat *b = &f->beats[i];
        b->t0 = t;
        b->dur = speech * (count_words(b->line) / total_words);
        t += b->dur + b->gap;
    }
    f->seconds = t;
}

void film_emit_header(Film *f, const char *out_path, const char *words_path);   /* filmc_emit.c */

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: filmc <film.json> <out.h> [--lines lines.txt] [--words words.txt] [--voice voice.wav] [--seconds n] [--check]\n");
        return 1;
    }
    Film *f = film_load(argv[1]);
    const char *words = NULL;
    double seconds = 0;
    int only_check = 0;
    for (int i = 3; i < argc; ++i) {
        if (!strcmp(argv[i], "--words") && i + 1 < argc) words = argv[++i];
        else if (!strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = atof(argv[++i]);
        else if (!strcmp(argv[i], "--voice") && i + 1 < argc) f->voice_wav = argv[++i];
        else if (!strcmp(argv[i], "--lines") && i + 1 < argc) {
            if (load_lines_file(f, argv[++i]) > 0) f->lines_loaded = 1;
        }
        else if (!strcmp(argv[i], "--check")) only_check = 1;
    }
    if (words) {
        int nw = load_words_file(f, words);
        /* the loader assigns text and time together; a second alignment here clobbered it */
        if (nw <= 0) fprintf(stderr, "filmc: warning: %s gave no words to any line\n", words);
    }
    timeline(f, seconds);
    /* one clock for the whole film: the words are placed on the measured envelope first, then the shots are built and
       their interior boundaries snapped to those same onsets. Placing the words after make_shots (as this did) left the
       cuts on whisper's segment clock and the captions on the voice's -- the two disagreed by up to 1.8 s inside a line. */
    if (f->voice_wav) {
        int en = (int)(f->seconds * FC_ENV_HZ) + 1, g2 = 0;
        float *ev = envelope_from_wav(f->voice_wav, en, &g2);
        if (ev) { place_words_on_audio(f, ev, g2); free(ev); }
    }
    make_shots(f);
    /* BAKE B'S YAW NOW, WHEN THE EYE IS REAL. The authored angle is degrees away from the direction of the lens, so the
       world angle is (where the camera stands, seen from him) plus that offset. Doing this inside the shot loop read an
       eye that the lens solver had not written yet -- (0,y,0) -- and turned 168 into 18. */
    for (int i = 0; i < f->nshots; ++i) {
        Shot *s = &f->shots[i];
        if (!s->pose_b) { s->byaw_deg = 0.0f; continue; }
        const float lyawb = atan2f(s->eye[0] - s->b2[0], s->eye[2] - s->b2[1]);
        s->byaw_deg = lyawb * 57.2957795f + s->byaw_auth;
        s->byaw1_deg = s->byaw1_auth ? lyawb * 57.2957795f + s->byaw1_auth : 0.0f;
        if (getenv("FILMC_YAWDBG"))
            fprintf(stderr, "yawbake shot %d: eye (%.2f,%.2f) b2 (%.2f,%.2f) lens-%.1f + auth %.1f = %.1f deg\n",
                    i, (double)s->eye[0], (double)s->eye[2], (double)s->b2[0], (double)s->b2[1],
                    (double)(lyawb * 57.2958), (double)s->byaw_auth, (double)s->byaw_deg);
    }
    run_checks(f);
    if (!only_check) film_emit_header(f, argv[2], words);
    return f->fails ? 1 : 0;
}
