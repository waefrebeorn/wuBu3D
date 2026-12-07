/* alloccheck -- every frame_alloc in a function must have a matching frame_release of the same variable.
 *               (C11 replacement for alloc_check.py)
 *
 * Found by a real defect: extracting a test scope into its own file cut one line short and took the `frame_release(&lf)`
 * with it. The file still balanced its braces, still compiled, and still passed its own assertion -- but the frame leaked
 * on every run, and an unrelated glow check later in the suite started failing because of it.
 *
 * That is the signature of the class: nothing local looks wrong. The cheap way to see it is to compare allocations against
 * releases per function, which is what this does.
 *
 * usage: alloccheck        exit 0 = no leaks, 1 = at least one function allocates without releasing
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    if (!b) { fclose(f); return NULL; }
    size_t got = fread(b, 1, (size_t)n, f);
    b[got] = 0;
    fclose(f);
    return b;
}

/* count how many times `&name` follows the given call prefix, per identifier, into a small table */
#define MAXID 64
#define AC_MAXF 512 /* scanned-file cap: storage + scan bound */
#define AC_NAME_W 256 /* file-name width: storage, copy bound, sort temp, memcpys */
typedef struct { char name[64]; int n; } IdCount;

static void scan_calls(const char *body, const char *prefix, IdCount *tab, int *ntab)
{
    size_t pl = strlen(prefix);
    const char *p = body;
    while ((p = strstr(p, prefix))) {
        const char *q = p + pl;
        while (*q == ' ' || *q == '\t' || *q == '\n') ++q;
        if (*q != '&') { p = q; continue; }
        ++q;
        while (*q == ' ' || *q == '\t') ++q;
        const char *s = q;
        while (isalnum((unsigned char)*q) || *q == '_') ++q;
        size_t l = (size_t)(q - s);
        if (l == 0 || l >= 64) { p = q; continue; }
        char name[64];
        memcpy(name, s, l);
        name[l] = 0;
        int k = 0;
        for (; k < *ntab; ++k) if (strcmp(tab[k].name, name) == 0) break;
        if (k == *ntab) {
            if (*ntab >= MAXID) { p = q; continue; }
            snprintf(tab[k].name, 64, "%s", name);
            tab[k].n = 0;
            ++(*ntab);
        }
        ++tab[k].n;
        p = q;
    }
}

static int looks_like_signature(const char *line, char *name, size_t namesz)
{
    if (line[0] == ' ' || line[0] == '\t' || line[0] == '}' || line[0] == '/' || line[0] == '*' || line[0] == '#')
        return 0;
    if (!isalpha((unsigned char)line[0]) && line[0] != '_') return 0;
    const char *open = strchr(line, '(');
    if (!open) return 0;
    const char *close = strrchr(line, ')');
    if (!close || close < open) return 0;
    for (const char *c = close + 1; *c; ++c)
        if (*c != ' ' && *c != '\t' && *c != '\r' && *c != '\n' && *c != '{') return 0;
    if (strchr(open, ';')) return 0;
    /* the identifier is the token before '(' */
    const char *e = open;
    while (e > line && (e[-1] == ' ' || e[-1] == '\t')) --e;
    const char *s = e;
    while (s > line && (isalnum((unsigned char)s[-1]) || s[-1] == '_')) --s;
    if (s == e) return 0;
    size_t l = (size_t)(e - s);
    if (l >= namesz) return 0;
    memcpy(name, s, l);
    name[l] = 0;
    return 1;
}

int main(void)
{
    static const char *dirs[] = { "src", "wua", "tools", "wet" };
    int bad = 0, checked = 0;
    for (int d = 0; d < 4; ++d) {
        DIR *dp = opendir(dirs[d]);
        if (!dp) continue;
        static char names[AC_MAXF][AC_NAME_W];
        int nn = 0;
        struct dirent *e;
        while ((e = readdir(dp)) && nn < AC_MAXF) {
            size_t l = strlen(e->d_name);
            if (l > 2 && strcmp(e->d_name + l - 2, ".c") == 0 && e->d_name[0] != '.')
                snprintf(names[nn++], AC_NAME_W, "%s", e->d_name);
        }
        closedir(dp);
        for (int i = 0; i < nn; ++i)
            for (int j = i + 1; j < nn; ++j)
                if (strcmp(names[j], names[i]) < 0) {
                    char t[AC_NAME_W];
                    memcpy(t, names[i], AC_NAME_W); memcpy(names[i], names[j], AC_NAME_W); memcpy(names[j], t, AC_NAME_W);
                }

        for (int f = 0; f < nn; ++f) {
            char path[512];
            snprintf(path, sizeof path, "%s/%s", dirs[d], names[f]);
            char *text = slurp(path);
            if (!text) continue;
            char *lines[20000];
            int nl = 0;
            lines[nl++] = text;
            for (char *c = text; *c && nl < 20000; ++c)
                if (*c == '\n') { *c = 0; lines[nl++] = c + 1; }

            for (int i = 0; i + 1 < nl; ++i) {
                char fn[128];
                if (!looks_like_signature(lines[i], fn, sizeof fn)) continue;
                /* the body must open on the next line, and the next line must actually be a brace */
                char *nx = lines[i + 1];
                while (*nx == ' ' || *nx == '\t' || *nx == '\r') ++nx;
                /* allow a brace at the end of the signature line too */
                char *same = strrchr(lines[i], '{');
                if (*nx != '{' && !same) continue;

                /* walk to the matching close brace, counting braces per line */
                int depth = 0, start = i + 1, end = -1;
                for (int j = i + 1; j < nl; ++j) {
                    for (const char *c = lines[j]; *c; ++c) {
                        if (*c == '{') ++depth;
                        else if (*c == '}') { --depth; if (depth <= 0 && j > i) { end = j; break; } }
                    }
                    if (end >= 0) break;
                }
                if (end < 0) continue;
                size_t blen = 0;
                for (int j = start; j <= end; ++j) blen += strlen(lines[j]) + 1;
                char *body = malloc(blen + 1);
                if (!body) { free(text); return 2; }
                body[0] = 0;
                for (int j = start; j <= end; ++j) { strcat(body, lines[j]); strcat(body, "\n"); }

                IdCount alloc[64], rel[64];
                int na = 0, nr = 0;
                scan_calls(body, "frame_alloc", alloc, &na);
                scan_calls(body, "frame_release", rel, &nr);
                int leaked = 0;
                for (int k = 0; k < na; ++k) {
                    int got = 0;
                    for (int m = 0; m < nr; ++m) if (strcmp(rel[m].name, alloc[k].name) == 0) got = rel[m].n;
                    if (got < alloc[k].n) { leaked = 1; break; }
                }
                if (leaked) {
                    printf("  %s/%s:%d %s() allocates frame(s) with no matching release\n", dirs[d], names[f], i + 1, fn);
                    ++bad;
                }
                if (getenv("ALLOC_LIST")) printf("CHECK %s/%s:%d %s\n", dirs[d], names[f], i + 1, fn);
                ++checked;
                free(body);
                i = end; /* the body cannot contain another top-level function */
            }
            free(text);
        }
    }
    if (bad) { printf("alloccheck: FAIL -- %d function(s) leak a frame\n", bad); return 1; }
    printf("alloccheck: PASS (%d functions, every frame_alloc has a frame_release)\n", checked);
    return 0;
}
