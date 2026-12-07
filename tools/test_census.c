/* test_census -- is every test function in the tree actually reachable from test_all()?
 *
 * The failure this exists for: a test file lands in src/, is compiled and linked, and is never called -- so it contributes
 * nothing while the suite's reported total quietly means something else.
 *
 * Reachability, not a direct call: wu_test_y4m_7_a/_b/_c are called by the sequencer wu_test_y4m_7(), which test_all()
 * does call, and the first (Python) version of this tool flagged them as unrun because it only looked inside wu_tests.c.
 * A test reached through another test still runs.
 *
 * This is the C rewrite of tools/test_census.py: the gates in `make check` were the last place on the build path where a
 * missing interpreter could stop the tree from being verified.
 *
 * usage: test_census [src-dir]      exit 1 on any unreachable test.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

#define MAXF 256
#define MAXN 4096
#define NW   ((MAXN + 63) / 64)
#define TC_MAXDEF 8 /* defining files remembered per name */

static int tc_has(const unsigned long long *bits, int id) { return (bits[id >> 6] >> (id & 63)) & 1ull; }
static void tc_set(unsigned long long *bits, int id) { bits[id >> 6] |= 1ull << (id & 63); }

static char fname[MAXF][256];
static int  nf;

static char names[MAXN][96];
static int  nn;
static int  defined_in[MAXN][TC_MAXDEF];   /* file indices that define the name; 255 = none */
static int  ndef[MAXN];
static unsigned long long calls[MAXF][NW];  /* calls[file] = bitmap of names called */

static int name_id(const char *s, int create)
{
    for (int i = 0; i < nn; ++i) if (!strcmp(names[i], s)) return i;
    if (!create || nn >= MAXN) return -1;
    snprintf(names[nn], sizeof names[nn], "%s", s);
    ndef[nn] = 0;
    return nn++;
}

/* A test name is wu_test_[A-Za-z0-9_]* set immediately after "void " (definition) or used as "name()" (call). */
static int is_ident(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

static void scan(const char *path, int fi)
{
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return; }
    char *txt = malloc((size_t)sz + 1);
    if (!txt) { fclose(f); return; }
    if (fread(txt, 1, (size_t)sz, f) != (size_t)sz) { free(txt); fclose(f); return; }
    txt[sz] = 0;
    fclose(f);

    const char *pre = "wu_test_";
    const size_t pl = strlen(pre);
    for (const char *p = strstr(txt, pre); p; p = strstr(p + 1, pre)) {
        /* the token runs from p while identifiers continue */
        char tok[96]; size_t k = 0;
        for (const char *q = p; is_ident((unsigned char)*q) && k + 1 < sizeof tok; ++q) tok[k++] = *q;
        tok[k] = 0;
        if (k <= pl) continue;
        const char *after = p + k;
        /* skip whitespace, require "()" or "(void)" to be a call site */
        const char *r = after;
        while (*r == ' ' || *r == '\t' || *r == '\n' || *r == '\r') ++r;
        if (*r != '(') continue;
        const char *r2 = r + 1;
        while (*r2 == ' ' || *r2 == '\t' || *r2 == '\n') ++r2;
        int call = 0;
        if (*r2 == ')') call = 1;
        else if (!strncmp(r2, "void", 4)) call = 1;
        if (!call) continue;

        /* definition if the text before the name (on this line) ends with "void" */
        const char *ls = p; while (ls > txt && ls[-1] != '\n') --ls;
        char head[128]; size_t hl = 0;
        for (const char *q = ls; q < p && hl + 1 < sizeof head; ++q) head[hl++] = *q;
        head[hl] = 0;
        char *hv = strstr(head, "void");
        const int is_def = hv && !strncmp(hv + 4, "", 0) && (hv + 4 == head + hl ||
                            head[hl - 1] == ' ' || head[hl - 1] == '\t');

        const int id = name_id(tok, 1);
        if (id < 0) continue;
        if (is_def) {
            if (ndef[id] < TC_MAXDEF) defined_in[id][ndef[id]++] = fi;
        } else {
            tc_set(calls[fi], id);
        }
    }
    free(txt);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "src";
    DIR *d = opendir(dir);
    if (!d) { fprintf(stderr, "test_census: cannot open %s\n", dir); return 2; }
    struct dirent *e;
    while ((e = readdir(d)) && nf < MAXF) {
        const char *n = e->d_name;
        if (strncmp(n, "wu_tests", 8)) continue;
        const size_t l = strlen(n);
        if (l < 2 || strcmp(n + l - 2, ".c")) continue;
        snprintf(fname[nf], sizeof fname[nf], "%s/%s", dir, n);
        ++nf;
    }
    closedir(d);

    for (int i = 0; i < nf; ++i) scan(fname[i], i);

    /* roots: every call made by wu_tests.c */
    int root_file = -1;
    for (int i = 0; i < nf; ++i) {
        const char *b = strrchr(fname[i], '/');
        if (b && !strcmp(b + 1, "wu_tests.c")) { root_file = i; break; }
    }
    unsigned long long reach[NW]; memset(reach, 0, sizeof reach);
    int frontier[MAXN], fn = 0;
    if (root_file >= 0) {
        for (int i = 0; i < nn; ++i)
            if (tc_has(calls[root_file], i)) frontier[fn++] = i;
    }
    while (fn) {
        const int id = frontier[--fn];
        if (tc_has(reach, id)) continue;
        tc_set(reach, id);
        for (int k = 0; k < ndef[id]; ++k) {
            const int fi = defined_in[id][k];
            for (int i = 0; i < nn; ++i)
                if (tc_has(calls[fi], i) && !tc_has(reach, i))
                    frontier[fn++] = i;
        }
    }

    int nd = 0, nr = 0, unrun = 0;
    for (int i = 0; i < nn; ++i) {
        if (!ndef[i]) continue;
        ++nd;
        if (tc_has(reach, i)) { ++nr; continue; }
        printf("  NOT RUN: %s (%s)\n", names[i], fname[defined_in[i][0]]);
        ++unrun;
    }
    printf("test_census: %d test functions defined, %d reachable from test_all()\n", nd, nr);
    if (unrun) { printf("test_census: FAIL\n"); return 1; }
    printf("test_census: PASS (every test on disk is reachable from test_all)\n");
    return 0;
}
