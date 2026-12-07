/* dupcheck -- find functions written twice in the tree.

   A C port of tools/dupcheck.py, and the last Python file in `make check`.

   Two passes, because they catch different things:

     1. EXACT -- the same function name defined in two places, or two names with identical bodies. The unambiguous case.
     2. JACCARD over token sets -- bodies that are not identical but share most of their identifiers. This is what caught
        `clamp01`/`cl01` and `rnd`/`frnd` at 1.00: two clamps and two linear congruential generators in four files, which
        no compiler and no test would ever complain about.

   A high Jaccard score is a question, not a verdict -- `mesh_init` and `mesh_free` score 0.86 for being one line each.
   Read the pair before changing anything, and gate any merge on behaviour.

   Two holes the Python version had, kept closed here:
     * it read only src/, so the ABI functions written twice (src/wuapi.c and wua/wua_engine.c) were certified clean by a
       checker that never opened the second file;
     * it saw only .c, so a duplicated `static inline` in a header was invisible.

   usage: dupcheck [--threshold 0.85] [--min-tokens 8] [--allow tools/dupcheck.allow]
   exit:  0 pass, 1 findings.

   The only intentional difference from the Python tool is the hash function: MD5 is replaced by FNV-1a, which is used
   solely for equality between bodies and is therefore as good a fingerprint here and forty lines shorter.
*/
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>

/* Name/allow-list widths (values unchanged): struct fields, reader buffers and
   the allow-list bound must agree. */
#define DC_NAME_W   96
#define DC_ALLOW_N  256
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <glob.h>

#define MAXFN    8192
#define MAXTOK   512

typedef struct {
    char name[DC_NAME_W];
    char file[DC_NAME_W];
    char *norm;                 /* normalised body, owned */
    unsigned long long hash;
    int tok[MAXTOK];            /* interned token ids, sorted, so intersection is a merge */
    int ntok;
} Fn;

static Fn funcs[MAXFN];
static int nfn;

/* ---- string interning, so identical identifiers share one allocation ---- */
#define MAXSTR 65536
static char *interned[MAXSTR];
static int nintern;

static int intern_id(const char *s)
{
    for (int i = 0; i < nintern; ++i)
        if (strcmp(interned[i], s) == 0) return i;
    if (nintern >= MAXSTR) return -1;
    interned[nintern] = strdup(s);
    return nintern++;
}

static char *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return NULL; }
    char *b = malloc((size_t)n + 1);
    if (!b) { fclose(f); return NULL; }
    size_t got = fread(b, 1, (size_t)n, f);
    fclose(f);
    b[got] = 0;
    if (len) *len = got;
    return b;
}

/* strip comments and collapse whitespace, the same normalisation the Python tool applies */
static char *normalise(const char *body)
{
    const size_t n = strlen(body);
    char *out = malloc(n + 2);
    size_t o = 0;
    for (size_t i = 0; i < n; ) {
        if (body[i] == '/' && i + 1 < n && body[i + 1] == '/') {
            while (i < n && body[i] != '\n') ++i;
        } else if (body[i] == '/' && i + 1 < n && body[i + 1] == '*') {
            i += 2;
            while (i + 1 < n && !(body[i] == '*' && body[i + 1] == '/')) ++i;
            i = (i + 1 < n) ? i + 2 : n;
            out[o++] = ' ';
        } else {
            out[o++] = body[i++];
        }
    }
    out[o] = 0;
    /* collapse runs of whitespace */
    size_t w = 0;
    int sp = 1;
    for (size_t i = 0; out[i]; ++i) {
        if (isspace((unsigned char)out[i])) {
            if (!sp) out[w++] = ' ';
            sp = 1;
        } else {
            out[w++] = out[i];
            sp = 0;
        }
    }
    while (w > 0 && out[w - 1] == ' ') --w;
    out[w] = 0;
    return out;
}

static unsigned long long fnv1a(const char *s)
{
    unsigned long long h = 1469598103934665603ULL;
    for (; *s; ++s) { h ^= (unsigned char)*s; h *= 1099511628211ULL; }
    return h;
}

static int is_ident(int c) { return isalnum(c) || c == '_'; }

/* `else if (...) {` matches the pattern the way `static int f(...) {` does -- the prefix is "else " and the name is
   "if". The Python regex has the same shape and gets away with it only because its prefix cannot be empty, so it never
   sees a bare `if (`; on `else if` it would, which is why this check exists rather than being inherited. */
static int is_keyword(const char *w)
{
    static const char *kw[] = { "if", "for", "while", "switch", "else", "do", "return", "sizeof", "typedef" };
    for (size_t i = 0; i < sizeof kw / sizeof kw[0]; ++i)
        if (strcmp(w, kw[i]) == 0) return 1;
    return 0;
}

static int cmp_int(const void *a, const void *b)
{
    const int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static void collect_tokens(Fn *f)
{
    f->ntok = 0;
    const char *p = f->norm;
    char buf[64];
    while (*p && f->ntok < MAXTOK) {
        if (is_ident((unsigned char)*p)) {
            size_t l = 0;
            while (is_ident((unsigned char)*p) && l < sizeof buf - 1) buf[l++] = *p++;
            buf[l] = 0;
            const int id = intern_id(buf);
            if (id < 0) continue;
            int dup = 0;
            for (int k = 0; k < f->ntok; ++k) if (f->tok[k] == id) { dup = 1; break; }
            if (!dup) f->tok[f->ntok++] = id;
        } else {
            ++p;
        }
    }
    qsort(f->tok, (size_t)f->ntok, sizeof f->tok[0], cmp_int);
}

/* the Python pattern: \n([A-Za-z_][\w \*]*?)\b(\w+)\(([^;{}]*)\)\s*\{ */
static void split_functions(const char *text, const char *file)
{
    const char *p = text;
    while (*p) {
        const char *nl = strchr(p, '\n');
        if (!nl) break;
        const char *s = nl + 1;
        /* the declaration prefix: identifier characters, spaces and asterisks */
        const char *q = s;
        const char *last_word = NULL, *last_word_end = NULL;
        while (*q && (is_ident((unsigned char)*q) || *q == ' ' || *q == '*' || *q == '\t')) {
            if (is_ident((unsigned char)*q)) {
                const char *b = q;
                while (is_ident((unsigned char)*q)) ++q;
                last_word = b;
                last_word_end = q;
            } else {
                ++q;
            }
        }
        char nm[DC_NAME_W] = "";
        if (last_word && last_word_end) snprintf(nm, sizeof nm, "%.*s", (int)(last_word_end - last_word), last_word);
        if (*q == '(' && last_word && last_word != s && !is_keyword(nm)) {
            /* parameters run to ')' with no ';' or braces; then optional whitespace, then '{' */
            const char *r = q + 1;
            int ok = 1;
            while (*r && *r != ')' && *r != ';' && *r != '{' && *r != '}') ++r;
            if (*r != ')') ok = 0;
            if (ok) {
                ++r;
                while (*r && isspace((unsigned char)*r)) ++r;
                if (*r != '{') ok = 0;
            }
            if (ok) {
                /* body by brace matching from r */
                const char *e = r;
                int depth = 0;
                for (; *e; ++e) {
                    if (*e == '{') ++depth;
                    else if (*e == '}') { if (--depth == 0) { ++e; break; } }
                }
                if (getenv("DUP_DBG")) fprintf(stderr, "found %s in %s (%ld bytes)\n", nm, file, (long)(e - r));
                if (nfn < MAXFN) {
                    char *body = malloc((size_t)(e - r) + 1);
                    if (body) {
                        memcpy(body, r, (size_t)(e - r));
                        body[e - r] = 0;
                        Fn *f = &funcs[nfn];
                        snprintf(f->name, sizeof f->name, "%.*s", (int)(last_word_end - last_word), last_word);
                        snprintf(f->file, sizeof f->file, "%s", file);
                        f->norm = normalise(body);
                        free(body);
                        f->hash = fnv1a(f->norm);
                        collect_tokens(f);
                        ++nfn;
                    }
                }
                p = e;                      /* past the body; the next newline search starts after it */
                continue;
            }
        }
        p = nl + 1;                         /* THE FIRST VERSION SET p = nl AND SPUN FOREVER on the same newline */
    }
}

/* ---- allow list: "a b" pairs, # comments ---- */
static char allow_a[DC_ALLOW_N][DC_NAME_W], allow_b[DC_ALLOW_N][DC_NAME_W];
static int nallow;

static void read_allow(const char *path)
{
    size_t len = 0;
    char *t = slurp(path, &len);
    if (!t) return;
    char *save = NULL;
    for (char *line = strtok_r(t, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        char *hash = strchr(line, '#');
        if (hash) *hash = 0;
        char x[DC_NAME_W], y[DC_NAME_W];
        if (sscanf(line, "%95s %95s", x, y) == 2 && nallow < DC_ALLOW_N) {
            snprintf(allow_a[nallow], sizeof allow_a[0], "%s", x);
            snprintf(allow_b[nallow], sizeof allow_b[0], "%s", y);
            ++nallow;
        }
    }
    free(t);
}

static int is_allowed(const char *a, const char *b)
{
    for (int i = 0; i < nallow; ++i)
        if ((strcmp(allow_a[i], a) == 0 && strcmp(allow_b[i], b) == 0) ||
            (strcmp(allow_a[i], b) == 0 && strcmp(allow_b[i], a) == 0)) return 1;
    return 0;
}

/* THE FIRST VERSION COMPARED TOKENS BY STRING, INSIDE THE PAIR LOOP: 8192 functions squared times thirty strings each
   is a billion strcmps, and the gate that the Python runs in 8 seconds did not finish in seven minutes. Both sets are
   sorted id arrays now, so an intersection is one linear merge. */
static double jaccard(const Fn *a, const Fn *b)
{
    int i = 0, k = 0, inter = 0;
    while (i < a->ntok && k < b->ntok) {
        if (a->tok[i] == b->tok[k]) { ++inter; ++i; ++k; }
        else if (a->tok[i] < b->tok[k]) ++i;
        else ++k;
    }
    const int uni = a->ntok + b->ntok - inter;
    return uni > 0 ? (double)inter / (double)uni : 0.0;
}

int main(int argc, char **argv)
{
    double threshold = 0.85;
    int min_tokens = 8;
    const char *allow_path = "tools/dupcheck.allow";
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--threshold") == 0 && i + 1 < argc) threshold = atof(argv[++i]);
        else if (strcmp(argv[i], "--min-tokens") == 0 && i + 1 < argc) min_tokens = atoi(argv[++i]);
        else if (strcmp(argv[i], "--allow") == 0 && i + 1 < argc) allow_path = argv[++i];
    }

    read_allow(allow_path);

    static const char *pats[] = { "src/*.c", "src/*.h", "wua/*.c", "wua/*.h" };
    int nunits = 0;
    for (size_t p = 0; p < sizeof pats / sizeof pats[0]; ++p) {
        glob_t g;
        if (glob(pats[p], 0, NULL, &g) != 0) continue;
        for (size_t i = 0; i < g.gl_pathc; ++i) {
            const char *base = strrchr(g.gl_pathv[i], '/');
            base = base ? base + 1 : g.gl_pathv[i];
            size_t len = 0;
            char *text = slurp(g.gl_pathv[i], &len);
            if (!text) continue;
            split_functions(text, base);
            free(text);
            ++nunits;
        }
        globfree(&g);
    }

    int names = 0;                       /* distinct names, counted by first sighting */
    for (int i = 0; i < nfn; ++i) {
        int first = 1;
        for (int k = 0; k < i; ++k) if (strcmp(funcs[k].name, funcs[i].name) == 0) { first = 0; break; }
        if (first) ++names;
    }
    printf("dupcheck: %d functions in %d files (.c and .h)\n", names, nunits);

    int bad = 0;
    /* same name defined more than once */
    for (int i = 0; i < nfn; ++i) {
        int first = 1;
        for (int k = 0; k < i; ++k) if (strcmp(funcs[k].name, funcs[i].name) == 0) { first = 0; break; }
        if (!first) continue;
        int count = 0, identical = 1;
        for (int k = 0; k < nfn; ++k) {
            if (strcmp(funcs[k].name, funcs[i].name) != 0) continue;
            if (count > 0 && funcs[k].hash != funcs[i].hash) identical = 0;
            ++count;
        }
        if (count < 2) continue;
        if (strcmp(funcs[i].name, "main") == 0) {
            printf("  entry points: main defined in more than one unit (separate binaries, not compared)\n");
            continue;
        }
        printf("  %s: %s ->", identical ? "IDENTICAL BODY" : "SAME NAME", funcs[i].name);
        for (int k = 0; k < nfn; ++k)
            if (strcmp(funcs[k].name, funcs[i].name) == 0)
                printf(" (%s, %zu)", funcs[k].file, strlen(funcs[k].norm));
        printf("\n");
        ++bad;
    }

    /* identical bodies under different names */
    int anysame = 0;
    for (int i = 0; i < nfn; ++i) {
        for (int j = i + 1; j < nfn; ++j) {
            if (funcs[i].hash != funcs[j].hash) continue;
            if (strcmp(funcs[i].name, funcs[j].name) == 0) continue;
            printf("  IDENTICAL BODY, different names: %s (%s, %zu) ~ %s (%s, %zu)\n",
                   funcs[i].name, funcs[i].file, strlen(funcs[i].norm),
                   funcs[j].name, funcs[j].file, strlen(funcs[j].norm));
            anysame = 1;
            ++bad;
        }
    }
    if (!anysame) printf("  identical bodies under different names: none\n");

    /* near duplicates */
    int npairs = 0, ndoc = 0;
    for (int i = 0; i < nfn; ++i) {
        for (int j = i + 1; j < nfn; ++j) {
            if (strcmp(funcs[i].name, funcs[j].name) == 0) continue;      /* already reported above */
            if (funcs[i].ntok < min_tokens || funcs[j].ntok < min_tokens) continue;
            const double jac = jaccard(&funcs[i], &funcs[j]);
            if (jac < threshold) continue;
            if (is_allowed(funcs[i].name, funcs[j].name)) { ++ndoc; continue; }
            printf("    %.2f  %s (%s, %d tok)  ~  %s (%s, %d tok)\n", jac,
                   funcs[i].name, funcs[i].file, funcs[i].ntok,
                   funcs[j].name, funcs[j].file, funcs[j].ntok);
            ++npairs;
        }
    }
    if (ndoc) printf("  documented API variants: %d (see dupcheck.allow)\n", ndoc);
    if (npairs) { printf("  near-duplicates at Jaccard >= %g: %d\n", threshold, npairs); bad += npairs; }
    else printf("  near-duplicates at Jaccard >= %g: none\n", threshold);

    printf("dupcheck: %s (%d finding(s))\n", bad ? "FAIL" : "PASS", bad);
    return bad ? 1 : 0;
}
