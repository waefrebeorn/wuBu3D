/* filmsay — speech for a film, with no interpreter anywhere in the path.
 *
 * The last Python step in the build was edge_tts, which is a Python network client. This speaks a film with piper: an
 * ONNX voice model run by a C++ binary with no runtime beyond the libraries shipped beside it, offline, and fast (the
 * model reports a real-time factor around 0.06, so forty seconds of narration takes about three).
 *
 * What it writes:
 *   <work>/lNN.wav     each line, trimmed of the synthesiser's lead-in and tail
 *   <work>/voice.wav   the whole narration: every line, and only the gaps the script asked for
 *   <work>/lines.txt   line, start, duration, gap, text  -- the manifest the rest of the build reads
 *   <work>/words.txt   "start end WORD" per word, for cuts and captions
 *
 * WORD TIMES ARE ESTIMATED, and the estimate is stated rather than hidden: piper 1.1 does not emit boundaries, so each
 * line's measured duration is divided between its words by syllable weight. That is close enough to place a cut inside a
 * line, and it is NOT a measurement -- docs and the QA gate must treat a cut-on-word pass from this table as an estimate
 * until whisper.cpp replaces it.
 *
 * usage: filmsay <film.json> <work-dir> [--piper dir] [--model file] [--rate 1.0]
 */
/* strtok_r IS NOT DECLARED BY <string.h> IN STRICT C11. Without a POSIX feature level the compiler meets the name
   inside a for-init, decides it is an implicitly declared function, and -Wpedantic reports "declaration of non-variable
   'strtok_r' in for loop initial declaration" -- which is how this file sat failing `make pedantic`, and with it the
   whole `make check` chain, behind a pointer that looked fine. */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE  /* putenv/setenv declarations (GCC 14 errors on implicit decls) */
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FSAY_FS_READ 32768.0 /* int16 read scale (write scale 32767 stays separate) */
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdlib.h>

#define MAXL 512

/* ------------------------------------------------------------------ JSON */
typedef struct JVal {
    struct JVal **items;
    char **keys;
    int n;
    double num;
    char *str;
    int is_str, is_num, is_arr, is_obj;
} JVal;

static const char *P;
static void *xmalloc(size_t n)
{
    void *p = calloc(1, n ? n : 1);
    if (!p) { fprintf(stderr, "filmsay: out of memory\n"); exit(2); }
    return p;
}
static void j_fail(const char *m)
{
    fprintf(stderr, "filmsay: JSON error: %s near '%.20s'\n", m, P ? P : "");
    exit(2);
}
static void j_ws(void) { while (*P && isspace((unsigned char)*P)) P++; }

static JVal *j_val(void);

static char *j_string(void)
{
    if (*P != '"') j_fail("expected string");
    ++P;
    size_t cap = 32, n = 0;
    char *s = xmalloc(cap);
    while (*P && *P != '"') {
        char c = *P++;
        if (c == '\\') {
            char e = *P++;
            c = e == 'n' ? '\n' : e == 't' ? '\t' : e;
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
    if (!*P) j_fail("unexpected end");
    JVal *v = xmalloc(sizeof *v);
    if (*P == '{') {
        ++P; v->is_obj = 1;
        j_ws();
        if (*P == '}') { ++P; return v; }
        for (;;) {
            j_ws();
            char *k = j_string();
            j_ws();
            if (*P != ':') j_fail("expected ':'");
            ++P;
            JVal *it = j_val();
            v->keys = realloc(v->keys, sizeof(char *) * (size_t)(v->n + 1));
            v->items = realloc(v->items, sizeof(JVal *) * (size_t)(v->n + 1));
            v->keys[v->n] = k;
            v->items[v->n++] = it;
            j_ws();
            if (*P == ',') { ++P; continue; }
            if (*P == '}') { ++P; return v; }
            j_fail("expected ',' or '}'");
        }
    }
    if (*P == '[') {
        ++P; v->is_arr = 1;
        j_ws();
        if (*P == ']') { ++P; return v; }
        for (;;) {
            JVal *it = j_val();
            v->items = realloc(v->items, sizeof(JVal *) * (size_t)(v->n + 1));
            v->items[v->n++] = it;
            j_ws();
            if (*P == ',') { ++P; continue; }
            if (*P == ']') { ++P; return v; }
            j_fail("expected ',' or ']'");
        }
    }
    if (*P == '"') { JVal *s = xmalloc(sizeof *s); s->is_str = 1; s->str = j_string(); return s; }
    {
        char *end = NULL;
        double d = strtod(P, &end);
        if (end == P) j_fail("expected value");
        P = end;
        v->is_num = 1;
        v->num = d;
        return v;
    }
}

static JVal *j_get(const JVal *o, const char *k)
{
    if (!o || !o->is_obj) return NULL;
    for (int i = 0; i < o->n; ++i) if (!strcmp(o->keys[i], k)) return o->items[i];
    return NULL;
}

/* ------------------------------------------------------------------ wav */
typedef struct { short *pcm; long n; int rate, ch; } Wav;

static uint32_t fs_rd16le(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t fs_rd32le(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

static Wav wav_read(const char *path)
{
    Wav w = { 0, 0, 0, 0 };
    FILE *f = fopen(path, "rb");
    if (!f) return w;
    unsigned char h[12];
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) { fclose(f); return w; }
    long data_off = -1, data_len = 0;
    for (;;) {
        unsigned char c[8];
        if (fread(c, 1, 8, f) != 8) break;
        uint32_t sz = fs_rd32le(c + 4);
        if (!memcmp(c, "fmt ", 4)) {
            unsigned char b[16];
            if (fread(b, 1, 16, f) != 16) break;
            w.ch = (int)fs_rd16le(b + 2);
            w.rate = (int)fs_rd32le(b + 4);
            if (sz > 16) fseek(f, (long)(sz - 16), SEEK_CUR);
        } else if (!memcmp(c, "data", 4)) {
            data_off = ftell(f);
            data_len = (long)sz;
            fseek(f, (long)sz, SEEK_CUR);
        } else {
            fseek(f, (long)sz + (long)(sz & 1), SEEK_CUR);
        }
    }
    if (data_off < 0 || w.ch < 1) { fclose(f); return w; }
    fseek(f, data_off, SEEK_SET);
    w.n = data_len / (2 * w.ch);
    w.pcm = xmalloc((size_t)w.n * sizeof(short));
    if (fread(w.pcm, sizeof(short), (size_t)w.n * (size_t)w.ch, f) == 0) { /* empty is fine */ }
    fclose(f);
    return w;
}

static void wav_write(const char *path, const short *pcm, long n, int rate, int ch)
{
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "filmsay: cannot write %s\n", path); exit(2); }
    uint32_t data = (uint32_t)(n * ch * 2), riff = 36 + data, sixteen = 16, rate32 = (uint32_t)rate;
    uint16_t fmt = 1, ch16 = (uint16_t)ch, align = (uint16_t)(ch * 2), bits = 16;
    uint32_t byte_rate = rate32 * ch16 * 2;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f);
    fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&sixteen, 4, 1, f); fwrite(&fmt, 2, 1, f);
    fwrite(&ch16, 2, 1, f); fwrite(&rate32, 4, 1, f);
    fwrite(&byte_rate, 4, 1, f); fwrite(&align, 2, 1, f);
    fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    fwrite(pcm, 2, (size_t)n * (size_t)ch, f);
    fclose(f);
}

/* ------------------------------------------------------------- trimming */
/* THE SYNTHESISER PADS EVERY LINE. piper leaves a lead-in and a tail at about -60 dB, and a concatenation that keeps them
   puts a 0.4 s pause where the script asked for 0.3 s, which is how a 38 s film becomes 45. Trim at -45 dB RMS over 10 ms
   windows, keeping 30 ms of the tail so plosives are not cut. */
static void trim_bounds(const Wav *w, long *a, long *b)
{
    const double thr = 0.0056;            /* -45 dBFS */
    long win = w->rate / 100;             /* 10 ms */
    long first = -1, last = -1;
    for (long i = 0; i + win < w->n; i += win) {
        double s = 0;
        for (long k = 0; k < win; ++k) {
            double v = w->pcm[(i + k) * w->ch] / FSAY_FS_READ;
            s += v * v;
        }
        if (sqrt(s / (double)win) > thr) { if (first < 0) first = i; last = i + win; }
    }
    if (first < 0) { *a = 0; *b = w->n; return; }
    long tail = w->rate / 33;
    *a = first > 0 ? first : 0;
    *b = (last + tail < w->n) ? last + tail : w->n;
}

/* ---------------------------------------------------------------- speech */
static int run_piper(const char *piper_dir, const char *model, const char *text, const char *out, double rate)
{
    char bin[MAXL], mdl[MAXL], rbuf[32];
    snprintf(bin, sizeof bin, "%s/piper", piper_dir);
    snprintf(mdl, sizeof mdl, "%s", model);
    snprintf(rbuf, sizeof rbuf, "%f", 1.0 / (rate > 0.1 ? rate : 1.0));   /* piper's length_scale: >1 is slower */

    int fds[2];
    if (pipe(fds) != 0) return 1;
    pid_t pid = fork();
    if (pid < 0) return 1;
    if (pid == 0) {
        dup2(fds[0], 0);
        close(fds[0]); close(fds[1]);
        /* piper's libraries live beside its binary; the loader needs to be told, and setting it here keeps the caller's
           environment out of it */
        char libpath[MAXL * 2];
        snprintf(libpath, sizeof libpath, "LD_LIBRARY_PATH=%s", piper_dir);
        putenv(libpath);
        execl(bin, bin, "-m", mdl, "-f", out, "--length_scale", rbuf, (char *)NULL);
        _exit(127);
    }
    close(fds[0]);
    size_t len = strlen(text);
    if (write(fds[1], text, len) < 0) { /* the child may have exited early */ }
    write(fds[1], "\n", 1);
    close(fds[1]);
    int st = 0;
    waitpid(pid, &st, 0);
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : 1;
}

/* syllable weight, so a long word gets more of the line's time than "to" */
static int syllables(const char *w)
{
    int n = 0, prev_v = 0;
    for (const char *p = w; *p; ++p) {
        char c = (char)tolower((unsigned char)*p);
        int v = (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y');
        if (v && !prev_v) n++;
        prev_v = v;
    }
    return n < 1 ? 1 : n;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: filmsay <film.json> <work-dir> [--piper dir] [--model file] [--rate r]\n");
        return 1;
    }
    const char *film_json = argv[1];
    const char *work = argv[2];
    /* TTS toolchain paths: WU_PIPER_DIR / WU_PIPER_MODEL env, else the box defaults below the
       toolchain root (WU_TOOLCHAIN, default ../../shitpost-box relative to the data root). */
    char piper_buf[4096], model_buf[4096];
    const char *toolchain = getenv("WU_TOOLCHAIN");
    const char *piper_dir = getenv("WU_PIPER_DIR");
    const char *model = getenv("WU_PIPER_MODEL");
    if (!piper_dir) {
        snprintf(piper_buf, sizeof piper_buf, "%s/tts/piper", toolchain ? toolchain : "/opt/data/shitpost-box");
        piper_dir = piper_buf;
    }
    if (!model) {
        snprintf(model_buf, sizeof model_buf, "%s/tts/en_US-lessac-medium.onnx", toolchain ? toolchain : "/opt/data/shitpost-box");
        model = model_buf;
    }
    double rate = 1.0;
    for (int i = 3; i < argc; ++i) {
        if (!strcmp(argv[i], "--piper") && i + 1 < argc) piper_dir = argv[++i];
        else if (!strcmp(argv[i], "--model") && i + 1 < argc) model = argv[++i];
        else if (!strcmp(argv[i], "--rate") && i + 1 < argc) rate = atof(argv[++i]);
    }
    mkdir(work, 0775);

    FILE *fh = fopen(film_json, "rb");
    if (!fh) { fprintf(stderr, "filmsay: cannot open %s\n", film_json); return 2; }
    fseek(fh, 0, SEEK_END);
    long len = ftell(fh);
    fseek(fh, 0, SEEK_SET);
    char *buf = xmalloc((size_t)len + 1);
    if (fread(buf, 1, (size_t)len, fh) != (size_t)len) { fprintf(stderr, "filmsay: short read\n"); return 2; }
    buf[len] = 0;
    fclose(fh);
    P = buf;
    JVal *root = j_val();
    JVal *beats = j_get(root, "beats");
    if (!beats || !beats->is_arr || beats->n == 0) { fprintf(stderr, "filmsay: no beats\n"); return 2; }

    /* every line is spoken at the model's 22.05 kHz, then the result is resampled once to the mix rate */
    const int OUT_RATE = 24000;
    char path[MAXL], linepath[MAXL];
    long total = 0;
    typedef struct { double gap; char *text; Wav w; long a, b; } Line;
    Line *lines = xmalloc(sizeof(Line) * (size_t)beats->n);
    int nl = 0;

    for (int i = 0; i < beats->n; ++i) {
        JVal *b = beats->items[i];
        JVal *jt = j_get(b, "line");
        JVal *jg = j_get(b, "gap");
        lines[nl].text = (jt && jt->is_str) ? jt->str : (char *)"";
        lines[nl].gap = (jg && jg->is_num) ? jg->num : 0.0;
        snprintf(path, sizeof path, "%s/l%02d.wav", work, nl);
        if (run_piper(piper_dir, model, lines[nl].text, path, rate) != 0) {
            fprintf(stderr, "filmsay: piper failed on line %d: %s\n", nl + 1, lines[nl].text);
            return 3;
        }
        lines[nl].w = wav_read(path);
        if (!lines[nl].w.pcm || lines[nl].w.rate <= 0) { fprintf(stderr, "filmsay: no audio for line %d\n", nl + 1); return 3; }
        trim_bounds(&lines[nl].w, &lines[nl].a, &lines[nl].b);
        total += lines[nl].b - lines[nl].a;
        nl++;
    }

    /* resample to OUT_RATE with linear interpolation: the model is 22.05 kHz, the mix is 24 kHz, and a mismatch here
       shows up later as a film whose audio drifts against its own shot table */
    double factor = (double)OUT_RATE / lines[0].w.rate;
    long out_frames = 0;
    long *res_n = xmalloc(sizeof(long) * (size_t)nl);
    for (int i = 0; i < nl; ++i) {
        res_n[i] = (long)((lines[i].b - lines[i].a) * factor);
        out_frames += res_n[i] + (long)(lines[i].gap * OUT_RATE);
    }

    short *mix = xmalloc((size_t)out_frames * sizeof(short));
    FILE *lines_txt = fopen((snprintf(path, sizeof path, "%s/lines.txt", work), path), "w");
    FILE *words_txt = fopen((snprintf(path, sizeof path, "%s/words.txt", work), path), "w");
    if (!lines_txt || !words_txt) { fprintf(stderr, "filmsay: cannot write manifests in %s\n", work); return 3; }

    long pos = 0;
    double t = 0;
    for (int i = 0; i < nl; ++i) {
        long in_n = lines[i].b - lines[i].a;
        double dur = (double)in_n / lines[i].w.rate;
        for (long s = 0; s < res_n[i]; ++s) {
            double src = lines[i].a + (double)s / factor;
            long i0 = (long)src;
            double frac = src - i0;
            long i1 = i0 + 1 < lines[i].w.n ? i0 + 1 : i0;
            double v0 = lines[i].w.pcm[i0 * lines[i].w.ch] / FSAY_FS_READ;
            double v1 = lines[i].w.pcm[i1 * lines[i].w.ch] / FSAY_FS_READ;
            double v = v0 + (v1 - v0) * frac;
            mix[pos++] = (short)lrint(fmax(-1.0, fmin(1.0, v)) * 32767.0);
        }
        /* word times: the line's measured duration divided by syllable weight, which is an ESTIMATE and says so */
        {
            char *copy = xmalloc(strlen(lines[i].text) + 1);
            strcpy(copy, lines[i].text);
            int nw = 0;
            double *wgt = xmalloc(sizeof(double) * (size_t)(strlen(copy) / 2 + 2));
            char *tok[MAXL];
            char *save = NULL;
            for (char *w = strtok_r(copy, " \t", &save); w && nw < MAXL; w = strtok_r(NULL, " \t", &save)) {
                tok[nw] = w;
                wgt[nw] = syllables(w);
                nw++;
            }
            double sum = 0;
            for (int k = 0; k < nw; ++k) sum += wgt[k];
            double wt = t;
            for (int k = 0; k < nw; ++k) {
                double d = dur * (wgt[k] / (sum > 0 ? sum : 1));
                char up[64];
                size_t m = 0;
                for (; tok[k][m] && m + 1 < sizeof up; ++m) up[m] = (char)toupper((unsigned char)tok[k][m]);
                up[m] = 0;
                for (char *p = up; *p; ++p) if (!isalnum((unsigned char)*p) && *p != '\'') *p = 0;
                fprintf(words_txt, "%.3f %.3f %s\n", wt, wt + d, up);
                wt += d;
            }
            free(wgt);
            free(copy);
        }
        fprintf(lines_txt, "%d %.3f %.3f %.3f %s\n", i, t, dur, lines[i].gap, lines[i].text);
        pos += (long)(lines[i].gap * OUT_RATE);
        t += dur + lines[i].gap;
    }
    fclose(lines_txt);
    fclose(words_txt);

    snprintf(path, sizeof path, "%s/voice.wav", work);
    wav_write(path, mix, out_frames, OUT_RATE, 1);
    printf("filmsay: %d lines, %.2f s, %d Hz mono -> %s\n", nl, t, OUT_RATE, path);
    for (int i = 0; i < nl; ++i) free(lines[i].w.pcm);
    free(lines); free(mix); free(buf);
    return 0;
}
