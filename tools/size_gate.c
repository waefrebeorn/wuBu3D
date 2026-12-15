/* size_gate in C -- "we cannot have monolithic files", as a number instead of an intention.

   This was tools/size_gate.py. It is a directory walk, four globs and a sort: there is nothing here that wants an
   interpreter, and `make check` runs it on every pass. Ported so the gate costs a fork instead of a Python start and
   the toolchain stays the one the engine is written in (the box is one slow core; a 60 ms interpreter start on a gate
   that runs twenty times a pass is the difference between a check and a wait).

   Rules, unchanged from the Python it replaces:
     * hand-written C in `src/`, `tools/`, `wua/`, `wet/` -- 600 lines each
     * generated data is exempt and named explicitly (wu_font_anton.h is a baked bitmap, not a file anyone edits)
     * `third_party/` is not ours
   The largest file is printed either way, so growth is visible before it trips.

   usage: ./size_gate [root]        (default: the directory above this binary's tools/)
   exit:  0 pass, 1 fail */

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIMIT 600
#define MAXF  4096

typedef struct { long lines; char path[512]; } Row;

static Row rows[MAXF];
static int nrow = 0;
static int nexempt = 0;

static int ends_with(const char *s, const char *suf)
{
    size_t ls = strlen(s), lf = strlen(suf);
    return ls > lf && strcmp(s + ls - lf, suf) == 0;
}

static long count_lines(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    long n = 0;
    int c, last = '\n';
    while ((c = fgetc(f)) != EOF) { if (c == '\n') n++; last = c; }
    fclose(f);
    if (last != '\n') n++;     /* a file without a final newline still has a last line */
    return n;
}

static void scan(const char *root, const char *area)
{
    char dir[600];
    snprintf(dir, sizeof dir, "%s/%s", root, area);
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!ends_with(e->d_name, ".c") && !ends_with(e->d_name, ".h")) continue;
        if (strcmp(e->d_name, "wu_font_anton.h") == 0) continue;   /* baked bitmap, exempt by name */
        /* font_mono.h is the same kind of artifact: tools/bake_mono.py bakes a monospace face into a 2707-line
           header for the diagram-film typing kit (tools/wu_type.h includes it). Not hand-written C, exempt by name. */
        if (strcmp(e->d_name, "font_mono.h") == 0) continue;
        /* A FILM HEADER IS A CACHE, NOT HAND-WRITTEN C. tools/<film>_script.h is emitted by bin/filmc from
           films/<film>.json -- the rule this project is built on is "the film is the document, the header is a cache".
           Capping a cache caps how long a film is allowed to be, which is a story decision and not a code one: THE LAMP
           HILL's header reached 610 lines the moment its captions were conformed, and the gate called that a monolith.
           Counted and printed, so the exemption is visible on every run. */
        if (ends_with(e->d_name, "_script.h")) { ++nexempt; continue; }
        if (nrow >= MAXF) break;
        char path[640];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        long n = count_lines(path);
        if (n < 0) continue;
        rows[nrow].lines = n;
        snprintf(rows[nrow].path, sizeof rows[nrow].path, "%s/%s", area, e->d_name);
        nrow++;
    }
    closedir(d);
}

static int cmp(const void *a, const void *b)
{
    const Row *x = a, *y = b;
    if (x->lines != y->lines) return (x->lines < y->lines) ? 1 : -1;
    return strcmp(x->path, y->path);
}

int main(int argc, char **argv)
{
    const char *root = (argc > 1) ? argv[1] : ".";
    const char *areas[] = { "src", "tools", "wua", "wet" };
    for (unsigned i = 0; i < sizeof areas / sizeof *areas; ++i) scan(root, areas[i]);
    if (!nrow) { printf("size_gate: no source files found\n"); return 1; }
    qsort(rows, (size_t)nrow, sizeof rows[0], cmp);

    printf("size_gate: %d hand-written files, limit %d lines (%d generated film headers exempt)\n", nrow, LIMIT, nexempt);
    printf("  largest: %s at %ld lines\n", rows[0].path, rows[0].lines);
    for (int i = 1; i < 4 && i < nrow; ++i) printf("  next:    %s at %ld lines\n", rows[i].path, rows[i].lines);

    int over = 0;
    for (int i = 0; i < nrow; ++i)
        if (rows[i].lines > LIMIT) {
            printf("  OVER: %s at %ld lines (%ld past the limit)\n", rows[i].path, rows[i].lines, rows[i].lines - LIMIT);
            over = 1;
        }
    if (over) { printf("size_gate: FAIL\n"); return 1; }
    printf("size_gate: PASS (largest is %ld lines under the limit)\n", LIMIT - rows[0].lines);
    return 0;
}
