/* dupscan -- functions written twice in src/, in C.
 *
 * The exact pass only: the same function name defined in two places, or two names with byte-identical bodies after comments
 * and whitespace are stripped. That is the unambiguous half of tools/dupcheck.py (whose Jaccard pass reports questions, not
 * verdicts); this binary exists so `make check` does not need an interpreter to catch the unambiguous case.
 *
 * usage: dupscan [src-dir]        exit 1 if any exact duplicate exists
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

#define MAXF 512
#define MAXFN 8192
#define DS_NAME_W 96 /* identifier width: record field and scanner scratch */

typedef struct { char file[64]; char name[DS_NAME_W]; unsigned long long hash; int line; size_t tok; } Fn;
static Fn *fns; static int nfns, cap;

static void add(const char *file, const char *name, unsigned long long h, int line, size_t tok)
{
    if (nfns == cap) { cap = cap ? cap * 2 : 1024; fns = realloc(fns, (size_t)cap * sizeof *fns); }
    snprintf(fns[nfns].file, sizeof fns[nfns].file, "%s", file);
    snprintf(fns[nfns].name, sizeof fns[nfns].name, "%s", name);
    fns[nfns].hash = h; fns[nfns].line = line; fns[nfns].tok = tok;
    ++nfns;
}

static int ident(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

/* Strip comments and whitespace; fold the body to a hash and a token count. */
static void fold(const char *b, const char *e, unsigned long long *h, size_t *tok)
{
    unsigned long long x = 1469598103934665603ull;
    size_t n = 0;
    int instr = 0, inchar = 0, lastspace = 1;
    for (const char *p = b; p < e; ++p) {
        const char c = *p;
        if (!instr && !inchar && c == '/' && p + 1 < e && p[1] == '/') { while (p < e && *p != '\n') ++p; continue; }
        if (!instr && !inchar && c == '/' && p + 1 < e && p[1] == '*') { p += 2; while (p + 1 < e && !(*p == '*' && p[1] == '/')) ++p; ++p; continue; }
        if (!instr && c == '"' && !inchar) { instr = 1; }
        else if (instr && c == '"' && p[-1] != '\\') { instr = 0; }
        else if (!instr && c == '\'' && !inchar) { inchar = 1; }
        else if (inchar && c == '\'' && p[-1] != '\\') { inchar = 0; }
        if (!instr && !inchar) {
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { if (!lastspace) { x ^= ' '; x *= 1099511628211ull; ++n; lastspace = 1; } continue; }
            lastspace = 0;
        }
        x ^= (unsigned char)c; x *= 1099511628211ull; ++n;
    }
    *h = x; *tok = n;
}

static void scan_file(const char *path, const char *label)
{
    FILE *f = fopen(path, "rb"); if (!f) return;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return; }
    char *t = malloc((size_t)sz + 1);
    if (!t) { fclose(f); return; }
    if (fread(t, 1, (size_t)sz, f) != (size_t)sz) { free(t); fclose(f); return; }
    t[sz] = 0; fclose(f);

    for (long i = 1; i + 2 < sz; ++i) {
        if (t[i] != '{') continue;
        /* look back over the signature: name( ... ) ws { */
        long j = i - 1;
        while (j > 0 && (t[j] == ' ' || t[j] == '\t' || t[j] == '\n' || t[j] == '\r')) --j;
        if (j < 0 || t[j] != ')') continue;
        int depth = 0; long k = j;
        for (; k > 0; --k) { if (t[k] == ')') ++depth; else if (t[k] == '(') { if (--depth == 0) break; } }
        if (k <= 0) continue;
        long ne = k - 1;
        while (ne > 0 && (t[ne] == ' ' || t[ne] == '\t')) --ne;
        if (!ident((unsigned char)t[ne])) continue;
        long ns = ne;
        while (ns > 0 && ident((unsigned char)t[ns - 1])) --ns;
        const long nl = ne - ns + 1;
        if (nl <= 0 || nl > 90) continue;
        /* the token before the name must look like a type or pointer, not a call or keyword */
        long prev = ns - 1;
        while (prev > 0 && (t[prev] == ' ' || t[prev] == '\t')) --prev;
        if (prev <= 0) continue;
        if (!(ident((unsigned char)t[prev]) || t[prev] == '*' || t[prev] == ']')) continue;
        /* exclude control flow: if/while/for/switch/do */
        char nm[DS_NAME_W]; memcpy(nm, t + ns, (size_t)nl); nm[nl] = 0;
        if (!strcmp(nm, "if") || !strcmp(nm, "while") || !strcmp(nm, "for") || !strcmp(nm, "switch") || !strcmp(nm, "sizeof")) continue;

        /* body: to the matching close brace */
        int bd = 0; long e = i;
        int instr = 0, inchar = 0;
        for (; e < sz; ++e) {
            const char c = t[e];
            if (!instr && c == '"' && !inchar) instr = 1; else if (instr && c == '"' && t[e - 1] != '\\') instr = 0;
            else if (!instr && c == '\'' && !inchar) inchar = 1; else if (inchar && c == '\'' && t[e - 1] != '\\') inchar = 0;
            if (instr || inchar) continue;
            if (c == '{') ++bd; else if (c == '}') { if (--bd == 0) break; }
        }
        int line = 1; for (long q = 0; q < i; ++q) if (t[q] == '\n') ++line;
        unsigned long long h; size_t tok;
        fold(t + i, t + e + 1, &h, &tok);
        add(label, nm, h, line, tok);
        i = e;
    }
    free(t);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "src";
    DIR *d = opendir(dir);
    if (!d) { fprintf(stderr, "dupscan: cannot open %s\n", dir); return 2; }
    struct dirent *de;
    for (;;) {
        de = readdir(d); if (!de) break;
        const size_t l = strlen(de->d_name);
        if (l < 3 || strcmp(de->d_name + l - 2, ".c")) continue;
        char p[512]; snprintf(p, sizeof p, "%s/%s", dir, de->d_name);
        scan_file(p, de->d_name);
    }
    closedir(d);

    int bad = 0;
    /* same name twice */
    for (int i = 0; i < nfns; ++i) {
        for (int j = i + 1; j < nfns; ++j) {
            if (!strcmp(fns[i].name, fns[j].name) && strcmp(fns[i].file, fns[j].file)) {
                printf("  DUPLICATE NAME: %s in %s:%d and %s:%d\n", fns[i].name, fns[i].file, fns[i].line, fns[j].file, fns[j].line);
                ++bad;
            }
        }
    }
    /* identical bodies, different names */
    for (int i = 0; i < nfns; ++i) {
        if (fns[i].tok < 24) continue;                       /* a one-liner twice is not a finding */
        for (int j = i + 1; j < nfns; ++j) {
            if (fns[j].hash != fns[i].hash) continue;
            if (!strcmp(fns[i].name, fns[j].name) && !strcmp(fns[i].file, fns[j].file)) continue;
            printf("  IDENTICAL BODY: %s (%s:%d) == %s (%s:%d)\n", fns[i].name, fns[i].file, fns[i].line, fns[j].name, fns[j].file, fns[j].line);
            ++bad;
        }
    }
    printf("dupscan: %d functions scanned, %d exact duplication(s)\n", nfns, bad);
    if (bad) { printf("dupscan: FAIL\n"); return 1; }
    printf("dupscan: PASS\n");
    return 0;
}
