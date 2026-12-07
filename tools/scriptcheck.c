/* scriptcheck -- invariants for every generated *_script.h, without rendering a frame.  (C11 replacement for
 * tools/toon_script_check.py)
 *
 * Every check here exists because the bug has already happened once:
 *   * a beat that mapped to the same transcript word as its neighbour gave two shots the same start, and the host
 *     rejected the film ("toon: shot 6 rejected") or collapsed twenty shots into 0.45 s stubs;
 *   * two captions sharing a window mean one is never seen;
 *   * a caption longer than the HUD can set runs off the plate;
 *   * shot durations that do not sum to TOON_TOTAL desynchronise captions from picture.
 *
 * usage: scriptcheck [file ...]        (default: every *_script.h in tools)
 * exit 0 only if every file passes; one line per violation.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <math.h>

#define MAX_CAPTION 24   /* the HUD plate fits this at 28 px type in 404 px before it clips */
#define MIN_SHOT 0.30f   /* a cut shorter than this reads as a dropped frame */

static char *slurp(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)sz + 1);
    if (!b) { fclose(f); return NULL; }
    size_t got = fread(b, 1, (size_t)sz, f);
    b[got] = 0;
    fclose(f);
    if (n) *n = got;
    return b;
}

static int check(const char *path)
{
    size_t n = 0;
    char *src = slurp(path, &n);
    if (!src) { printf("%s: cannot read\n", path); return 1; }

    int errs = 0;
    char *tot = strstr(src, "#define TOON_TOTAL ");
    if (!tot) { printf("%s: no TOON_TOTAL\n", path); free(src); return 1; }
    /* +19, not +20: "#define TOON_TOTAL " is nineteen characters, and skipping twenty ate the leading digit -- a 12.47 s
       film measured as 2.47 s and every caption in it "ran past the end". */
    const float total = strtof(tot + (sizeof "#define TOON_TOTAL " - 1), NULL);

    /* one pass over the lines: shot rows and caption rows are told apart by their first token. The parser is tolerant of
       spacing on purpose -- sscanf with literal commas and braces failed on rows the generator formatted differently, and a
       gate that silently skips rows reports a clean film it never examined. */
    int nshots = 0, ncap = 0;
    float sum = 0.0f, last_end = -1.0f;
    char *work = strdup(src), *save = NULL;
    for (char *line = strtok_r(work, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') ++p;
        if (*p != '{') continue;
        /* A row is a caption only if the quote is the FIRST token after the brace. Searching the whole line for a quote
           made every shot row a caption, because shot rows carry tag strings ("WUBU  [NPC 8]") far to the right -- which
           is how the first version reported "no TOON_SHOT rows" in a header with 41 of them. */
        char *q = p + 1;
        while (*q == ' ') ++q;
        if (*q == '"') {
            char *e = strchr(q + 1, '"');
            if (!e) continue;
            char text[128];
            size_t tl = (size_t)(e - q - 1);
            if (tl >= sizeof text) tl = sizeof text - 1;
            memcpy(text, q + 1, tl);
            text[tl] = 0;
            char *n1 = e + 1;
            while (*n1 && (*n1 == ',' || *n1 == ' ')) ++n1;
            float a = strtof(n1, &n1);
            /* the generator writes `1.20f, 3.40f`; a row without the suffix is not a caption row and must be skipped, not
               guessed at -- the first version invented 0.00..0.00 rows out of struct literals and called 198 of them
               errors. */
            while (*n1 == ' ') ++n1;
            if (*n1 != 'f') continue;
            ++n1;
            while (*n1 == ' ' || *n1 == ',') ++n1;
            float b = strtof(n1, &n1);
            while (*n1 == ' ') ++n1;
            if (*n1 != 'f') continue;
            ++ncap;
            if (b <= a) { printf("%s: caption \"%s\" ends before it starts (%.2f..%.2f)\n", path, text, a, b); ++errs; }
            if (a < last_end - 0.001f) {
                printf("%s: caption \"%s\" starts at %.2f, before the previous one ends at %.2f\n", path, text, a, last_end);
                ++errs;
            }
            if ((int)strlen(text) > MAX_CAPTION) {
                printf("%s: caption \"%s\" is %d chars (max %d)\n", path, text, (int)strlen(text), MAX_CAPTION);
                ++errs;
            }
            if (b > total + 0.05f) {
                printf("%s: caption \"%s\" runs past the end of the film (%.2f > %.2f)\n", path, text, b, total);
                ++errs;
            }
            if (b > last_end) last_end = b;
        } else {
            char *n1 = p + 1;
            while (*n1 == ' ') ++n1;
            char *endp = NULL;
            long idx = strtol(n1, &endp, 10);
            if (!endp || endp == n1) continue;
            n1 = endp;
            while (*n1 && (*n1 == ',' || *n1 == ' ')) ++n1;
            float a = strtof(n1, &endp);
            if (!endp || endp == n1) continue;
            /* `d.ddf, {` and nothing else: without the suffix-and-brace test this counted an unrelated array (a sum of
               3508 s in a 59.72 s film) as shot durations. */
            while (*endp == ' ') ++endp;
            if (*endp != 'f') continue;
            ++endp;
            while (*endp == ' ' || *endp == ',') ++endp;
            if (*endp != '{') continue;
            ++nshots;
            sum += a;
            if (a < MIN_SHOT) {
                printf("%s: shot %ld is %.2fs (< %.2f) -- a cut that reads as a dropped frame\n", path, idx, a, MIN_SHOT);
                ++errs;
            }
        }
    }
    free(work);
    if (!nshots) { printf("%s: no TOON_SHOT rows\n", path); ++errs; }
    if (fabsf(sum - total) > 0.02f) {
        printf("%s: shot durations sum to %.2f but TOON_TOTAL is %.2f\n", path, sum, total);
        ++errs;
    }
    if (!ncap) { printf("%s: no captions\n", path); ++errs; }

    static const char *fields[] = { "set", "dur", "cam", "look", "fov", "pose_a", "pose_b", "tag_a", "panel", "mix", "lamp",
                                    "car_x", "stand_on" };
    for (int i = 0; i < (int)(sizeof fields / sizeof fields[0]); ++i)
        if (!strstr(src, fields[i])) { printf("%s: ToonShot is missing \"%s\"\n", path, fields[i]); ++errs; }
    free(src);
    return errs ? 1 : 0;
}

int main(int argc, char **argv)
{
    int bad = 0, seen = 0;
    if (argc > 1) {
        for (int i = 1; i < argc; ++i) { ++seen; bad += check(argv[i]); }
    } else {
        DIR *d = opendir("tools");
        if (!d) { fprintf(stderr, "scriptcheck: no tools/\n"); return 2; }
        struct dirent *e;
        while ((e = readdir(d))) {
            size_t l = strlen(e->d_name);
            if (l > 9 && strcmp(e->d_name + l - 9, "_script.h") == 0) {
                char path[512];
                snprintf(path, sizeof path, "tools/%s", e->d_name);
                ++seen;
                if (check(path)) ++bad; else printf("ok  %s\n", e->d_name);
            }
        }
        closedir(d);
    }
    printf("%d/%d script headers clean\n", seen - bad, seen);
    return bad ? 1 : 0;
}
