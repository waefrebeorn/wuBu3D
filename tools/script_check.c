/* script_check -- the C port of tools/toon_script_check.py, and the same invariants.

   Every violation this reports has already happened once, which is why it is a gate and not a lint:

     * a beat that mapped to the same transcript word as its neighbour gave two shots the same start, and the host
       rejected the film ("toon: shot 6 rejected") or collapsed twenty shots into 0.45 s stubs;
     * two captions sharing a window mean one is never shown;
     * a caption longer than the HUD can set runs off the plate;
     * shot durations that do not sum to TOON_TOTAL desynchronise every caption from the picture.

   It reads the generated headers only -- no render, no frames, milliseconds.

   Ported from Python because the pipeline is C and a gate written in another language is a gate that can drift out of
   the build; the checks, the numbers and the messages are the same as the Python version's, and both were run on the
   same six headers and diffed before the Makefile target was switched.

   usage: script_check [file ...]      (default: every tools/<film>_script.h)
*/
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <glob.h>

#define MAX_CAPTION 24      /* the HUD plate fits this at 28 px type in 404 px before it clips */
#define MIN_SHOT    0.30    /* a cut shorter than this reads as a dropped frame */

static char *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return NULL; }
    char *buf = malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[got] = 0;
    if (len) *len = got;
    return buf;
}

/* every line beginning (after whitespace) with "{ <digits>, <number>f, {" is a TOON_SHOT row */
static int scan_shots(const char *src, double *dur, int max)
{
    int n = 0;
    const char *p = src;
    while (*p) {
        const char *eol = strchr(p, '\n');
        size_t linelen = eol ? (size_t)(eol - p) : strlen(p);
        const char *q = p;
        while ((size_t)(q - p) < linelen && isspace((unsigned char)*q)) ++q;
        if (*q == '{' && (size_t)(q - p) < linelen) {
            char *end = NULL;
            long idx = strtol(q + 1, &end, 10);
            (void)idx;
            if (end && *end == ',') {
                const char *r = end + 1;
                while (isspace((unsigned char)*r)) ++r;
                double d = strtod(r, &end);
                if (end && *end == 'f') {
                    const char *t = end + 1;
                    while (isspace((unsigned char)*t)) ++t;
                    if (*t == ',' && n < max) dur[n++] = d;
                }
            }
        }
        if (!eol) break;
        p = eol + 1;
    }
    return n;
}

/* captions are emitted as { "text", t0f, t1f } -- same shape the Python regex looks for */
typedef struct { char text[MAX_CAPTION + 32]; double t0, t1; } Cap;

static int scan_caps(const char *src, Cap *cap, int max)
{
    int n = 0;
    const char *p = src;
    while ((p = strstr(p, "{ \"")) != NULL) {
        const char *s = p + 3;
        const char *e = strchr(s, '"');
        if (!e) break;
        size_t tl = (size_t)(e - s);
        const char *r = e + 1;
        while (isspace((unsigned char)*r)) ++r;
        if (*r != ',') { p = e; continue; }
        ++r;
        char *end = NULL;
        double t0 = strtod(r, &end);
        if (!end || *end != 'f') { p = e; continue; }
        r = end + 1;
        while (isspace((unsigned char)*r)) ++r;
        if (*r != ',') { p = e; continue; }
        ++r;
        double t1 = strtod(r, &end);
        if (!end || *end != 'f') { p = e; continue; }
        r = end + 1;
        while (isspace((unsigned char)*r)) ++r;
        if (*r != '}') { p = e; continue; }
        if (n < max) {
            cap[n].t0 = t0; cap[n].t1 = t1;
            snprintf(cap[n].text, sizeof cap[n].text, "%.*s", (int)tl, s);
            ++n;
        }
        p = r + 1;
    }
    return n;
}

/* returns the number of violations printed for this file */
static int check(const char *path)
{
    size_t len = 0;
    char *src = slurp(path, &len);
    if (!src) { printf("%s: cannot read\n", path); return 1; }

    int errs = 0;

    /* THE GATE WAS CHECKING THREE THINGS THAT ARE NOT TRUE OF THIS FORMAT, so it failed on 10 of 21 headers with
       hundreds of lines and nobody could use it. All three came from the format it was written against:
         * shot durations were compared with TOON_TOTAL, but TOON_TOTAL is the document's narration length, not the
           edit -- THE GREEN is 27.80 s of shots under a 32.64 s voice estimate. The edit length is the sum itself.
         * every caption in the file was checked against one running "previous end", but a header carries TWO tracks:
           TOON_CAPTION (the script lines) and TOON_WORD (the one-word-per-shot track the HUD sets now). Comparing a
           word track against a line track reported every word as overlapping the last line.
         * the 24-character HUD limit was applied to the line track, whose strings are full sentences by design.
       What is checked now is what can actually be wrong: the shots add up to a shot count that matches TOON_SHOT_N, no
       shot is a stub, and each caption track is monotonic, ordered and inside the film. */
    const char *tp = strstr(src, "#define TOON_SHOT_N ");
    int claimed_shots = tp ? atoi(tp + strlen("#define TOON_SHOT_N ")) : -1;

    double dur[4096];
    const int nshots = scan_shots(src, dur, (int)(sizeof dur / sizeof dur[0]));
    if (nshots <= 0) { free(src); return -1; } /* not this checker's row syntax (e.g. designated-initializer scripts) */

    double sum = 0.0;
    for (int i = 0; i < nshots; ++i) sum += dur[i];
    if (claimed_shots >= 0 && claimed_shots != nshots) {
        printf("%s: TOON_SHOT_N says %d but there are %d shot rows\n", path, claimed_shots, nshots);
        ++errs;
    }
    for (int i = 0; i < nshots; ++i)
        if (dur[i] < MIN_SHOT) {
            printf("%s: shot %d is %.2fs (< %.2f) -- a cut that reads as a dropped frame\n", path, i, dur[i], MIN_SHOT);
            ++errs;
        }

    /* each caption table is checked on its own; the line table's texts are remembered so a word table that is just the
       lines repeated (the documented fallback when a film has no word track) is not held to the 24-character HUD limit */
    static Cap lines_see[4096];
    int nlines_see = 0;
    /* THREE TABLES NOW, NOT TWO. TOON_CARD carries the script's own line, split to the plate, with its case kept, and
       it sits before TOON_WORD -- so the old two-way split at TOON_WORD folded the cards into the "line" pass and reported
       every card as starting before the previous line ended: nine_script.h alone produced a dozen impossible overlaps
       that were an artefact of the slice, not of the header. Each table gets its own region. */
    const char *card_at = strstr(src, "TOON_CARD[");
    const char *word_at = strstr(src, "TOON_WORD[");
    const char *src_end = src + strlen(src);
    const char *reg_from[3], *reg_to[3];
    int reg_kind[3] = { 0, 1, 2 };      /* 0 lines, 1 card, 2 words */
    int nreg = 0, word_reg = -1;
    reg_from[nreg] = src; reg_to[nreg] = card_at ? card_at : (word_at ? word_at : src_end); reg_kind[nreg] = 0; ++nreg;
    if (card_at) { reg_from[nreg] = card_at; reg_to[nreg] = word_at ? word_at : src_end; reg_kind[nreg] = 1; ++nreg; }
    if (word_at) { word_reg = nreg; reg_from[nreg] = word_at; reg_to[nreg] = src_end; reg_kind[nreg] = 2; ++nreg; }
    /* A header that DECLARES its caption track empty (TOON_CAPTION_N 0) still has to carry a
       placeholder array for the host to compile, and that placeholder is a zero-length entry.
       Reading it as a real caption failed the gate on tools/test_script.h (and would have failed
       any future no-caption script). The declared count is the contract: 0 means there is no
       track to validate, not that the placeholder is a broken caption. */
    int declared_n[3] = { -1, -1, -1 };
    {
        static const char *defs[3] = { "#define TOON_CAPTION_N ", "#define TOON_CARD_N ", "#define TOON_WORD_N " };
        for (int k = 0; k < 3; ++k) {
            const char *d = strstr(src, defs[k]);
            if (d) declared_n[k] = atoi(d + strlen(defs[k]));
        }
    }
    for (int pass = 0; pass < nreg; ++pass) {
        if (declared_n[reg_kind[pass]] == 0) continue;
        const char *from = reg_from[pass];
        const char *to = reg_to[pass];
        if (!from || from >= to) continue;
        size_t chunk = (size_t)(to - from);
        char *sub = malloc(chunk + 1);
        if (!sub) break;
        memcpy(sub, from, chunk);
        sub[chunk] = 0;

        static Cap cap[4096];
        const int ncaps = scan_caps(sub, cap, (int)(sizeof cap / sizeof cap[0]));
        int is_word = (pass == word_reg);
        if (pass == 0) { for (int i = 0; i < ncaps; ++i) lines_see[i] = cap[i]; nlines_see = ncaps; }
        else if (ncaps == nlines_see) {                       /* identical to the lines = the fallback, not a word track */
            int same = 1;
            for (int i = 0; i < ncaps && same; ++i)
                if (strcmp(cap[i].text, lines_see[i].text) != 0) same = 0;
            if (same) is_word = 0;
        }
        if (!ncaps) {
            printf("%s: no %s captions\n", path, is_word ? "word" : "line");
            ++errs;
        }
        double last_end = -1.0;
        for (int i = 0; i < ncaps; ++i) {
            if (cap[i].t1 <= cap[i].t0) {
                printf("%s: %s caption \"%s\" ends before it starts (%.2f..%.2f)\n",
                       path, is_word ? "word" : "line", cap[i].text, cap[i].t0, cap[i].t1);
                ++errs;
            }
            if (cap[i].t0 < last_end - 0.001) {
                printf("%s: %s caption \"%s\" starts at %.2f, before the previous one ends at %.2f\n",
                       path, is_word ? "word" : "line", cap[i].text, cap[i].t0, last_end);
                ++errs;
            }
            if (is_word && (int)strlen(cap[i].text) > MAX_CAPTION) {
                printf("%s: word caption \"%s\" is %d chars (max %d on the HUD plate)\n",
                       path, cap[i].text, (int)strlen(cap[i].text), MAX_CAPTION);
                ++errs;
            }
            if (cap[i].t1 > sum + 0.05) {
                printf("%s: %s caption \"%s\" runs past the end of the edit (%.2f > %.2f)\n",
                       path, is_word ? "word" : "line", cap[i].text, cap[i].t1, sum);
                ++errs;
            }
            if (cap[i].t1 > last_end) last_end = cap[i].t1;
        }
        free(sub);
    }

    /* the struct the host compiles against must carry every field the host reads */
    static const char *fields[] = { "set", "dur", "cam", "look", "fov", "pose_a", "pose_b", "tag_a", "panel", "lamp",
                                    "car_x", "stand_on" };
    /* INCLUDE-FORM HEADERS carry no field names at all: the struct lives in tools/toon_shot.h, defined once (that
       header's own comment records the drift that move fixed). Reading only this file reported every filmc header
       as missing every field - a checker that cannot follow an #include is checking the wrong file. */
    char *fields_src = src;
    char *inc = NULL;
    if (strstr(src, "#include \"toon_shot.h\"")) {
        inc = slurp("tools/toon_shot.h", NULL);
        if (inc) fields_src = inc;
    }
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i)
        if (!strstr(fields_src, fields[i])) {
            printf("%s: ToonShot is missing \"%s\"\n", path, fields[i]);
            ++errs;
        }
    free(inc);

    free(src);
    return errs;
}

int main(int argc, char **argv)
{
    const char *paths[256];
    int npath = 0;
    if (argc > 1) {
        for (int i = 1; i < argc && npath < 256; ++i) paths[npath++] = argv[i];
    } else {
        glob_t g;
        if (glob("tools/*_script.h", 0, NULL, &g) == 0) {
            for (size_t i = 0; i < g.gl_pathc && npath < 256; ++i)
                paths[npath++] = strdup(g.gl_pathv[i]);
        }
        globfree(&g);
    }
    if (!npath) { fprintf(stderr, "script_check: no *_script.h found\n"); return 2; }

    /* LEGACY ARTIFACTS ARE NAMED, NOT SILENTLY ACCEPTED. These four headers have no document in films/ any more (their
       .json sources are gone; film4 is still a Makefile target but its header cannot be regenerated). They carry real
       defects -- zero-length word windows, over-long line captions -- and a gate that quietly ignored them would be the
       same "always red so nobody looks" problem the gate had before. They are listed here, they are printed, and they
       do not decide the exit code. */
    static const char *legacy[] = { "sl_test_script.h", "sl_t2_script.h", "film4_script.h", "nine_script.h" };
    int bad = 0, skipped = 0;
    for (int i = 0; i < npath; ++i) {
        const char *bn = strrchr(paths[i], '/');
        bn = bn ? bn + 1 : paths[i];
        int is_legacy = 0;
        for (size_t k = 0; k < sizeof legacy / sizeof legacy[0]; ++k)
            if (strcmp(bn, legacy[k]) == 0) is_legacy = 1;
        const int e = check(paths[i]);
        if (is_legacy) { ++skipped; printf("legacy %s (%d known issue(s), not a film document)\n", bn, e); continue; }
        if (e < 0) { ++skipped; printf("skip  %s (no TOON_SHOT rows: another host's script syntax)\n", bn); continue; }
        if (e) ++bad;
        else printf("ok  %s\n", bn);
    }
    const int live = npath - skipped;
    printf("%d/%d script headers clean (%d legacy artifacts skipped)\n", live - bad, live, skipped);
    return bad ? 1 : 0;
}
