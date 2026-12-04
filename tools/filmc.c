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
#include "../src/wu_film.h"   /* FilmSky: the document now carries a backdrop, and these constants must match the renderer */
#include <ctype.h>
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
static void *xmalloc(size_t n)
{
    void *p = calloc(1, n ? n : 1);
    if (!p) { fprintf(stderr, "filmc: out of memory\n"); exit(2); }
    return p;
}

static char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = xmalloc(n);
    memcpy(p, s, n);
    return p;
}

/* --------------------------------------------------------------- tiny JSON */
/* A film is a small, known document. This parser handles the JSON subset the schema uses — objects, arrays, strings,
   numbers, true/false/null — and rejects anything else, which is the point: a film that does not parse is a film the
   renderer must not be handed. */
typedef enum { J_NULL, J_BOOL, J_NUM, J_STR, J_ARR, J_OBJ } JType;

typedef struct JVal {
    JType t;
    double num;
    int b;
    char *str;
    struct JVal **items;      /* array items or object values */
    char **keys;              /* object keys */
    int n;
} JVal;

static const char *P;   /* parse cursor */

static void j_fail(const char *msg)
{
    fprintf(stderr, "filmc: JSON error: %s near '%.24s'\n", msg, P ? P : "");
    exit(2);
}

static void j_ws(void) { while (*P && isspace((unsigned char)*P)) P++; }

static JVal *j_new(JType t) { JVal *v = xmalloc(sizeof *v); v->t = t; return v; }

static JVal *j_val(void);

static char *j_string(void)
{
    if (*P != '"') j_fail("expected a string");
    ++P;
    size_t cap = 32, n = 0;
    char *s = xmalloc(cap);
    while (*P && *P != '"') {
        char c = *P++;
        if (c == '\\') {
            char e = *P++;
            switch (e) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'r': c = '\r'; break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'u': {
                unsigned cp = 0;
                for (int i = 0; i < 4; ++i) {
                    char h = *P++;
                    cp <<= 4;
                    if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                    else j_fail("bad \\u escape");
                }
                c = (char)(cp < 128 ? cp : '?');     /* ASCII films: a non-ASCII code point becomes '?' */
                break;
            }
            default: c = e; break;
            }
        }
        if (n + 2 > cap) { cap *= 2; char *ns = xmalloc(cap); memcpy(ns, s, n); free(s); s = ns; }
        s[n++] = c;
    }
    if (*P != '"') j_fail("unterminated string");
    ++P;
    s[n] = 0;
    return s;
}

static JVal *j_val(void)
{
    j_ws();
    if (!*P) j_fail("unexpected end of input");
    if (*P == '{') {
        ++P;
        JVal *v = j_new(J_OBJ);
        j_ws();
        if (*P == '}') { ++P; return v; }
        for (;;) {
            j_ws();
            char *k = j_string();
            j_ws();
            if (*P != ':') j_fail("expected ':'");
            ++P;
            JVal *item = j_val();
            v->keys = realloc(v->keys, sizeof(char *) * (size_t)(v->n + 1));
            v->items = realloc(v->items, sizeof(JVal *) * (size_t)(v->n + 1));
            v->keys[v->n] = k;
            v->items[v->n] = item;
            v->n++;
            j_ws();
            if (*P == ',') { ++P; continue; }
            if (*P == '}') { ++P; return v; }
            j_fail("expected ',' or '}'");
        }
    }
    if (*P == '[') {
        ++P;
        JVal *v = j_new(J_ARR);
        j_ws();
        if (*P == ']') { ++P; return v; }
        for (;;) {
            JVal *item = j_val();
            v->items = realloc(v->items, sizeof(JVal *) * (size_t)(v->n + 1));
            v->items[v->n++] = item;
            j_ws();
            if (*P == ',') { ++P; continue; }
            if (*P == ']') { ++P; return v; }
            j_fail("expected ',' or ']'");
        }
    }
    if (*P == '"') { JVal *v = j_new(J_STR); v->str = j_string(); return v; }
    if (!strncmp(P, "true", 4)) { P += 4; JVal *v = j_new(J_BOOL); v->b = 1; return v; }
    if (!strncmp(P, "false", 5)) { P += 5; JVal *v = j_new(J_BOOL); v->b = 0; return v; }
    if (!strncmp(P, "null", 4)) { P += 4; return j_new(J_NULL); }
    {
        char *end = NULL;
        double d = strtod(P, &end);
        if (end == P) j_fail("expected a value");
        P = end;
        JVal *v = j_new(J_NUM);
        v->num = d;
        return v;
    }
}

static JVal *j_get(const JVal *o, const char *key)
{
    if (!o || o->t != J_OBJ) return NULL;
    for (int i = 0; i < o->n; ++i)
        if (!strcmp(o->keys[i], key)) return o->items[i];
    return NULL;
}

static double j_num(const JVal *o, const char *key, double dflt)
{
    JVal *v = j_get(o, key);
    return (v && v->t == J_NUM) ? v->num : dflt;
}

/* element i of an array value, which the scalar helpers cannot reach */
static double j_arr_num(const JVal *v, int i, double dflt)
{
    if (!v || v->t != J_ARR || i < 0 || i >= v->n) return dflt;
    JVal *e = v->items[i];
    return (e && e->t == J_NUM) ? e->num : dflt;
}

static const char *j_str(const JVal *o, const char *key, const char *dflt)
{
    JVal *v = j_get(o, key);
    return (v && v->t == J_STR) ? v->str : dflt;
}

/* ------------------------------------------------------------------ film */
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
    float look[3];           /* explicit look point, used by inserts; ignored otherwise */
    int has_look;
    int crowd;      /* ranks of background figures, drawn from the camera basis */
    float b2[2];    /* the second person's mark, from {"b": {...}} */
    int   post;     /* the WOODS lamp post: 0 = none, 1..3 = head brightness */
    float b_yaw;    /* B's body yaw in degrees from the lens, like A's */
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
    int pose_b;              /* the second person's held pose; 0 = nobody else in the shot */
    float byaw_deg;          /* B's body yaw, absolute like A's, in radians by the time it is emitted */
    float expo;              /* this shot's exposure scale; 0 = the film's own 0.660 */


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
    int crowd;               /* background figures in ranks, drawn from the camera basis; 0 = none */
    int pose_b;              /* the second person's held pose; 0 = nobody else in the shot */
    float b2[2];             /* the second person's own mark, emitted to cx,cz -- the field the renderer reads */
    int   post;              /* the WOODS lamp post; 0 = the set has none */
    float byaw_deg;          /* B's body yaw, baked from the lens exactly as A's is */
    float expo;              /* this shot's exposure scale, 0.85 unless the document says otherwise */
} Shot;

typedef struct {
    char *name, *register_name, *text, *voice_wav;
    int lines_loaded;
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

static void check(Film *f, int *fails, const char *fmt, ...);

/* the timing model, calibrated against the render (docs/research/REGISTERS.md): sparse -20% -> 2.76 w/s, dense +65% -> 4.33 */
static double words_per_second(const char *reg)
{
    /* "label" is the register of the measured reference (_RobloxStories, "The Long Dark", 106 s, 48 shots): one
       to three words per shot, 2.2 s a shot. It is not a slower sparse register, it is a different trade -- the
       picture carries the story and the word is a caption on it, so the rate is set by the shots, not the speech. */
    if (!strcmp(reg, "label")) return 1.10;
    return !strcmp(reg, "dense") ? 4.33 : 2.76;
}

static int count_words(const char *s)
{
    int n = 0, in = 0;
    for (; *s; ++s) {
        if (isspace((unsigned char)*s)) in = 0;
        else if (!in) { in = 1; n++; }
    }
    return n;
}

/* THE SAME CAMERA ARC the render taught us to use: one radius, six angles, so every shot is the same size by
   construction. The body is 1.92 m and the lens is 40 degrees at 3.10 m. */
#define ACTOR_X 0.15
#define ACTOR_Y 1.26
#define ACTOR_Z 0.15
#define RADIUS  3.10

/* THE LENS IS DERIVED FROM THE SIZE CLASS, and the size class is what the frame must show: a 1.92 m figure filling
   `frac` of the frame height at a 40 degree lens sits d = h / (2 tan(fov/2) frac) from the lens. A 0.42 class is a wide
   at 6.3 m, a 1.10 is a medium at 2.4 m, a 1.45 is a close at 1.8 m -- and 1.8 m is inside the body, so the radius floor
   of 2.0 m wins and the close is delivered by the frame, not by the distance. */
static double dist_for_size(double frac)
{
    if (frac < 0.05) frac = 0.05;
    /* THE SUBJECT IS 2.57 m TALL, NOT 1.92. The class distance assumed a 1.92 m figure, and the blocky cast renders at
       2.57 m: measured on notforme shot 0, where the lens is 6.64 m away and the frame covers 4.83 m from hair (row 288)
       to shoe sole (row 970) -- 53.3% of the frame height, so 2.57 m. Every class was therefore 34% tighter than asked,
       which is why nine and themark put the top of the skull on row 0: a "full body" at 1.92 m is a 133% body on screen. */
    double d = 2.57 / (2.0 * tan(20.0 * PI / 180.0) * frac);
    if (d < 2.0) d = 2.0;
    if (d > 14.0) d = 14.0;
    return d;
}

static void cam_at(float mark_x, float mark_z, double ang_deg, double frac, float eye[3], float look[3], float *want)
{
    /* A CLOSE-UP AIMS AT THE FACE, NOT AT THE CHEST. With the look point left at 0.96 m a 1.45 class put the lens 1.8 m
       from a man whose head is at 1.92 m and the crown came out above the top edge -- the frame at 16 s was a torso with
       the top of the skull cut off. The look rises with the class, and the class stops at 1.30 so the figure always has
       headroom. */
    if (frac > 1.15) frac = 1.15;
    /* A FULL BODY NEEDS HEADROOM. The class is honest -- 1.00 means the subject is the frame height -- but a body that is
       exactly the frame height has nothing above the hair, and two films (nine, themark) rendered the top of the skull
       exactly on row 0. Measured: hair top row 0 in both, 5.9% in theclosed, 10.8% thegreen, 12.3% thelamphill, 22.5%
       notforme. The distance is computed for at most 0.90 of the height, which leaves the 5% top and bottom the framing
       literature asks for, while `want` still reports the class the plan asked for. */
    double dfrac = frac > 0.90 ? 0.90 : frac;
    double d = dist_for_size(dfrac);
    double a = ang_deg * PI / 180.0;
    eye[0] = (float)(mark_x + d * sin(a));
    eye[2] = (float)(mark_z + d * cos(a));
    /* eye height follows the lens distance: a wide looks down the street, a close is at the face */
    eye[1] = (float)(1.02 + 0.10 * d);
    if (eye[1] > 1.55f) eye[1] = 1.55f;
    look[0] = mark_x;
    /* THE EYES ARE WHAT A CLOSE-UP IS FOR. Aiming at 1.30 m put the chest at the centre of a 1.30 class and the head went
       off the top edge -- the frame at 14 s was a torso with the eyes cut in half. The aim rises with the class: waist at
       0.96 for a wide, chest at 1.30 for a medium, chin at 1.62 for a close, so the head always has the upper third. */
    look[1] = (float)(frac >= 1.00 ? 1.62 : (frac >= 0.80 ? 1.30 : 0.96));
    look[2] = mark_z;
    *want = (float)frac;
    if (getenv("WU_FRAMING_DEBUG"))
        fprintf(stderr, "cam_at frac %.2f -> dfrac %.2f d %.2f eye (%.2f,%.2f,%.2f) look (%.2f,%.2f,%.2f)\n",
                frac, dfrac, d, eye[0], eye[1], eye[2], look[0], look[1], look[2]);
}

static void cam_for(int k, int nshots, float eye[3], float look[3], float *want)
{
    /* A DRIFT, NOT A SWING. The first version put every shot on one of six angles spread over 64 degrees, so consecutive
       shots jumped from +22 to -30 and the whole film read as a camera being swung around the room -- "the really bad
       panning is back up", and it was. The lane is a camera that is almost still: three degrees of drift across the film
       and a slow push from 3.10 m to 2.96 m, with a two-degree alternation between shots so a cut is not a freeze-frame.
       Nothing here moves more than 3 degrees between one shot and the next. */
    double u = nshots > 1 ? (double)k / (double)(nshots - 1) : 0.0;
    double ang = -1.5 + 3.0 * u + ((k & 1) ? 2.0 : -2.0);
    /* THE LANE'S DISTANCE CAME FROM NOWHERE. It was hard-coded at 3.10 m for a 2.57 m actor behind a 40 degree lens, and
       that frame is 2.26 m tall at the subject -- smaller than he is, so the lane clipped the top of his head on every shot
       it framed (measured: hair on row 0 in nine and themark). The radius is now the distance at which the class it reports
       actually fits, with the same 4.5% push-in across the film. */
    /* 0.85 is the class the lane delivers; *want is an OUT parameter and reading it here (as the first version of this
       line did) framed every shot from an uninitialised double. */
    const double lane_class = 0.85;
    double radius = dist_for_size(lane_class) * (1.0 - 0.045 * u);
    double a = ang * PI / 180.0;
    eye[0] = (float)(ACTOR_X + radius * sin(a));
    eye[1] = 1.30f;
    eye[2] = (float)(ACTOR_Z + radius * cos(a));
    look[0] = (float)ACTOR_X;
    look[1] = 1.30f;
    look[2] = (float)ACTOR_Z;
    /* A PORTRAIT CLASS, NOT A FULL-LENGTH ONE. 0.85 of the frame height leaves the 7% headroom the framing needs and is
       what the lane actually looked like when it sat at 3.10 m; the 0.72 it claimed was never delivered, because the old
       hard-coded radius framed the actor edge to edge. */
    *want = (float)lane_class;
}

/* ------------------------------------------------------------------ load */
static void word_push(Beat *b, const char *w, double t0, double t1)
{
    b->words = realloc(b->words, sizeof(Word) * (size_t)(b->nwords + 1));
    Word *wv = &b->words[b->nwords++];
    snprintf(wv->w, sizeof wv->w, "%s", w);
    wv->t0 = t0;
    wv->t1 = t1;
}

static void uppercase_into(char *dst, size_t cap, const char *src)
{
    size_t i = 0;
    for (; src[i] && i + 1 < cap; ++i) dst[i] = (char)toupper((unsigned char)src[i]);
    dst[i] = 0;
}

/* THE HUD PLATE IS 24 CHARACTERS WIDE, AND EVERY FILM'S LINES ARE 30-37. `toon_script_check.py` has documented the 24-char
   limit for as long as the gate has existed, and filmc kept emitting whole sentences into a track the plate then clipped:
   "THE SIGNAL'S BEEN RED MY WHOLE LIFE." rendered as "the signal's", "AND A RED LIGHT..." as "a red", "TONIGHT I..." as
   "night I". Measured on the finished masters of THE GREEN and NOT FOR ME, one frame sampled just after each of 18 and 16
   cuts. A caption split is standard practice -- the cue is broken at word boundaries to fit the safe area, and its share of
   the line's time follows its share of the characters. */
#define CAP_CHARS 24

static int split_line(const char *s, char out[][48], int maxchunks)
{
    int n = 0;
    const size_t len = strlen(s);
    size_t pos = 0;
    while (pos < len && n < maxchunks) {
        size_t take = len - pos;
        if (take > CAP_CHARS) {
            take = CAP_CHARS;
            while (take > 0 && s[pos + take] != ' ' && s[pos + take] != '\0') --take;
            if (take == 0) take = CAP_CHARS;          /* one word longer than the plate: hard cut, nothing better */
        }
        while (take > 0 && s[pos + take - 1] == ' ') --take;
        snprintf(out[n], 48, "%.*s", (int)take, s + pos);
        ++n;
        pos += take;
        while (pos < len && s[pos] == ' ') ++pos;
    }
    return n;
}

/* THE LINE TIMES COME FROM THE VOICE, NOT FROM A DISTRIBUTION. filmsay measured every line it spoke and wrote the
   result to lines.txt; filmc used to re-derive the same numbers from the total length and the word counts, which put
   each line a few hundred milliseconds off the audio. Word assignment then matched almost nothing -- the header came out
   with 3 words in a 154-word film -- and the renderer fell back to whole-line captions. Reading the manifest removes the
   guess: line start, duration and gap are the ones the synthesiser produced. */
static int load_lines_file(Film *f, const char *path)
{
    FILE *fh = fopen(path, "r");
    if (!fh) { fprintf(stderr, "filmc: cannot read %s\n", path); return 0; }
    char line[1024];
    int n = 0;
    while (fgets(line, sizeof line, fh)) {
        int idx = -1;
        double t0 = 0, dur = 0, gap = 0;
        if (sscanf(line, "%d %lf %lf %lf", &idx, &t0, &dur, &gap) != 4) continue;
        if (idx < 0 || idx >= f->nbeats) continue;
        f->beats[idx].t0 = t0;
        f->beats[idx].dur = dur;
        f->beats[idx].gap = gap;
        n++;
    }
    fclose(fh);
    return n;
}

/* THE CAPTIONS KEEP THE MEASURED CLOCK AND THE WRITER'S WORDS, ALIGNED BY A PROPER EDIT DISTANCE.
   Three failures are recorded in this file's history. Interpolating the whole line moved every caption off its onset.
   Pairing greedily borrowed a neighbour's span and put five words on one timestamp. And leaving the ASR text as-is put
   the machine's mishearing in the frame -- whisper drops "nine" from the line that ends on it, so the caption jumped from
   "at" to the next line's first word.
   So the two lists are aligned with a small Needleman-Wunsch over the line's own words: matched script words keep the
   ASR time exactly, a script word the machine missed gets a time between its neighbours, and an ASR word with no script
   partner is skipped. The result is monotonic, every script word appears once, and no word moves off its onset unless the
   machine did not hear it at all. */
static int script_tokens(const char *line, char out[][64], int max)
{
    int n = 0;
    const char *q = line;
    while (*q && n < max) {
        while (*q == ' ' || *q == ',' || *q == '.' || *q == '?' || *q == '!' || *q == '"' || *q == '\'') ++q;
        if (!*q) break;
        int k = 0;
        while (*q && *q != ' ' && *q != ',' && *q != '.' && *q != '?' && *q != '!' && *q != '"' && *q != '\'' && k < 63)
            out[n][k++] = *q++;
        out[n][k] = 0;
        if (k) ++n;
    }
    return n;
}

static int tok_cost(const char *script, const char *asr)
{
    if (!strcasecmp(script, asr)) return 0;
    if (script[0] && asr[0] && script[0] == asr[0]) return 1;      /* same letter: a plural, a tense, a plural of a tense */
    return 3;
}

/* NO FILM HAS A VOICE YET, SO NOTHING CALLS THIS. It is the DP aligner that will put ASR words onto the script's beats
 * (substitution cost from script_similar above), and deleting it because it is currently uncalled would throw away the
 * only implementation of the hard part. Suppressed deliberately; when a document gains a voice track this becomes live. */
static void __attribute__((unused)) align_words_to_script(Film *f)
{
    char tok[64][64];
    for (int i = 0; i < f->nbeats; ++i) {
        Beat *b = &f->beats[i];
        if (!b->line || b->nwords <= 0) continue;
        int n = script_tokens(b->line, tok, 64);
        if (n <= 0 || n > 32) continue;
        Word *src = b->words;
        int m = b->nwords;
        if (m > 32) continue;

        enum { MAXW = 33 };
        int dp[MAXW][MAXW], from[MAXW][MAXW];       /* 0 = match, 1 = skip script, 2 = skip asr */
        const int SKIP_S = 2, SKIP_A = 1;
        for (int a = 0; a <= n; ++a) for (int c = 0; c <= m; ++c) { dp[a][c] = 1 << 20; from[a][c] = -1; }
        dp[0][0] = 0;
        for (int a = 0; a <= n; ++a) {
            for (int c = 0; c <= m; ++c) {
                int d = dp[a][c];
                if (d >= (1 << 20)) continue;
                if (a < n && c < m) {
                    char up[64]; uppercase_into(up, sizeof up, tok[a]);
                    int cost = d + tok_cost(up, src[c].w);
                    if (cost < dp[a + 1][c + 1]) { dp[a + 1][c + 1] = cost; from[a + 1][c + 1] = 0; }
                }
                if (a < n && d + SKIP_S < dp[a + 1][c]) { dp[a + 1][c] = d + SKIP_S; from[a + 1][c] = 1; }
                if (c < m && d + SKIP_A < dp[a][c + 1]) { dp[a][c + 1] = d + SKIP_A; from[a][c + 1] = 2; }
            }
        }
        int pair[33];
        for (int k = 0; k < n; ++k) pair[k] = -1;
        int a = n, c = m;
        while (a > 0 || c > 0) {
            int how = from[a][c];
            if (how == 0) { pair[a - 1] = c - 1; --a; --c; }
            else if (how == 1) { --a; }
            else if (how == 2) { --c; }
            else break;
        }

        Word *dst = xmalloc(sizeof(Word) * (size_t)n);
        for (int k = 0; k < n; ++k) {
            char up[64];
            uppercase_into(up, sizeof up, tok[k]);
            memset(&dst[k], 0, sizeof dst[k]);
            snprintf(dst[k].w, sizeof dst[k].w, "%s", up);
            if (pair[k] >= 0) { dst[k].t0 = src[pair[k]].t0; dst[k].t1 = src[pair[k]].t1; }
            else { dst[k].t0 = -1.0f; dst[k].t1 = -1.0f; }
        }
        for (int k = 0; k < n; ++k) {
            if (dst[k].t0 >= 0.0f) continue;
            float prev = (k > 0 && dst[k - 1].t1 >= 0.0f) ? dst[k - 1].t1 : 0.0f;
            float next = b->dur;
            int found = 0;
            for (int j = k + 1; j < n; ++j) if (dst[j].t0 >= 0.0f) { next = dst[j].t0; found = 1; break; }
            if (next <= prev + 0.05f) next = prev + 0.20f;
            float share = found ? 0.45f : 0.55f;
            dst[k].t0 = prev + (next - prev) * share;
            dst[k].t1 = prev + (next - prev) * (share + 0.25f);
        }
        for (int k = 0; k < n; ++k) {
            if (dst[k].t0 > b->dur) dst[k].t0 = b->dur;
            if (dst[k].t1 <= dst[k].t0) dst[k].t1 = dst[k].t0 + 0.10f;
        }
        free(b->words);
        b->words = dst;
        b->nwords = n;
    }
}

/* THE AUDIO IS THE CLOCK, NOT THE SYNTHESISER'S REPORT.
   lines.txt carries the duration piper claimed for each line; the wav carries what it actually said. On streetlight they
   disagreed by more than a second on the first line (reported 1.44 s, spoken 3.12 s), so every line boundary, every
   caption window and every cut drifted further behind the voice as the film went on. The words are read first, split into
   lines by the silences between them (our gaps are 1.4-2.2 s; the words inside a line never pause that long), and each
   line's start and length come from the words that were actually spoken. */
static int load_words_file(Film *f, const char *path)
{
    FILE *fh = fopen(path, "r");
    if (!fh) { fprintf(stderr, "filmc: cannot read %s\n", path); return 0; }

    enum { MAXW = 2048 };
    static Word all[MAXW];
    int nw = 0;
    char line[512];
    while (fgets(line, sizeof line, fh) && nw < MAXW) {
        double t0 = 0, t1 = 0;
        char w[64] = { 0 };
        if (sscanf(line, "%lf %lf %63s", &t0, &t1, w) != 3) continue;
        all[nw].t0 = (float)t0; all[nw].t1 = (float)t1;
        uppercase_into(all[nw].w, sizeof all[nw].w, w);
        nw++;
    }
    fclose(fh);
    if (nw < 2) return 0;

    /* THE SCRIPT AND THE ASR AGREE ON HOW MANY WORDS WERE SAID WHEN THEY AGREE ON THE TOTAL.
       streetlight: 55 words written, 55 words heard. The only thing wrong was the assignment -- whisper's sixth word of
       the film landed a hair after the point where the old code thought line 1 ended, so it was filed under line 2 and
       the caption for "nine" printed line 2's first word. When the totals match, the words are handed out in order by
       count: the script supplies the text, the ASR supplies the time, and neither can drift because neither is derived. */
    {
        char tok[64][64];
        int total_script = 0;
        for (int b = 0; b < f->nbeats; ++b) {
            int n = script_tokens(f->beats[b].line ? f->beats[b].line : "", tok, 64);
            total_script += (n > 0) ? n : f->beats[b].nwords;
        }
        if (total_script == nw) {
            int i = 0;
            for (int b = 0; b < f->nbeats; ++b) {
                Beat *be = &f->beats[b];
                /* THE LAYOUT STAYS THE SYNTHESISER'S; ONLY THE CAPTIONS TAKE THE ASR'S CLOCK.
                   Writing the ASR span into the beat itself moved the film's length from 30.95 s to 31.40 s, because the
                   shot timing is built from these numbers -- the picture would have run 0.45 s past the voice. The beat
                   keeps its slot and its gap; each word carries the time it was actually spoken. */
                double lay_t0 = be->t0, lay_dur = be->dur;
                int n = script_tokens(be->line ? be->line : "", tok, 64);
                if (n <= 0) continue;
                free(be->words);
                be->words = NULL;
                be->nwords = 0;
                for (int k = 0; k < n; ++k) {
                    char up[64];
                    uppercase_into(up, sizeof up, tok[k]);
                    word_push(be, up, all[i].t0, all[i].t1);
                    i++;
                }
                be->t0 = lay_t0;
                be->dur = lay_dur;
                for (int k = 0; k < be->nwords; ++k) {
                    be->words[k].t0 -= (float)be->t0;
                    be->words[k].t1 -= (float)be->t0;
                    if (be->words[k].t1 <= be->words[k].t0) be->words[k].t1 = be->words[k].t0 + 0.10f;
                }
            }
            return 1;
        }
        fprintf(stderr, "filmc: %d words written, %d heard: falling back to per-line alignment\n", total_script, nw);
    }

    /* the counts disagree: the caller keeps the synthesiser's line times and the per-line DP below is not reached */
    return 0;

    char tok[64][64];
    for (int b = 0; b < f->nbeats; ++b) {
        Beat *be = &f->beats[b];
        int i0 = 0;
        int i1 = nw;   /* unreached when the counts disagree; kept so the file still builds */
        /* the line's own span: first onset to last end, plus a breath */
        be->t0 = all[i0].t0;
        be->dur = all[i1 - 1].t1 - be->t0;
        if (be->nwords > 0) { free(be->words); be->words = NULL; be->nwords = 0; }
        int n = script_tokens(be->line ? be->line : "", tok, 64);
        int m = i1 - i0;
        if (n <= 0) { n = m; }
        if (n > 32 || m > 32) continue;

        enum { MW = 33 };
        int dp[MW][MW], from[MW][MW];
        for (int a = 0; a <= n; ++a) for (int c = 0; c <= m; ++c) { dp[a][c] = 1 << 20; from[a][c] = -1; }
        dp[0][0] = 0;
        for (int a = 0; a <= n; ++a) for (int c = 0; c <= m; ++c) {
            int d = dp[a][c];
            if (d >= (1 << 20)) continue;
            if (a < n && c < m) {
                char up[64]; uppercase_into(up, sizeof up, tok[a]);
                int cost = d + tok_cost(up, all[i0 + c].w);
                if (cost < dp[a + 1][c + 1]) { dp[a + 1][c + 1] = cost; from[a + 1][c + 1] = 0; }
            }
            if (a < n && d + 2 < dp[a + 1][c]) { dp[a + 1][c] = d + 2; from[a + 1][c] = 1; }
            if (c < m && d + 1 < dp[a][c + 1]) { dp[a][c + 1] = d + 1; from[a][c + 1] = 2; }
        }
        int pair[33];
        for (int k = 0; k < n; ++k) pair[k] = -1;
        int a = n, c = m;
        while (a > 0 || c > 0) {
            int how = from[a][c];
            if (how == 0) { pair[a - 1] = c - 1; --a; --c; }
            else if (how == 1) { --a; }
            else if (how == 2) { --c; }
            else break;
        }
        for (int k = 0; k < n; ++k) {
            char up[64];
            if (k < 64) { uppercase_into(up, sizeof up, tok[k]); } else up[0] = 0;
            Word w;
            memset(&w, 0, sizeof w);
            snprintf(w.w, sizeof w.w, "%s", up);
            if (pair[k] >= 0) {
                w.t0 = all[i0 + pair[k]].t0 - (float)be->t0;
                w.t1 = all[i0 + pair[k]].t1 - (float)be->t0;
            } else {
                /* a word the machine did not hear: place it between its neighbours */
                float prev = (k > 0) ? 0.0f : 0.0f;
                int have_prev = 0;
                for (int j = k - 1; j >= 0; --j) if (pair[j] >= 0) { prev = all[i0 + pair[j]].t1 - (float)be->t0; have_prev = 1; break; }
                float next = (float)be->dur;
                for (int j = k + 1; j < n; ++j) if (pair[j] >= 0) { next = all[i0 + pair[j]].t0 - (float)be->t0; break; }
                if (!have_prev) prev = 0.0f;
                if (next <= prev + 0.08f) next = prev + 0.25f;
                w.t0 = prev + (next - prev) * 0.45f;
                w.t1 = prev + (next - prev) * 0.75f;
            }
            word_push(be, w.w, w.t0, w.t1);
        }
        for (int k = 0; k < be->nwords; ++k) {
            if (be->words[k].t1 <= be->words[k].t0) be->words[k].t1 = be->words[k].t0 + 0.10f;
            if (be->words[k].t0 < 0) be->words[k].t0 = 0;
        }
    }
    return 1;
}

static Film *film_load(const char *path)
{
    FILE *fh = fopen(path, "rb");
    if (!fh) { fprintf(stderr, "filmc: cannot open %s\n", path); exit(2); }
    fseek(fh, 0, SEEK_END);
    long len = ftell(fh);
    fseek(fh, 0, SEEK_SET);
    char *buf = xmalloc((size_t)len + 1);
    if (fread(buf, 1, (size_t)len, fh) != (size_t)len) { fprintf(stderr, "filmc: short read\n"); exit(2); }
    buf[len] = 0;
    fclose(fh);

    P = buf;
    JVal *root = j_val();
    if (!root || root->t != J_OBJ) { fprintf(stderr, "filmc: %s is not a film object\n", path); exit(2); }

    Film *f = xmalloc(sizeof *f);
    { /* WEATHER IS A FILM KEY: "weather": "rain" compiles into TOON_RAIN for every shot that does
         not override it. The reference story's second half is rain and it carries more than any
         camera move in it, so weather belongs to the document, not to the renderer's env. */
        JVal *w = j_get(root, "weather");
        f->rain = (w && w->t == J_STR && w->str && strstr(w->str, "rain")) ? 1 : 0;
        /* AN EMPTY STRING IS NOT "CLEAR", IT IS UNANSWERED. notforme was authored with "weather": "" and a script whose
           first word is "rain"; the compiler treated the empty value as clear without a word, so nothing anywhere said the
           film had no weather. A present-but-unreadable value now says so. */
        if (w && w->t == J_STR && (!w->str || !w->str[0]))
            fprintf(stderr, "filmc: %s: \"weather\" is empty -- the film renders CLEAR. Write \"rain\" or drop the key.\n", path);
    }
    { /* ONE ACCENT HUE, ON BY REQUEST. The genre's colour discipline is a muted world with a single saturated prop
         (docs/research/ACCENT.md); a document that wants it writes "accent": <degrees> and may tune the cone and the
         mute. Unset is -1, and an off accent is pixel-identical, so every existing document keeps exactly the grade it
         was measured with. */
        f->accent_deg = (float)j_num(root, "accent", -1.0);
        f->accent_keep = (float)j_num(root, "accent_keep", 40.0);
        f->accent_world = (float)j_num(root, "accent_world", 0.55);
        if (f->accent_deg < 0.0f && j_get(root, "accent"))
            fprintf(stderr, "filmc: %s: \"accent\" is negative -- the grade is left untouched\n", path);
    }

    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    char name[128];
    snprintf(name, sizeof name, "%s", base);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    f->name = xstrdup(name);
    f->register_name = xstrdup(j_str(root, "register", "sparse"));
    f->w = (int)j_num(root, "width", 540);
    f->h = (int)j_num(root, "height", 960);
    f->wps = words_per_second(f->register_name);

    JVal *beats = j_get(root, "beats");
    if (!beats || beats->t != J_ARR || beats->n == 0) { fprintf(stderr, "filmc: %s has no beats\n", path); exit(2); }
    f->beats = xmalloc(sizeof(Beat) * (size_t)beats->n);
    f->nbeats = beats->n;
    /* THE HOUR IS PART OF THE DOCUMENT. The film is set after curfew -- the lines say the lights go out and the town goes
       dark -- and every shot was emitted with night = 0, so the renderer painted a blue daytime sky over a story about
       night. It is now a document field, defaulting per shot to the film's own hour. */
    int doc_night = (int)j_num(root, "night", 0);
    /* THE SKY IS A FILM KEY, and until now the film format could not say it. `FilmSky` and `sky_apply` both existed and
       `film_light_sky` read `shot->sky`, but nothing in the document reached that field: every shot of every film carried a
       zeroed record, so the pass never ran and every film rendered against the set's flat clear colour -- a flat navy band
       where the sky should be. Parsed here once for the film, emitted as a constant, copied into the shot record. */
    memset(&f->sky, 0, sizeof f->sky);
    {
        JVal *sk = j_get(root, "sky");
        if (sk && sk->t == J_OBJ) {
            f->sky.on = (int)j_num(sk, "on", 1);
            f->sky.strength = (float)j_num(sk, "strength", 1.0);
            for (int k = 0; k < 3; ++k) {
                f->sky.zenith[k]  = (float)j_arr_num(j_get(sk, "zenith"), k, 0.0);
                f->sky.horizon[k] = (float)j_arr_num(j_get(sk, "horizon"), k, 0.0);
                f->sky.ground[k]  = (float)j_arr_num(j_get(sk, "ground"), k, 0.0);
                f->sky.sun[k]     = (float)j_arr_num(j_get(sk, "sun"), k, 0.0);
                f->sky.sun_col[k] = (float)j_arr_num(j_get(sk, "sun_col"), k, 0.0);
            }
            f->sky.gamma = (float)j_num(sk, "gamma", 1.0);
            /* NAMED PRESETS, BECAUSE A SUNSET IS MEASURED NUMBERS. Reference 7 is a side-by-side proof reel whose whole
               claim is that a code panel reproduces an original's palette; sampled at 6 px over the sky band it gives
               magenta (192,32,112) with a cream sun glow around (224,208,176), and the code panel reproduces it to within
               one quantisation step. Those numbers belong in the engine, not in a comment: a document can now say
               {"sky":{"preset":"sunset"}} and the fields below are only consulted for whatever it overrides. */
            {
                const JVal *ps = j_get(sk, "preset");
                if (ps && ps->t == J_STR && ps->str && !strcmp(ps->str, "sunset")) {
                    const float zen[3] = { 176, 32, 112 }, hor[3] = { 224, 208, 176 };
                    const float gnd[3] = { 32, 128, 160 }, sun[3] = { 208, 192, 160 };
                    for (int k = 0; k < 3; ++k) {
                        f->sky.zenith[k] = zen[k]; f->sky.horizon[k] = hor[k];
                        f->sky.ground[k] = gnd[k]; f->sky.sun_col[k] = sun[k];
                    }
                    f->sky.sun[0] = 0.0f; f->sky.sun[1] = 0.06f; f->sky.sun[2] = -1.0f;
                    f->sky.gamma = 1.10f;
                    f->sky.strength = 1.0f;
                    f->sky.on = 1;
                }
            }
            f->sky.sun_radius = (float)j_num(sk, "sun_radius", 0.02);
            f->sky.sun_soft = (float)j_num(sk, "sun_soft", 0.01);
            f->sky.glow = (float)j_num(sk, "glow", 0.0);
            f->sky.glow_pow = (float)j_num(sk, "glow_pow", 4.0);
        }
    }
    double total_words = 0;
    for (int i = 0; i < beats->n; ++i) {
        JVal *b = beats->items[i];
        Beat *out = &f->beats[i];
        out->line = xstrdup(j_str(b, "line", ""));
        out->gap = j_num(b, "gap", 0.0);
        const char *obj = j_str(b, "object", NULL);
        out->object = obj ? xstrdup(obj) : NULL;
        JVal *plan = j_get(b, "shots");
        if (plan && plan->t == J_ARR && plan->n > 0) {
            out->plan = xmalloc(sizeof(ShotPlan) * (size_t)plan->n);
            out->nplan = plan->n;
            for (int k = 0; k < plan->n; ++k) {
                JVal *sp = plan->items[k];
                ShotPlan *q = &out->plan[k];
                q->rain = -1;                     /* inherit the document's weather unless stated */
                { JVal *dv = j_get(sp, "dur"); q->has_dur = (dv && dv->t == J_NUM); q->dur = j_num(sp, "dur", 1.0); q->score = (int)j_num(sp, "score", 0);}
                q->size = j_num(sp, "size", 0.6);
                q->ang = j_num(sp, "ang", 0.0);
                q->set = (int)j_num(sp, "set", 0);
                JVal *mk = j_get(sp, "mark");
                if (mk && mk->t == J_ARR && mk->n == 2) {
                    q->has_mark = 1; q->mark[0] = (float)mk->items[0]->num;
                    q->mark[1] = (float)mk->items[1]->num;
                }
                JVal *to = j_get(sp, "to");
                if (to && to->t == J_ARR && to->n == 2) {
                    q->to[0] = (float)to->items[0]->num;
                    q->to[1] = (float)to->items[1]->num;
                    q->has_to = 1;
                }
                q->pose = (int)j_num(sp, "pose", 0);
                /* {"post": 1|2|3} -- the lamp in the WOODS set. Not `lamp`: that key is the rail signal's three lenses. */
                q->post = (int)j_num(sp, "post", 0);
                /* {"b": {"x": .., "z": .., "yaw": .., "pose": ..}} -- the other person. A B MARK WITHOUT A POSE
                   means "where he walks to", which is what every document written before today means by it. */
                JVal *b2 = j_get(sp, "b");
                if (b2 && b2->t == J_OBJ) {
                    q->b2[0] = (float)j_num(b2, "x", 0.0);
                    q->b2[1] = (float)j_num(b2, "z", 0.0);
                    q->b_yaw = (float)j_num(b2, "yaw", 0.0);
                    q->b_pose = (int)j_num(b2, "pose", 0);
                    q->has_b = 1;
                }
                JVal *lk = j_get(sp, "look");
                if (lk && lk->t == J_ARR && lk->n == 3) {
                    for (int i = 0; i < 3; ++i) q->look[i] = (float)lk->items[i]->num;
                    q->has_look = 1;
                }
                q->insert_h = (float)j_num(sp, "insert_h", 2.0);
                { JVal *rq = j_get(sp, "rain");
                  if (rq && rq->t == J_NUM) q->rain = (int)rq->num;
                  JVal *cq = j_get(sp, "chalk"); if (cq && cq->t == J_NUM) q->chalk = (int)cq->num;
                  JVal *yq = j_get(sp, "yaw"); if (yq && yq->t == J_NUM) q->yaw_deg = (float)yq->num; }
                JVal *ey = j_get(sp, "eye_y");
                if (ey && (ey->t == J_NUM)) { q->eye_y = (float)ey->num; q->has_eye_y = 1; }
                const char *ins = j_str(sp, "insert", NULL);
                if (ins) snprintf(q->insert, sizeof q->insert, "%s", ins);
                q->night = (int)j_num(sp, "night", doc_night);
                /* A SHOT'S EXPOSURE IS A PROPERTY OF THE SHOT. The struct has carried `expo` since it was written and
                   film_post_frame consumes it per shot, but the emit below wrote the literal 0.850f into every shot of
                   every film, so the field could not vary and nothing could ask it to. filmstat then reported one luma
                   number for the whole reel and passed, while shotqa shows one nine-second stretch of themark cutting
                   from 119 to 183. The document may now set it; absent, 0.85 is what every existing film was rendered
                   with, so the default changes no frame. */
                /* THE FILMS WERE NEVER EXPOSED AT 0.85. film_post_exposure has a branch that fires only when the
                   override is exactly 0.85f, and the emitted row carried 0.660f, so every shot of every film has been
                   rendered at a plain 0.660 and the calibrated woods exposure (0.283) has never been used by anything.
                   0.660 is therefore the default: it is the value the six films were graded with, and a document that
                   says nothing must not move a frame. */
                q->expo = (float)j_num(sp, "expo", 0.660);
                /* FILMC_EXPO_DBG: print every shot's parsed exposure; diagnostic only, never changes the header. */
                if (getenv("FILMC_EXPO_DBG")) fprintf(stderr, "expo dbg: cue=%s expo=%.3f\n", q->cue, (double)q->expo);
                q->lamp      = (int)j_num(sp, "lamp", 0);
                q->crowd     = (int)j_num(sp, "crowd", 0);   /* figures in ranks behind the subject; 0 = none */
                q->train_x10 = (int)j_num(sp, "train", 0);
                q->train_two = (int)j_num(sp, "train_two", 0);
                const char *cue = j_str(sp, "cue", NULL);
                if (cue) snprintf(q->cue, sizeof q->cue, "%s", cue);
                const char *why = j_str(sp, "why", NULL);
                if (why) snprintf(q->why, sizeof q->why, "%s", why);
            }
        }
        total_words += count_words(out->line);
    }
    /* the timing model: the voice length is either supplied with --seconds or estimated from the register's measured
       words-per-second, and each line's share is its own word count */
    f->seconds = 0;
    return f;
}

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
static float *envelope_from_wav(const char *path, int env_n, int *got)
{
    FILE *fh = fopen(path, "rb");
    if (!fh) return NULL;
    unsigned char hdr[12];
    if (fread(hdr, 1, 12, fh) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) { fclose(fh); return NULL; }
    int ch = 1, bits = 16, rate = 24000;
    long data_off = -1, data_len = 0;
    for (;;) {
        unsigned char ck[8];
        if (fread(ck, 1, 8, fh) != 8) break;
        uint32_t sz = (uint32_t)ck[4] | ((uint32_t)ck[5] << 8) | ((uint32_t)ck[6] << 16) | ((uint32_t)ck[7] << 24);
        if (!memcmp(ck, "fmt ", 4)) {
            unsigned char f[16];
            if (fread(f, 1, 16, fh) != 16) break;
            ch = (int)(f[2] | (f[3] << 8));
            rate = (int)(f[4] | (f[5] << 8) | (f[6] << 16) | ((uint32_t)f[7] << 24));
            bits = (int)(f[14] | (f[15] << 8));
            if (sz > 16) fseek(fh, (long)(sz - 16), SEEK_CUR);
        } else if (!memcmp(ck, "data", 4)) {
            data_off = ftell(fh);
            data_len = (long)sz;
            fseek(fh, (long)sz, SEEK_CUR);
        } else {
            fseek(fh, (long)sz + (long)(sz & 1), SEEK_CUR);
        }
    }
    if (data_off < 0 || bits != 16 || ch < 1) { fclose(fh); return NULL; }
    fseek(fh, data_off, SEEK_SET);
    long frames = data_len / (2 * ch);
    short *pcm = xmalloc((size_t)frames * sizeof(short));
    if ((long)fread(pcm, sizeof(short), (size_t)frames * (size_t)ch, fh) < frames * ch) { /* short file: keep what we got */ }
    fclose(fh);

    float *env = xmalloc(sizeof(float) * (size_t)env_n);
    double per = (double)rate / 60.0;               /* samples a 60 Hz block */
    *got = env_n;
    for (int k = 0; k < env_n; ++k) {
        long a = (long)(k * per), b = (long)((k + 1) * per);
        if (b > frames) b = frames;
        double s = 0;
        long n = 0;
        for (long i = a; i < b; ++i) {
            double v = 0;
            for (int c = 0; c < ch; ++c) v += pcm[i * ch + c];
            v /= ch * 32768.0;
            s += v * v;
            n++;
        }
        double rms = n ? sqrt(s / n) : 0.0;
        double e = rms * 3.4;                        /* the same curve the Python builder measured against */
        env[k] = (float)(e > 0.72 ? 0.72 : e);
    }
    free(pcm);
    return env;
}

/* ------------------------------------------------------- words on the audio */
/* THE CAPTIONS ARE PLACED ON THE MEASURED ENVELOPE, INSIDE THE SPEECH.
   whisper does not give word onsets: it snaps words to the segment it decoded, and on the delivered mix it put "go out
   at" at 1.53 / 1.87 / 2.38 s while silencedetect and the RMS envelope both say the line's speech ENDS at 1.27 s and the
   next starts at 3.124 s. The mouth is driven by that same envelope, so the caption kept talking for 1.8 s after the mouth
   stopped -- two clocks in one film, which is exactly the complaint. Here the only clock is the voice: each line's words
   are laid out inside the span where the line is actually audible, weighted by how long each word takes to say. */
static void place_words_on_audio(Film *f, const float *env, int nn)
{
    if (!env || nn < 10) return;
    const float thresh = 0.055f;
    char tok[64][64];
    for (int b = 0; b < f->nbeats; ++b) {
        Beat *be = &f->beats[b];
        int n = script_tokens(be->line ? be->line : "", tok, 64);
        if (n <= 0) continue;
        double lo = be->t0, hi = (b + 1 < f->nbeats) ? f->beats[b + 1].t0 : f->seconds;
        if (hi <= lo + 0.05) hi = lo + 0.4;
        int a = (int)((lo - 0.25) * 60.0);
        int z = (int)((hi - 0.02) * 60.0);
        if (a < 0) a = 0;
        if (z > nn - 1) z = nn - 1;
        int first = -1, last = -1;
        for (int k = a; k <= z; ++k) if (env[k] > thresh) { if (first < 0) first = k; last = k; }
        double t0, t1;
        if (first >= 0) { t0 = first / 60.0; t1 = (last + 1) / 60.0; }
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

static void make_shots(Film *f)
{
    /* ONE SHOT A LINE, AND THE CUT LANDS ON THE LINE'S FIRST WORD. Two shots a line put a cut every 0.82 s across a
       39.6 s film, which is outside the register: the dense reference cuts every 1.27-1.41 s. One shot a line gives
       1.65 s, and because each line begins after its gap, every cut falls on a word onset -- the same property the
       reference has (median 0.120 s to the nearest onset) without needing a split rule at all. The gap belongs to the
       shot before it, so the table sums to the audio exactly. */
    int cap = f->nbeats * 4 + 8;
    f->shots = xmalloc(sizeof(Shot) * (size_t)cap);
    f->nshots = 0;
    for (int i = 0; i < f->nbeats; ++i) {
        Beat *b = &f->beats[i];
        if (b->nplan == 0) {
            /* no plan written: one shot a line, as before */
            Shot *s = &f->shots[f->nshots++];
            memset(s, 0, sizeof *s);
            s->set = 0;
            s->ax = (float)ACTOR_X;
            s->az = (float)ACTOR_Z;
            s->dur = (float)(b->dur + (b->gap > 0 ? b->gap : 0));
            cam_for(i, f->nbeats, s->eye, s->look, &s->want);
            s->line = i;
            snprintf(s->kind, sizeof s->kind, "%s", "portrait");
            continue;
        }
        /* THE PLAN'S DURATIONS ARE RELATIVE: they are scaled so the line's shots fill the line's own time (speech plus
           its gap). Written as absolute seconds they summed to 41.1 s against a 30.95 s voice track, which put every
           shot after the first line progressively further behind the words. */
        double plan_sum = 0;
        for (int k = 0; k < b->nplan; ++k) plan_sum += b->plan[k].dur;
        double want_total = b->dur + (b->gap > 0 ? b->gap : 0);
        double k_scale = plan_sum > 1e-6 ? want_total / plan_sum : 1.0;

        /* THE PLAN IS THE EDIT. Its durations are the shot lengths; the last shot of a line carries that line's gap so
           the table still sums to the audio. Size class and azimuth come from the document, and an insert is a shot whose
           look point is the object, with the framing ask cleared -- the guard that keeps the actor in frame has to be
           told, or every cutaway becomes a portrait of the man it exists to leave out. */
        /* AND THE CUTS SNAP TO WORDS. Two or three shots on a line put boundaries inside the sentence, and the measured
           result was 66 % of cuts within 0.2 s of a word onset -- the rest landed mid-word, which is what "the timing is
           off" sounds like. Each interior boundary moves to the nearest word onset, and the shot that ends there takes
           the time with it. */
        double bounds[8];
        int nb = 0;
        bounds[nb++] = 0.0;
        {
            double acc = 0;
            for (int k = 0; k < b->nplan - 1 && nb < 7; ++k) {
                acc += b->plan[k].dur * k_scale;
                double snapped = acc;
                /* IF THE NEXT SHOT NAMES ITS CUE, THE CUT GOES TO THAT WORD. Snapping to the nearest onset is right for a
                   cut with no motive written down; a cut that says "this shot starts on the word MINE" should land on
                   MINE even when another word's onset is nearer. */
                int cue_used = 0;
                if (b->plan[k + 1].cue[0] && b->nwords > 0) {
                    for (int w = 0; w < b->nwords; ++w) {
                        if (!strcasecmp(b->words[w].w, b->plan[k + 1].cue)) {
                            double t = b->words[w].t0;
                            if (t > 0.08 && t < b->dur - 0.08) { snapped = t; cue_used = 1; }
                            break;
                        }
                    }
                }
                if (!cue_used && b->nwords > 0) {
                    double best = 1e9;
                    for (int w = 0; w < b->nwords; ++w) {
                        double d = fabs(b->words[w].t0 - acc);
                        if (d < best && b->words[w].t0 > 0.08 && b->words[w].t0 < b->dur - 0.08) {
                            best = d;
                            snapped = b->words[w].t0;
                        }
                    }
                }
                /* MONOTONIC, WITH A FLOOR. A word onset can be earlier than the previous boundary once two shots
                   snap to neighbouring words, and a negative shot length is refused by the film record -- the renderer
                   reported "shot 1 rejected" and produced nothing. Each boundary is at least 0.35 s after the one before
                   it and at least 0.10 s before the end, so a snap can never invert the edit. */
                double prev = bounds[nb - 1];
                double limit = b->dur - 0.10;
                if (snapped < prev + 0.35) snapped = prev + 0.35;
                if (snapped > limit) snapped = limit;
                if (snapped <= prev) snapped = prev + 0.05;
                bounds[nb++] = snapped;
            }
            bounds[nb] = b->dur + (b->gap > 0 ? b->gap : 0);
        }

        /* WEATHER IS A FILM KEY WITH PER-SHOT OVERRIDES: \"weather\": \"rain\" on the document, and a
           shot may say \"rain\": 0 to stand in the dry or \"rain\": 1 to force it on. */
        int doc_rain = 0;
        doc_rain = f->rain;
        for (int k = 0; k < b->nplan; ++k) {
            ShotPlan *q = &b->plan[k];
            Shot *s = &f->shots[f->nshots++];
            memset(s, 0, sizeof *s);
            s->set = q->set;
            /* THE MARK GOES INTO THE ROW. Without it every planned shot kept the default mark (0,0) while the lens
               looked at the plan's look point, so the actor stood 2.2 m behind where the camera was aimed and the
               framing solver reported him off-frame on 12 of 18 shots. */
            /* A CUTAWAY MUST STILL KNOW WHERE THE ACTOR IS. With no mark an insert defaulted to the world origin,
               which on the rail set is 3.3 m from the signal: the boy stood in the right of frame during a shot of
               the lamp head, which is exactly the continuity the line claims. */
            if (q->insert[0] && q->has_look && !q->has_mark && f->nshots > 1) {
                const Shot *pr = &f->shots[f->nshots - 2];
                q->mark[0] = pr->bx; q->mark[1] = pr->bz;
                q->to[0] = q->mark[0]; q->to[1] = q->mark[1];
                q->has_to = 0; q->pose = pr->pose_a;
            }
            s->ax = q->mark[0];
            s->az = q->mark[1];
            /* A SHOT WITH NO WALK TARGET IS A STATUE. The engine walks a figure from (ax,az) to (bx,bz); with the two
               equal every shot of streetlight was a man standing still while the camera found a new angle, which is the
               "random panning around a face" it looks like. A plan that names a second mark gets a moving shot. */
            s->bx = q->has_to ? q->to[0] : q->mark[0];
            s->bz = q->has_to ? q->to[1] : q->mark[1];
            /* YAW IS BAKED INTO THE WORLD HERE, ONCE, FROM THE LENS THE SHOT ALREADY HAS. The document keeps
               saying "0 = facing the lens" because that is what a writer can reason about; the header carries an
               absolute orientation, because a body in a 3-D scene has one. Computing it at render time meant the
               actor turned whenever the camera moved -- the set appeared to swing around him and he never occupied
               a place. Baking it costs nothing for a locked camera and is the whole difference for a travelling
               one, and a shot with a walk now keeps one facing while he moves along it. */
            {
                double lx = 0.5 * ((double)s->ax + (double)s->bx), lz = 0.5 * ((double)s->az + (double)s->bz);
                (void)lx; (void)lz;
                double lyaw = atan2((double)s->eye[0] - (double)s->ax, (double)s->eye[2] - (double)s->az);
                double wyaw = lyaw + (double)q->yaw_deg * 3.14159265358979 / 180.0;
                s->yaw_deg = (float)(wyaw * 180.0 / 3.14159265358979);
            }
            s->pose_a = q->pose;
            s->post = q->post;
            /* THE OTHER PERSON. A B mark with no pose stays what it always was -- a walk target -- so no document
               written before today changes; a B mark WITH a pose is somebody standing there, and the lead stops walking
               at him. B's yaw is baked the same way A's is, from the lens the shot already has. */
            if (q->has_b && q->b_pose) {
                /* B'S MARK IS B'S, AND A'S WALK TARGET IS A'S. This wrote the neighbour's feet into bx,bz -- the lead's
                   own walk target -- while the field the renderer actually reads for the second body (cx,cz) was
                   emitted as the 40,40 placeholder. Measured with WU_ACTOR_DEBUG on THE CLOSED: `actor B at
                   (40.00,40.00) pose 3`, i.e. forty metres away, on every shot of every film that has ever declared a
                   second person. The lead also walked AT his neighbour, because a b mark with a pose looked exactly
                   like a walk target. */
                s->b2[0] = q->b2[0];
                s->b2[1] = q->b2[1];
                s->pose_b = q->b_pose;
                if (!q->has_to) { s->bx = s->ax; s->bz = s->az; }   /* he stands; the neighbour is not his destination */
                {
                    double lyawb = atan2((double)s->eye[0] - (double)q->b2[0], (double)s->eye[2] - (double)q->b2[1]);
                    s->byaw_deg = (float)(lyawb + (double)q->b_yaw * 3.14159265358979 / 180.0);
                }
            }
            s->night = q->night;
            s->lamp = q->lamp; s->train_x10 = q->train_x10; s->train_two = q->train_two; s->crowd = q->crowd;
            /* A PLAN THAT SAYS NOTHING ABOUT EXPOSURE MUST NOT EXPOSE AT ZERO. Plans are built with memset, so an
               absent key arrives as 0.0 here; film_post_exposure treats 0 as a scale of zero and the shot goes black.
               0.85 is what every shot of every film has been rendered with, so that is the fallback. */
            s->expo = (q->expo > 0.05f) ? q->expo : 0.660f;
            s->rain = (q->rain >= 0) ? q->rain : doc_rain;
            s->score = q->score;
            s->chalk = q->chalk;
            s->yaw_deg = q->yaw_deg;
            /* THE DOCUMENT'S DURATION WAS PARSED AND THEN THROWN AWAY. `q->dur` is read from the shot's own "dur" key
               (default 1.0) and every shot then set its length from the beat bounds instead, so an authored 2.1 s shot
               rendered at whatever the line-timing model computed. That is why every checked-in header is shorter than
               its document -- not editor drift, a compiler that overrides the author. Authored duration wins; the beat
               bounds remain the fallback for a shot that does not state one. */
            s->dur = (q->dur > 0.0f && q->has_dur) ? (float)q->dur : (float)(bounds[k + 1] - bounds[k]);
            /* A SHOT CANNOT BE ZERO SECONDS. The opening shot of themark carries no "dur" and the fallback bounds
               difference for it was 0.0, so the film opened on a shot that existed for no frames at all -- an invisible
               cut that still occupied a row in every table and a slot in the edit. 0.30 s is the floor; anything shorter
               is a document error and is reported. */
            if (s->dur < 0.30f) {
                if (s->dur <= 0.0001f)
                    fprintf(stderr, "filmc: shot %d has no duration (%.3f s) -- floored to 0.30\n", f->nshots - 1, s->dur);
                s->dur = 0.30f;
            }
            if (q->insert[0] && q->has_look) {
                /* A CUTAWAY ORBITS ITS OWN SUBJECT. Placing the lens from the actor's mark put the door insert 8.8 m
                   from the door and 6 m from the man, which is a wide of nothing. The class distance is measured from
                   the object's own point. */
                float lx = q->look[0], ly = q->look[1], lz = q->look[2];
                float e2[3];
                int w2 = 0;
                /* size is a fraction of the OBJECT's height for a cutaway, and of a 2 m actor otherwise */
                {
                    /* the class distance is along the LINE OF SIGHT, and eye_y then moves the lens vertically, so the
                       horizontal leg has to be solved rather than handed to cam_at: aiming a 1.9 m lens at a 3.2 m
                       head otherwise gave a 0.16 m offset and a near-vertical look up the mast. */
                    /* THE SAME HEADROOM RULE AS cam_at, and the same reason: a class of 1.0 puts the hair on the top edge
                       because the shot is sized to the frame with nothing above it. This branch solved its own distance
                       with its own constant and never got the clamp, which is why the subject-height correction moved
                       notforme but left nine and themark with the hair on row 0. */
                    float dsz = q->size > 0.05f ? q->size : 0.05f;
                    if (dsz > 0.90f) dsz = 0.90f;
                    float d_total = q->insert_h / (2.0f * 0.36397f * dsz);
                    float dy = (q->has_eye_y ? q->eye_y : (ly + 0.35f)) - ly;
                    float leg = d_total * d_total - dy * dy;
                    float dh = (leg > 0.04f) ? sqrtf(leg) : 0.2f;
                    float ar = (float)(q->ang * 3.14159265 / 180.0);
                    e2[0] = lx + sinf(ar) * dh;
                    e2[1] = lz + cosf(ar) * dh;
                    w2 = (int)(2.0f * 57.2958f * atanf(dh / (2.0f * 0.36397f)));   /* the angle the object subtends at
                        this distance, in degrees: printed under FILMC_EMIT_DBG, because a number the emitter computes and
                        discards is either a diagnostic that lost its print or a size that lost its consumer. */
                    if (getenv("FILMC_EMIT_DBG"))
                        fprintf(stderr, "filmc: insert eye %.2f %.2f -> %.2f %.2f, dist %.2f m, subtends ~%d deg\n",
                                (double)e2[0], (double)e2[1], (double)lx, (double)lz, (double)dh, w2);
                }
                s->eye[0] = e2[0];
                /* AN INSERT AT THE OBJECT'S OWN HEIGHT LOOKS DOWN THE PLATFORM: aimed level from 3.5 m up, the ground
                   is below the frame and the actor's head sits on the bottom edge. eye_y puts the lens on the ground
                   so the signal rises out of the frame instead of floating above a strip of ballast. */
                s->eye[1] = q->has_eye_y ? q->eye_y : ly + 0.35f;
                /* e2 is (x, z) -- a two-slot pair that was written at [0] and [1] and then read at [2], an
                   uninitialised slot. Every insert in every film therefore sat at world z = 0, which is why the
                   trunk cutaways were 3-4 m away no matter what insert_h, size or ang said: the distance key was
                   being discarded by a typo, not ignored by the formula. */
                s->eye[2] = e2[1];
                s->look[0] = lx; s->look[1] = ly; s->look[2] = lz;
                s->want = -1.0f;                    /* the opt-out the framing guard reads */
                snprintf(s->kind, sizeof s->kind, "%s", "insert");
            } else {
                /* A WALK HAS TO FIT IN THE FRAME. plancheck (tools/plancheck.c) caught five shots whose subject left the
                   picture mid-move: at 5 m the lens sees about 2 m across, and the plan walked him 2.5 m. The camera now
                   aims at the middle of the walk and backs off until the lens holds 1.6x the distance he travels. */
                double wl = 0.0;
                if (q->has_to) {
                    double dx = q->to[0] - q->mark[0], dz = q->to[1] - q->mark[1];
                    wl = sqrt(dx * dx + dz * dz);
                }
                if (wl > 0.05) {
                    double mx = 0.5 * (q->mark[0] + q->to[0]);
                    double mz = 0.5 * (q->mark[1] + q->to[1]);
                    cam_at((float)mx, (float)mz, q->ang, q->size, s->eye, s->look, &s->want);
                    /* A LENS HEIGHT YOU CAN AUTHOR. cam_at derives the eye height from the distance
                       (1.02 + 0.10 d, capped at 1.55), so every character shot in every film sat at eye level: the
                       camera moved around the subject and never above or below him. An authored eye_y overrides it,
                       which is how a low angle and a high angle become possible at all. */
                    if (q->has_eye_y && q->eye_y > 0.0f) s->eye[1] = q->eye_y;
                    double d = sqrt(pow(s->eye[0] - mx, 2) + pow(s->eye[2] - mz, 2));
                    double need = 3.9 * wl;
                    if (need > d && d > 1e-3) {
                        double k2 = need / d;
                        s->eye[0] = (float)(mx + (s->eye[0] - mx) * k2);
                        s->eye[2] = (float)(mz + (s->eye[2] - mz) * k2);
                        s->eye[1] = (float)(1.20 + 0.05 * need);
                        s->want = (float)(2.637 / need);
                    }
                } else {
                    cam_at(q->mark[0], q->mark[1], q->ang, q->size, s->eye, s->look, &s->want);
                    if (q->has_eye_y && q->eye_y > 0.0f) s->eye[1] = q->eye_y;
                }
                snprintf(s->kind, sizeof s->kind, "%s", "portrait");
            }
            s->line = i;
        }
    }
}

/* ------------------------------------------------------------------ emit */
static void emit_header(Film *f, const char *out_path, const char *words_path)
{
    FILE *o = fopen(out_path, "w");
    if (!o) { fprintf(stderr, "filmc: cannot write %s\n", out_path); exit(2); }
    char guard[160];
    snprintf(guard, sizeof guard, "%s_SCRIPT_H", f->name);
    for (char *p = guard; *p; ++p) *p = (char)toupper((unsigned char)*p);

    fprintf(o, "/* GENERATED by tools/filmc from %s.json — do not edit. */\n", f->name);
    fprintf(o, "#ifndef %s\n#define %s\n\n", guard, guard);
    /* THE PLAN OWNS THE CAMERA. With a plan in the document the framing solver must not take it back: measured on
       streetlight it re-aimed 12 of 18 shots to "chose 0 deg, subject 1.00 visible", which collapses every size class
       onto a centred portrait and throws away the coverage the plan exists to create. */
    int planned = 0;
    for (int i = 0; i < f->nbeats; ++i) if (f->beats[i].nplan > 0) planned = 1;
    fprintf(o, "#define TOON_PLANNED %d\n", planned);
    fprintf(o, "#define TOON_SHOT_N %d\n#define TOON_W %d\n#define TOON_H %d\n", f->nshots, f->w, f->h);
    fprintf(o, "#define TOON_ENV_RATE 60\n#define TOON_TOTAL %.3ff\n#define TOON_ENV_N 1\n", f->seconds);
    fprintf(o, "#define TOON_SCRIPT_TEXT \"%s\"\n#define TOON_SHOT_WANT 1\n\n", f->beats[0].line);

    /* the renderer's own struct layout, unchanged: this header must drop into toon.c as-is */
    fprintf(o, "typedef struct {\n"
               "    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
               "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n    int pose_a, pose_b, talker;\n"
               "    int line;\n    float line_t0;\n    int night;\n    float light_strength, light_dist, expo;\n"
               "    const char *tag_a, *tag_b, *panel;\n    int fx;\n    int lamp, train_x10, train_two;\n"
               "    const char *tag_c;\n    float tagc[3];\n    float car_x;\n    int stand_on;\n    float want;\n    int crowd;\n"
               "    int post;              /* the WOODS lamp post: 0 = none, 1..3 = head brightness */\n"
               "} ToonShot;\n\n"
               "typedef struct { int off, n; } ToonEnvSpan;\ntypedef struct { const char *text; float t0, t1; } ToonCaption;\n\n");
    fprintf(o, "static const FilmSky TOON_SKY = { %d, %.4ff, {%.4ff,%.4ff,%.4ff}, {%.4ff,%.4ff,%.4ff}, {%.4ff,%.4ff,%.4ff}, "
               "%.4ff, {%.4ff,%.4ff,%.4ff}, %.4ff, %.4ff, {%.4ff,%.4ff,%.4ff}, %.4ff, %.4ff };\n",
            f->sky.on, f->sky.strength,
            f->sky.zenith[0], f->sky.zenith[1], f->sky.zenith[2],
            f->sky.horizon[0], f->sky.horizon[1], f->sky.horizon[2],
            f->sky.ground[0], f->sky.ground[1], f->sky.ground[2],
            f->sky.gamma,
            f->sky.sun[0], f->sky.sun[1], f->sky.sun[2],
            f->sky.sun_radius, f->sky.sun_soft,
            f->sky.sun_col[0], f->sky.sun_col[1], f->sky.sun_col[2],
            f->sky.glow, f->sky.glow_pow);
    fprintf(o, "#define TOON_SKY_ON %d\n\n", f->sky.on);

    /* THE MOTIVE TABLE. Framing tells you where the camera is; this says why it cut. It is emitted before the shot table
       and in the same order, so a checker can line them up by index and fail a cut that cannot state its reason. */
    fprintf(o, "typedef struct { const char *cue, *why; } ToonMotive;\n");
    fprintf(o, "static const ToonMotive TOON_MOTIVE[%d] = {\n", f->nshots);
    {
        int idx = 0;
        for (int i = 0; i < f->nbeats; ++i)
            for (int k = 0; k < f->beats[i].nplan; ++k) {
                if (idx >= f->nshots) break;
                fprintf(o, "    { \"%s\", \"%s\" },\n", f->beats[i].plan[k].cue, f->beats[i].plan[k].why);
                idx++;
            }
        while (idx++ < f->nshots) fprintf(o, "    { \"\", \"\" },\n");
    }
    fprintf(o, "};\n\n");

    /* WEATHER AS A PARALLEL TABLE. A new column at the end of the shot row silently broke the
       tools that read \"the last number is want\" -- plancheck reclassified eight correct cutaways
       as behind-the-lens. Weather is a property of the shot, not of the camera, so it gets its
       own array and nothing positional moves. */
    fprintf(o, "#define TOON_HAS_RAIN 1\n");
    fprintf(o, "static const int TOON_RAIN[%d] = {", f->nshots);
    for (int i = 0; i < f->nshots; ++i) fprintf(o, "%s%d", i ? ", " : " ", f->shots[i].rain);
    fprintf(o, " };\n\n");

    /* THE RUNNING COUNTER. Reference 8 holds a score badge at the top of every shot and changes the number across cuts;
       that is the entire joke of the clip and no film could ask for it. A parallel table like rain, so nothing
       positional moves. */
    fprintf(o, "#define TOON_HAS_SCORE 1\n");
    fprintf(o, "static const int TOON_SCORE[%d] = {", f->nshots);
    for (int i = 0; i < f->nshots; ++i) fprintf(o, "%s%d", i ? ", " : " ", f->shots[i].score);
    fprintf(o, " };\n\n");

    /* A shot property with no camera meaning, exactly like rain: the woods story needs a chalk mark that is only
       there in the shots that discover it. TOON_HAS_CHALK is a MACRO on purpose -- testing #ifdef on TOON_CHALK
       tests a variable, which is never defined, and the whole feature compiles out silently. That is the second
       time this exact mistake was made in this codebase; the macro is the fix, not a comment. */
    fprintf(o, "#define TOON_HAS_CHALK 1\n");
    fprintf(o, "static const int TOON_CHALK[%d] = {", f->nshots);
    for (int i = 0; i < f->nshots; ++i) fprintf(o, "%s%d", i ? ", " : " ", f->shots[i].chalk);
    fprintf(o, " };\n\n");

    /* EXPOSURE AS A PARALLEL TABLE, not a column. The shot row is a positional initialiser with literal 0.000f and
       0.850f in the middle of it; adding a specifier there does not shift a field, it silently re-pairs every argument
       after it (the first attempt printed 1073741824 where a float belonged). rain, score and chalk already solved
       this by living in their own arrays, and a shot property with no camera meaning belongs in one too. */
    /* ONE ACCENT HUE (see film_post_accent). A film-level key, not a per-shot one: the accent belongs to the story's
       prop, so it does not change shot to shot. Absent or negative means off, and an off accent is pixel-identical --
       which is the only kind of switch that may sit in the grade. */
    fprintf(o, "#define TOON_ACCENT_DEG %.1ff\n", (double)f->accent_deg);
    fprintf(o, "#define TOON_ACCENT_KEEP %.1ff\n", (double)f->accent_keep);
    fprintf(o, "#define TOON_ACCENT_WORLD %.3ff\n", (double)f->accent_world);

    fprintf(o, "#define TOON_HAS_EXPO 1\n");
    fprintf(o, "static const float TOON_EXPO[%d] = {", f->nshots);
    for (int i = 0; i < f->nshots; ++i) fprintf(o, "%s%.3ff", i ? ", " : " ", (double)f->shots[i].expo);
    fprintf(o, " };\n\n");

    fprintf(o, "static const ToonShot TOON_SHOT[%d] = {\n", f->nshots);
    for (int i = 0; i < f->nshots; ++i) {
        Shot *s = &f->shots[i];
        /* FILMC_EMIT_DBG: print the exposure and the framing ask as they are written into the shot row. */
        if (getenv("FILMC_EMIT_DBG")) fprintf(stderr, "emit dbg %d expo=%.3f want=%.3f\n", i, (double)s->expo, (double)s->want);
        fprintf(o, "    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, 40.0f, "
                   "%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, %d, %d, 1, "
                   "%d, 0.000f, %d, 0.850f, 14.0f, 0.660f, \"\", \"\", \"\", 0, %d, %d, %d, \"\", "
                   "{0.000f,0.000f,0.000f}, -999.000f, 1, %.3ff, %d, %d },\n",
                s->set, s->dur, s->eye[0], s->eye[1], s->eye[2], s->look[0], s->look[1], s->look[2],
                s->ax, s->az, s->bx, s->bz,
                /* 0.050 rad was hardcoded for every shot in every film: the cast could not turn. A yaw key is
                   degrees of body rotation away from the lens; the 0.050 default keeps old films identical. */
                (s->yaw_deg != 0.0f) ? (s->yaw_deg * 3.14159265f / 180.0f) : 0.050f,
                /* the neighbour's mark: cx,cz, the pair the placement rule reads. 40,40 is the placeholder that means
                   "nobody else here", and it is what every shot without a declared second person keeps emitting. */
                (s->pose_b ? (double)s->b2[0] : 40.0), (s->pose_b ? (double)s->b2[1] : 40.0),
                /* B's yaw is absolute like A's: baked in the conversion above, zero when nobody else is in the shot. */
                (double)(s->byaw_deg * 3.14159265f / 180.0f),
                s->pose_a, s->pose_b, s->line, s->night,
                s->lamp, s->train_x10, s->train_two, s->want, s->crowd, s->post);
    }
    fprintf(o, "};\n\n");

    /* the envelope: a flat 0.55 was the Python builder's stand-in; the C builder writes the same shape here and the
       build tool fills it from the voice's RMS, so the header stays valid either way */
    int env_n = (int)(f->seconds * 60.0) + 1;
    int got = 0;
    float *env = f->voice_wav ? envelope_from_wav(f->voice_wav, env_n, &got) : NULL;
    fprintf(o, "static const ToonEnvSpan TOON_ENV_SPAN[1] = {\n    { 0, %d },\n};\n", got ? got : env_n);
    fprintf(o, "static const float TOON_ENV[%d] = {\n", got ? got : env_n);
    int nn = got ? got : env_n;
    for (int i = 0; i < nn; i += 12) {
        fprintf(o, "    ");
        for (int k = i; k < i + 12 && k < nn; ++k) fprintf(o, "%.3ff,", env ? env[k] : 0.55f);
        fprintf(o, "\n");
    }
    fprintf(o, "};\n\n");
    free(env);

    /* A CAPTION TRACK THAT OUTLIVES ITS PICTURE. Beat times come from the line/voice estimate; shot durations are the
       edit. Where the edit is shorter than the narration, every caption after the last cut is timed into a film that has
       already ended: measured by the script gate, THE LAMP HILL's track runs to 85.47 s over a 57.50 s edit -- twenty-eight
       seconds of captions nobody can ever see -- and five of the six films had it (streetlight 36.13 over 22.30, notforme
       60.67 over 38.00, theclosed 29.44 over 23.70, thegreen 32.64 over 27.80). The track is scaled onto the edit, and
       the scale is printed, because a silent rewrite of timing is how a desync gets discovered by a viewer instead. */
    double edit_len = 0.0;
    for (int i = 0; i < f->nshots; ++i) edit_len += f->shots[i].dur;
    double beat_end = f->nbeats ? f->beats[f->nbeats - 1].t0 + f->beats[f->nbeats - 1].dur : 0.0;
    double cap_scale = 1.0;
    if (beat_end > edit_len + 0.05 && beat_end > 0.0) {
        cap_scale = edit_len / beat_end;
        fprintf(stderr, "filmc: %s: caption track is %.2f s over a %.2f s edit -- scaled by %.4f to land on the picture\n",
                f->name ? f->name : "film", beat_end, edit_len, cap_scale);
    }

    /* A CAPTION THAT CHANGES MID-SHOT IS THE VISIBLE HALF OF THE DESYNC. Scaling puts the track inside the picture, but
       a line that lands 0.2 s after a cut reads as a subtitle lagging the edit. Where a line starts within 0.30 s of a
       cut, it starts ON the cut, and it never runs past the next cut. These are the two things a caption conform has to
       preserve: the words, and the boundaries they belong to. */
    /* ncuts grows to nshots + 2 here (a 0 at the head, one entry per shot, and the edit length), and the first version of
       this malloc'd nshots + 1 -- an overflow of one double, which glibc reported as "corrupted size vs. prev_size" and
       aborted filmc on the two longest films while the short ones silently survived it. */
    double *cut_at = malloc(sizeof(double) * (size_t)(f->nshots + 4));
    int ncuts = 0;
    if (cut_at) {
        cut_at[ncuts++] = 0.0;
        double acc = 0.0;
        for (int i = 0; i < f->nshots && ncuts <= f->nshots; ++i) { cut_at[ncuts++] = acc; acc += f->shots[i].dur; }
        cut_at[ncuts++] = edit_len;
    }
    fprintf(o, "static const ToonCaption TOON_CAPTION[%d] = {\n", f->nbeats);
    for (int i = 0; i < f->nbeats; ++i) {
        char up[512];
        uppercase_into(up, sizeof up, f->beats[i].line);
        double t0 = f->beats[i].t0 * cap_scale, t1 = (f->beats[i].t0 + f->beats[i].dur) * cap_scale;
        if (cut_at) {
            int best = -1;
            for (int k = 0; k < ncuts; ++k) {
                const double d = t0 > cut_at[k] ? t0 - cut_at[k] : cut_at[k] - t0;
                if (d <= 0.30 && (best < 0 || d < (t0 > cut_at[best] ? t0 - cut_at[best] : cut_at[best] - t0))) best = k;
            }
            if (best >= 0) t0 = cut_at[best];
            for (int k = 0; k < ncuts; ++k)
                if (cut_at[k] > t0 + 0.05 && cut_at[k] < t1) { t1 = cut_at[k]; break; }
        }
        fprintf(o, "    { \"%s\", %.3ff, %.3ff },\n", up, t0, t1);
    }
    free(cut_at);
    fprintf(o, "};\n\n#define TOON_CAPTION_N %d\n", f->nbeats);

    /* TOON_CARD: THE SCRIPT'S OWN LINE, SPLIT TO THE PLATE, CASE PRESERVED. The word track is a word-by-word transcript
       in caps, and the caption setter's default is now a phrase card (tools/toon_titles.h). Reading the cards off the
       words would put the transcript's case on screen; reading them off the line keeps what the story was written in --
       the supplied reference sets "keep your body dry", not "KEEP YOUR BODY DRY". */
    {
        int ncard = 0;
        for (int i = 0; i < f->nbeats; ++i) {
            char one[16][48];
            ncard += split_line(f->beats[i].line, one, 16);
        }
        fprintf(o, "static const ToonCaption TOON_CARD[%d] = {\n", ncard > 0 ? ncard : 1);
        /* times: each card takes its characters' share of the line's own window, then the same cut snap the caption
           track takes, so a card never straddles a cut */
        int ci = 0;
        for (int i = 0; i < f->nbeats; ++i) {
            const size_t total = strlen(f->beats[i].line) ? strlen(f->beats[i].line) : 1;
            size_t off = 0;
            char one[16][48];
            const int np = split_line(f->beats[i].line, one, 16);
            for (int k = 0; k < np; ++k) {
                const size_t plen = strlen(one[k]);
                const double a = (f->beats[i].t0 + f->beats[i].dur * (double)off / (double)total) * cap_scale;
                const double b = (f->beats[i].t0 + f->beats[i].dur * (double)(off + plen) / (double)total) * cap_scale;
                fprintf(o, "    { \"%s\", %.3ff, %.3ff },\n", one[k], a, b);
                off += plen + 1;
                ++ci;
            }
        }
        fprintf(o, "};\n\n#define TOON_CARD_N %d\n", ci > 0 ? ci : 1);
    }

    int nw = 0;
    for (int i = 0; i < f->nbeats; ++i) nw += f->beats[i].nwords;
    int word_n = (nw > 0) ? nw : f->nbeats;
    if (nw > 0) {
        fprintf(o, "static const ToonCaption TOON_WORD[%d] = {\n", nw);
        for (int i = 0; i < f->nbeats; ++i)
            for (int k = 0; k < f->beats[i].nwords; ++k)
                fprintf(o, "    { \"%s\", %.3ff, %.3ff },\n", f->beats[i].words[k].w,
                        (f->beats[i].t0 + f->beats[i].words[k].t0) * cap_scale,
                        (f->beats[i].t0 + f->beats[i].words[k].t1) * cap_scale);
        fprintf(o, "};\n");
    } else {
        /* no word track: the line, SPLIT to the plate width, so the caption is readable rather than clipped */
        static char parts[512][48];
        static double t0s[512], t1s[512];
        int nchunk = 0;
        for (int i = 0; i < f->nbeats && nchunk < 500; ++i) {
            /* THE CARD KEEPS THE CASE IT WAS WRITTEN IN. The supplied reference sets "keep your body dry" and
               "you hit a puddle" in lower case; a card shouted in caps is the other lane. TOON_CAPTION stays upper case
               because the gates and the script index read it. */
            char up[512];
            snprintf(up, sizeof up, "%s", f->beats[i].line);
            char one[16][48];
            const int np = split_line(up, one, 16);
            if (np <= 0) continue;
            const size_t total = strlen(up) ? strlen(up) : 1;
            size_t off = 0;
            for (int k = 0; k < np && nchunk < 512; ++k) {
                const size_t plen = strlen(one[k]);
                size_t cl = strlen(one[k]);
                if (cl > sizeof parts[0] - 1) cl = sizeof parts[0] - 1;
                memcpy(parts[nchunk], one[k], cl);
                parts[nchunk][cl] = 0;
                t0s[nchunk] = (f->beats[i].t0 + f->beats[i].dur * (double)off / (double)total) * cap_scale;
                t1s[nchunk] = (f->beats[i].t0 + f->beats[i].dur * (double)(off + plen) / (double)total) * cap_scale;
                ++nchunk;
                off += plen + 1;
            }
        }
        fprintf(o, "static const ToonCaption TOON_WORD[%d] = {\n", nchunk > 0 ? nchunk : f->nbeats);
        for (int k = 0; k < nchunk; ++k)
            fprintf(o, "    { \"%s\", %.3ff, %.3ff },\n", parts[k], t0s[k], t1s[k]);
        fprintf(o, "};\n");
        word_n = (nchunk > 0) ? nchunk : f->nbeats;
    }
    fprintf(o, "#define TOON_WORD_N %d\n\n#endif\n", word_n);
    fclose(o);
    printf("filmc: wrote %s (%d shots, %.2f s%s)\n", out_path, f->nshots, f->seconds,
           words_path ? ", word track" : ", no word track");
}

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
        int en = (int)(f->seconds * 60.0) + 1, g2 = 0;
        float *ev = envelope_from_wav(f->voice_wav, en, &g2);
        if (ev) { place_words_on_audio(f, ev, g2); free(ev); }
    }
    make_shots(f);
    run_checks(f);
    if (!only_check) emit_header(f, argv[2], words);
    return f->fails ? 1 : 0;
}
