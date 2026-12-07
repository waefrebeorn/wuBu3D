/* opaque_check -- a type with a heap constructor must not expose its fields in a header.

   A C port of tools/opaque_check.py. The rule this project settled on by measurement: **handles are opaque, values are
   open.** A `X *x_new(...)` type is a handle -- callers hold a pointer and call functions. A `Frame` or a `V3` is a value
   -- callers index its fields in hot loops, and hiding them behind accessors costs indirection on every pixel. The
   measurement behind that rule is in docs/OPAQUE.md.

   This gate protects the side of it that can regress silently: it is easy to add a constructor to a struct that is still
   fully defined in its header, and nothing breaks -- the header just becomes a place where every caller can reach in.

   Two defects the Python version found by its own negative controls, and which this port keeps fixed:
     * the DEFINED pattern first matched only the anonymous `typedef struct { ... } Name;` form, so `Frame` -- declared
       with a tag -- was never in the exposed set and the negative control walked through;
     * constructors were first detected by the `_new` suffix, so a `Frame *frame_create_probe(...)` walked through too.
       Any function returning a pointer to the type counts.

   Exemptions live in the header next to the type as a wu-opaque-exempt comment and are printed on every run, so an
   exemption is a decision on the record rather than a rule that quietly stopped applying.

   Verified against the Python tool on the same tree: 12 heap-constructed types, all opaque; 60 value types open by
   design; one printed exemption in wu_scene.h.
*/
#define _POSIX_C_SOURCE 200809L

/* Type-name and header-path widths: struct fields, tables, and scratch agree. */
#define OC_NAME_W 80
#define OC_HDR_W 96
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <glob.h>

#define MAXST 512

typedef struct { char name[OC_NAME_W]; char hdr[OC_HDR_W]; int fields; } Def;
static Def defs[MAXST];
static int ndefs;

static char *slurp(const char *path)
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
    b[got] = 0;
    fclose(f);
    return b;
}

static char *strip_block_comments(const char *src)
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
        } else {
            out[o++] = src[i++];
        }
    }
    out[o] = 0;
    return out;
}

static int is_ident(int c) { return isalnum(c) || c == '_'; }

/* count ';'-separated non-empty segments, the same measure of "fields" the Python tool uses */
static int count_fields(const char *body)
{
    int n = 0;
    const char *p = body;
    while (*p) {
        const char *semi = strchr(p, ';');
        const size_t len = semi ? (size_t)(semi - p) : strlen(p);
        int has = 0;
        for (size_t i = 0; i < len; ++i) if (!isspace((unsigned char)p[i])) { has = 1; break; }
        if (has) ++n;
        if (!semi) break;
        p = semi + 1;
    }
    return n;
}

/* typedef struct <tag>? { body } Name ; */
static void find_defs(const char *clean, const char *hdr)
{
    const char *p = clean;
    while ((p = strstr(p, "typedef")) != NULL) {
        const char *q = p + (sizeof "typedef" - 1);
        while (isspace((unsigned char)*q)) ++q;
        if (strncmp(q, "struct", 6) != 0) { p += sizeof "typedef" - 1; continue; }
        q += 6;
        const char *brace = strchr(q, '{');
        const char *semi_before = strchr(q, ';');
        if (!brace || (semi_before && semi_before < brace)) { p += sizeof "typedef" - 1; continue; }
        /* the tag between "struct" and "{" must be a bare identifier or nothing */
        const char *t = q;
        while (t < brace && (is_ident((unsigned char)*t) || isspace((unsigned char)*t))) ++t;
        if (t != brace) { p += sizeof "typedef" - 1; continue; }
        const char *close = strchr(brace, '}');
        if (!close) { p += sizeof "typedef" - 1; continue; }
        const char *r = close + 1;
        while (isspace((unsigned char)*r)) ++r;
        const char *nb = r;
        while (is_ident((unsigned char)*r)) ++r;
        if (r == nb) { p += sizeof "typedef" - 1; continue; }
        while (isspace((unsigned char)*r)) ++r;
        if (*r != ';') { p += sizeof "typedef" - 1; continue; }
        if (ndefs < MAXST && (size_t)(r - nb) < sizeof defs[0].name) {
            char body[1];
            (void)body;
            char *tmp = malloc((size_t)(close - brace));
            if (tmp) {
                memcpy(tmp, brace + 1, (size_t)(close - brace - 1));
                tmp[close - brace - 1] = 0;
                defs[ndefs].fields = count_fields(tmp);
                free(tmp);
                snprintf(defs[ndefs].name, sizeof defs[0].name, "%.*s", (int)(r - nb), nb);
                snprintf(defs[ndefs].hdr, sizeof defs[0].hdr, "%s", hdr);
                ++ndefs;
            }
        }
        p = close;
    }
}

int main(void)
{
    glob_t g;
    if (glob("src/*.h", 0, NULL, &g) != 0) { fprintf(stderr, "opaque_check: no src/*.h\n"); return 2; }

    char constructs[MAXST][OC_NAME_W];
    int ncon = 0;
    char exempt_reason[MAXST][512];
    char exempt_hdr[MAXST][OC_HDR_W];
    int nexempt = 0;

    for (size_t i = 0; i < g.gl_pathc; ++i) {
        const char *base = strrchr(g.gl_pathv[i], '/');
        base = base ? base + 1 : g.gl_pathv[i];
        char *raw = slurp(g.gl_pathv[i]);
        if (!raw) continue;
        char *clean = strip_block_comments(raw);
        if (!clean) { free(raw); continue; }

        find_defs(clean, base);

        /* exemptions are read from the RAW text -- the comment carrying them has just been stripped */
        const char *p = raw;
        while ((p = strstr(p, "wu-opaque-exempt:")) != NULL) {
            const char *s = p + strlen("wu-opaque-exempt:");
            while (*s && isspace((unsigned char)*s)) ++s;
            const char *e = s;
            while (e[0] && !(e[0] == '*' && e[1] == '/')) ++e;
            if (nexempt < MAXST) {
                size_t l = (size_t)(e - s);
                while (l > 0 && isspace((unsigned char)s[l - 1])) --l;
                snprintf(exempt_reason[nexempt], sizeof exempt_reason[0], "%.*s", (int)l, s);
                snprintf(exempt_hdr[nexempt], sizeof exempt_hdr[0], "%s", base);
                ++nexempt;
            }
            p = e;
        }

        /* any function returning a pointer: <type> * <name> ( */
        p = clean;
        while ((p = strchr(p, '*')) != NULL) {
            const char *name_start = p + 1;
            while (isspace((unsigned char)*name_start)) ++name_start;
            const char *nb = name_start;
            while (is_ident((unsigned char)*name_start)) ++name_start;
            if (name_start == nb) { ++p; continue; }
            const char *after = name_start;
            while (isspace((unsigned char)*after)) ++after;
            if (*after != '(') { ++p; continue; }
            const char *te = p;
            while (te > clean && isspace((unsigned char)te[-1])) --te;
            const char *tb = te;
            while (tb > clean && is_ident((unsigned char)tb[-1])) --tb;
            if (te > tb) {
                char tn[OC_NAME_W];
                snprintf(tn, sizeof tn, "%.*s", (int)(te - tb), tb);
                int dup = 0;
                for (int k = 0; k < ncon; ++k) if (strcmp(constructs[k], tn) == 0) dup = 1;
                if (!dup && ncon < MAXST) snprintf(constructs[ncon++], sizeof constructs[0], "%s", tn);
            }
            p = after;
        }
        free(clean);
        free(raw);
    }

    for (int i = 0; i < nexempt; ++i)
        printf("  exempt (%s): %s\n", exempt_hdr[i], exempt_reason[i]);

    int bad = 0;
    for (int i = 0; i < ndefs; ++i) {
        int is_con = 0;
        for (int k = 0; k < ncon; ++k) if (strcmp(constructs[k], defs[i].name) == 0) is_con = 1;
        if (!is_con) continue;
        int ex = 0;
        for (int k = 0; k < nexempt; ++k)
            if (strstr(exempt_reason[k], defs[i].name) != NULL) ex = 1;
        if (ex) continue;
        printf("  %s: has a constructor and %d fields exposed in %s\n", defs[i].name, defs[i].fields, defs[i].hdr);
        ++bad;
    }
    if (bad) {
        printf("opaque_check: FAIL -- %d handle type(s) expose their fields\n", bad);
        printf("  Move the definition into the .c and add accessors, or drop the constructor and make it a value type.\n");
        return 1;
    }
    printf("opaque_check: PASS (%d heap-constructed types, all opaque; %d value types open by design)\n", ncon, ndefs);
    return 0;
}
