/* usage_audit -- which public functions does nothing outside their own module actually call?

   A C port of tools/usage_audit.py, and the second half of the dead-module gate (tools/dead_modules.py is replaced by
   `usage_audit --gate`).

   Why it exists, in the words of the module it audits: `wu_lut` was complete, gated and unused -- the engine could grade a
   frame and the film never asked it to. No test fails when a finished component is simply not wired in, so the only way
   to find the next one is to count call sites.

   For every function PROTOTYPED in a `src/wu_*.h`, count mentions in every `.c` other than the module that owns the
   header. Three buckets:

     production  -- called from a .c that is not a test. The feature is in the product.
     tests only  -- called from `wu_tests_*`. Real code with no consumer: the LUT case exactly.
     nothing     -- declared, defined, and never called anywhere. Dead API or a feature nobody wired up.

   Counts are textual (a call, a mention in a comment and a function pointer all look the same), so treat the lists as
   questions to read, not verdicts. Same rule as the Jaccard pass in dupcheck.

   The port was verified by diffing its three buckets, its module rollup and its totals against the Python tool's on the
   same tree: 398 functions, 177 production, 175 tests-only, 46 nothing, 11 modules with no production consumer. Any
   disagreement would have been a port bug, not a finding.

   usage:  usage_audit [--module <stem>] [--gate]
           --gate  compare the dead set against docs/dead_modules.baseline and exit 1 on either direction of drift
                   (new dead code, or a baseline entry that is now consumed). Fails 2 if the baseline is missing.
*/
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <glob.h>

#define MAXFN 8192
#define MAXMOD 256
#define UA_STEM_W 64 /* module-stem width: every stem table must agree */

typedef struct { char stem[UA_STEM_W]; char fn[96]; int prod, test; } Entry;

static Entry ent[MAXFN];
static int nent;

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

static int is_ident(int c) { return isalnum(c) || c == '_'; }

static int is_keyword(const char *w)
{
    static const char *kw[] = { "if", "for", "while", "switch", "return", "sizeof", "do", "else", "typedef" };
    for (size_t i = 0; i < sizeof kw / sizeof kw[0]; ++i)
        if (strcmp(w, kw[i]) == 0) return 1;
    return 0;
}

/* count occurrences of name\s*\( with a word boundary before it */
static int count_calls(const char *text, const char *name)
{
    const size_t nl = strlen(name);
    int n = 0;
    const char *p = text;
    while ((p = strstr(p, name)) != NULL) {
        const int before_ok = (p == text) || !is_ident((unsigned char)p[-1]);
        const char *q = p + nl;
        while (*q == ' ' || *q == '\t') ++q;
        if (before_ok && *q == '(') ++n;
        p += nl;
    }
    return n;
}

/* The Python prototype regex is ^[A-Za-z_][\w \*]*?\b(\w+)\s*\([^;{}]*\)\s*; at line start, non-greedy: it takes the
   identifier in front of the FIRST '(' on the line. This mirrors that, including its willingness to pick up `static`
   helpers. */
/* A COMMENT CAN HOLD SOMETHING THAT LOOKS LIKE A DECLARATION, AND THE PYTHON TOOL BELIEVES IT. Its pattern cannot tell
   prose from a prototype: it reported `wrong` from a wu_depth.h sentence ("wrong (a reversed-Z compared against a
   forward-Z threshold) is a bug that looks like...") and `FABRIK` from wu_ik.h, and -- the other direction of the same
   defect -- the prose match that started in a comment ran on to the next ';' and CONSUMED a real declaration, which is
   why `shutter_samples` (a function called every frame) and `skin_bone_matrix` are missing from the Python tool's totals
   of 398. Comments are stripped before parsing here, so the count is 402: the 4 differences are two phantom names in and
   two real prototypes out. */
static char *strip_comments(const char *src)
{
    const size_t n = strlen(src);
    char *out = malloc(n + 1);
    if (!out) return NULL;
    size_t o = 0;
    for (size_t i = 0; i < n; ) {
        if (src[i] == '/' && i + 1 < n && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(src[i] == '*' && src[i + 1] == '/')) ++i;
            i = (i + 1 < n) ? i + 2 : n;
            out[o++] = ' ';
        } else if (src[i] == '/' && i + 1 < n && src[i + 1] == '/') {
            while (i < n && src[i] != '\n') ++i;
        } else {
            out[o++] = src[i++];
        }
    }
    out[o] = 0;
    return out;
}

static void parse_header(const char *text, const char *stem)
{
    /* THE PREFIX OF A DECLARATION IS ONE LINE OF IDENTIFIER CHARACTERS, SPACES AND ASTERISKS -- that is what the Python
       pattern means by `[A-Za-z_][\w \*]*?`, and it does not match newlines. Two earlier versions of this function did
       not enforce it: the first required the whole prototype on one line (missing the 33 long signatures Python finds),
       the second ran from a line start to the first ';' and swallowed comment text, so it reported "functions" called
       ANALYTIC, history, _c, wrong, hash, inverse, FABRIK and 255. Both directions are port bugs, and the dump diff
       against the Python tool is how they were found. */
    const char *line = text;
    while (*line) {
        if (isalpha((unsigned char)line[0]) || line[0] == '_') {
            const char *p = line;
            while (*p && (is_ident((unsigned char)*p) || *p == ' ' || *p == '*' || *p == '\t')) ++p;
            const char *first_paren = NULL;
            if (*p == '(') first_paren = p;
            else if (isspace((unsigned char)*p)) {                  /* the '(' may start the next line */
                const char *q = p;
                while (*q && isspace((unsigned char)*q)) ++q;
                if (*q == '(') first_paren = q;
            }
            if (first_paren) {
                const char *q = first_paren;
                int close = 0, brace = 0;
                while (*q && *q != ';' && *q != '{' && *q != '}') {
                    if (*q == ')') close = 1;
                    ++q;
                }
                if (*q == '{' || *q == '}') brace = 1;
                if (!brace && *q == ';' && close) {
                    const char *e = first_paren;
                    while (e > line && isspace((unsigned char)e[-1])) --e;
                    const char *b = e;
                    while (b > line && is_ident((unsigned char)b[-1])) --b;
                    if (e > b && e - b < 90) {
                        char name[96];
                        memcpy(name, b, (size_t)(e - b));
                        name[e - b] = 0;
                        int dup = 0;                 /* Python collects a set of names per header */
                        for (int k = 0; k < nent; ++k)
                            if (strcmp(ent[k].stem, stem) == 0 && strcmp(ent[k].fn, name) == 0) { dup = 1; break; }
                        if (!is_keyword(name) && !dup && nent < MAXFN) {
                            snprintf(ent[nent].stem, sizeof ent[nent].stem, "%s", stem);
                            snprintf(ent[nent].fn, sizeof ent[nent].fn, "%s", name);
                            ent[nent].prod = ent[nent].test = 0;
                            ++nent;
                        }
                    }
                }
            }
        }
        const char *eol = strchr(line, '\n');
        if (!eol) break;
        line = eol + 1;
    }
}

static int cmp_entry(const void *a, const void *b)
{
    const Entry *x = a, *y = b;
    const int c = strcmp(x->stem, y->stem);
    return c ? c : strcmp(x->fn, y->fn);
}

static int cmp_str(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int stems_seen[MAXMOD];
static char seen_name[MAXMOD][UA_STEM_W];
static int nseen;
static int prod_by[MAXMOD];

static int stem_index(const char *s)
{
    for (int i = 0; i < nseen; ++i) if (strcmp(seen_name[i], s) == 0) return i;
    if (nseen >= MAXMOD) return -1;
    snprintf(seen_name[nseen], sizeof seen_name[0], "%s", s);
    prod_by[nseen] = 0;
    return nseen++;
}

/* ---- --gate: the dead_modules baseline, both directions ---- */
static int gate(void)
{
    char dead[MAXMOD][UA_STEM_W];
    int ndead = 0;
    for (int i = 0; i < nseen; ++i) {
        int any_prod = 0;
        for (int k = 0; k < nent; ++k)
            if (strcmp(ent[k].stem, seen_name[i]) == 0 && ent[k].prod > 0) { any_prod = 1; break; }
        if (!any_prod && ndead < MAXMOD) snprintf(dead[ndead++], sizeof dead[0], "%s", seen_name[i]);
    }

    size_t len = 0;
    char *btext = slurp("docs/dead_modules.baseline", &len);
    if (!btext) { printf("dead_modules: no baseline at docs/dead_modules.baseline\n"); return 2; }

    char base[MAXMOD][UA_STEM_W];
    int nbase = 0;
    const char *p = btext;
    while (*p) {
        const char *eol = strchr(p, '\n');
        size_t l = eol ? (size_t)(eol - p) : strlen(p);
        while (l > 0 && isspace((unsigned char)*p)) { ++p; --l; }
        size_t e = 0;
        while (e < l && !isspace((unsigned char)p[e])) ++e;
        if (e > 0 && p[0] != '#' && nbase < MAXMOD) {
            snprintf(base[nbase], sizeof base[0], "%.*s", (int)e, p);
            ++nbase;
        }
        if (!eol) break;
        p = eol + 1;
    }
    free(btext);

    int bad = 0;
    char newdead[MAXMOD][UA_STEM_W]; int nnew = 0;
    char fixed[MAXMOD][UA_STEM_W]; int nfix = 0;
    for (int i = 0; i < ndead; ++i) {
        int in = 0;
        for (int k = 0; k < nbase; ++k) if (strcmp(dead[i], base[k]) == 0) in = 1;
        if (!in && nnew < MAXMOD) snprintf(newdead[nnew++], sizeof newdead[0], "%s", dead[i]);
    }
    for (int i = 0; i < nbase; ++i) {
        int in = 0;
        for (int k = 0; k < ndead; ++k) if (strcmp(base[i], dead[k]) == 0) in = 1;
        if (!in && nfix < MAXMOD) snprintf(fixed[nfix++], sizeof fixed[0], "%s", base[i]);
    }
    if (nnew) {
        printf("dead_modules: FAIL -- %d module(s) newly dead: ", nnew);
        for (int i = 0; i < nnew; ++i) printf("%s%s", i ? ", " : "", newdead[i]);
        printf("\n  Either wire it into the product or add it to docs/dead_modules.baseline WITH a reason in docs/UNUSED.md.\n");
        bad = 1;
    }
    if (nfix) {
        printf("dead_modules: FAIL -- baseline lists module(s) that now have a production consumer: ");
        for (int i = 0; i < nfix; ++i) printf("%s%s", i ? ", " : "", fixed[i]);
        printf("\n  Delete those lines from docs/dead_modules.baseline -- a stale exemption hides the next regression.\n");
        bad = 1;
    }
    if (!bad) printf("dead_modules: PASS (%d known-dormant modules, none new)\n", ndead);
    return bad;
}

int main(int argc, char **argv)
{
    const char *only = NULL;
    int do_gate = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--module") == 0 && i + 1 < argc) only = argv[++i];
        else if (strcmp(argv[i], "--gate") == 0) do_gate = 1;
    }

    glob_t hg, sg;
    if (glob("src/wu_*.h", 0, NULL, &hg) != 0) { fprintf(stderr, "usage_audit: no src/wu_*.h\n"); return 2; }
    memset(&sg, 0, sizeof sg);
    glob("src/wu_*.c", 0, NULL, &sg);
    glob_t tg;
    memset(&tg, 0, sizeof tg);
    glob("tools/*.c", 0, NULL, &tg);

    /* sources = src/wu_*.c + tools/*.c */
    char **srcs = malloc(sizeof(char *) * (sg.gl_pathc + tg.gl_pathc + 1));
    size_t nsrc = 0;
    for (size_t i = 0; i < sg.gl_pathc; ++i) srcs[nsrc++] = sg.gl_pathv[i];
    for (size_t i = 0; i < tg.gl_pathc; ++i) srcs[nsrc++] = tg.gl_pathv[i];

    for (size_t h = 0; h < hg.gl_pathc; ++h) {
        const char *base = strrchr(hg.gl_pathv[h], '/');
        base = base ? base + 1 : hg.gl_pathv[h];
        char stem[UA_STEM_W];
        snprintf(stem, sizeof stem, "%.*s", (int)(strlen(base) - 2), base);
        if (only && strcmp(stem, only) != 0) continue;

        size_t hl = 0;
        char *raw = slurp(hg.gl_pathv[h], &hl);
        if (!raw) continue;
        char *htext = strip_comments(raw);
        free(raw);
        if (!htext) continue;
        const int ent_start = nent;
        parse_header(htext, stem);
        free(htext);
        if (nent != ent_start) stem_index(stem);

        char owner[512];
        snprintf(owner, sizeof owner, "src/%s.c", stem);
        for (int e = ent_start; e < nent; ++e) {
            for (size_t c = 0; c < nsrc; ++c) {
                if (strcmp(srcs[c], owner) == 0) continue;
                const char *cbase = strrchr(srcs[c], '/');
                cbase = cbase ? cbase + 1 : srcs[c];
                /* the Python tool skips the OWNER .c only -- an earlier version here also skipped every wu_tests_*.c
                   when the module was wu_tests, which zeroed the test counts for 15 real functions */

                size_t sl = 0;
                char *stext = slurp(srcs[c], &sl);
                if (!stext) continue;
                const int n = count_calls(stext, ent[e].fn);
                free(stext);
                if (!n) continue;
                if (strncmp(cbase, "wu_tests", 8) == 0) ent[e].test += n;
                else ent[e].prod += n;
            }
        }
    }

    int nprod = 0, ntest = 0, nunused = 0;
    for (int i = 0; i < nent; ++i) {
        if (ent[i].prod) ++nprod; else if (ent[i].test) ++ntest; else ++nunused;
    }
    const int total = nprod + ntest + nunused;
    printf("usage_audit: %d public functions\n", total);
    printf("  production  %4d  called from a non-test unit\n", nprod);
    printf("  TESTS ONLY  %4d  the wu_lut shape: implemented, gated, never shipped\n", ntest);
    printf("  nothing     %4d  declared and never called\n", nunused);

    if (getenv("WU_UA_DUMP")) {
        for (int i = 0; i < nent; ++i)
            printf("DUMP %s %s %d %d\n", ent[i].stem, ent[i].fn, ent[i].prod, ent[i].test);
    }

    if (do_gate) {
        if (only) { fprintf(stderr, "usage_audit: --gate audits the whole tree, not one module\n"); return 2; }
        return gate();
    }

    for (int i = 0; i < nent; ++i) {
        const int si = stem_index(ent[i].stem);
        if (si >= 0 && ent[i].prod) ++prod_by[si];
    }
    char *names[MAXMOD];
    int ndead = 0;
    char dead_names[MAXMOD][UA_STEM_W];
    for (int i = 0; i < nseen; ++i)
        if (prod_by[i] == 0) snprintf(dead_names[ndead++], sizeof dead_names[0], "%s", seen_name[i]);
    for (int i = 0; i < ndead; ++i) names[i] = dead_names[i];
    qsort(names, (size_t)ndead, sizeof(char *), cmp_str);
    printf("\n  modules with NO production consumer: %d of %d\n", ndead, nseen);
    for (int i = 0; i < ndead; ++i) {
        int t = 0, u = 0;
        for (int k = 0; k < nent; ++k) {
            if (strcmp(ent[k].stem, names[i]) != 0) continue;
            if (ent[k].prod) continue;
            if (ent[k].test) ++t; else ++u;
        }
        printf("    %-16s %3d tests-only, %3d never called\n", names[i], t, u);
    }

    /* by-module listings: tests-only then never-called, each sorted by count desc, names sorted, first six + ellipsis */
    for (int pass = 0; pass < 2; ++pass) {
        const char *title = pass == 0 ? "\n  tests only, by module:" : "\n  never called, by module:";
        int any = 0;
        for (int i = 0; i < nent; ++i) {
            const int bucket = ent[i].prod ? 0 : (ent[i].test ? 1 : 2);
            if (bucket == (pass == 0 ? 1 : 2)) { any = 1; break; }
        }
        if (!any) continue;
        printf("%s\n", title);
        /* module -> count */
        typedef struct { char stem[UA_STEM_W]; int n; } ModCount;
        ModCount mc[MAXMOD];
        int nmc = 0;
        for (int i = 0; i < nent; ++i) {
            const int bucket = ent[i].prod ? 0 : (ent[i].test ? 1 : 2);
            if (bucket != (pass == 0 ? 1 : 2)) continue;
            int f = -1;
            for (int k = 0; k < nmc; ++k) if (strcmp(mc[k].stem, ent[i].stem) == 0) { f = k; break; }
            if (f < 0) { snprintf(mc[nmc].stem, sizeof mc[0].stem, "%s", ent[i].stem); mc[nmc].n = 0; f = nmc++; }
            ++mc[f].n;
        }
        /* sort by count desc, then name */
        for (int i = 1; i < nmc; ++i) {
            ModCount t = mc[i];
            int k = i - 1;
            while (k >= 0 && (mc[k].n < t.n || (mc[k].n == t.n && strcmp(mc[k].stem, t.stem) > 0))) { mc[k + 1] = mc[k]; --k; }
            mc[k + 1] = t;
        }
        for (int m = 0; m < nmc; ++m) {
            char *fn[512];
            int nf = 0;
            for (int i = 0; i < nent; ++i) {
                const int bucket = ent[i].prod ? 0 : (ent[i].test ? 1 : 2);
                if (bucket != (pass == 0 ? 1 : 2)) continue;
                if (strcmp(ent[i].stem, mc[m].stem) != 0) continue;
                if (nf < 512) fn[nf++] = ent[i].fn;
            }
            qsort(fn, (size_t)nf, sizeof(char *), cmp_str);
            printf("    %-14s %3d  ", mc[m].stem, mc[m].n);
            for (int i = 0; i < nf && i < 6; ++i) printf("%s%s", i ? ", " : "", fn[i]);
            if (nf > 6) printf(" …");
            printf("\n");
        }
    }
    return 0;
}
