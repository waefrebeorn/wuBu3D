/* inccheck -- an unused project #include, PROVEN by removing it and compiling.  (C11 replacement for include_check.py)
 *
 * The heuristic version of this gate ("does the file mention any function the header declares?") produced 41 findings and
 * several were wrong: wu_tests.h supplies the CHECK macro, wu_mesh.h supplies the Mesh type, and a file can use a header's
 * types without calling one of its functions. A gate with false positives is worse than no gate, because it teaches people
 * to skim its output.
 *
 * So each finding is PROVEN, not asserted: copy the translation unit, delete that one include line, compile syntax-only
 * with the same include paths. Still compiles = the include was genuinely unnecessary. Fails = the include stays and
 * nothing is printed. The price of a finding you can act on is one compiler run per candidate.
 *
 * src/ only, deliberately. Every module there builds under one flag set, so a removal proven here is proven. The wua/ and
 * tools/ hosts compile under -DWU_HAVE_WUA and per-target defines, where an include that disappears under -fsyntax-only
 * can still be load-bearing.
 *
 * usage: inccheck          exit 0 = nothing removable, 1 = provably unused includes found
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

/* Source-file table: count cap (storage + scan bound) and name width
   (storage, copy bound, sort temp and memcpys). */
#define IC_MAXF 512
#define IC_NAME_W 256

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

static int compiles(const char *path)
{
    char cmd[1024];
    snprintf(cmd, sizeof cmd,
             "gcc -std=c11 -fsyntax-only -Isrc -Iwua -Ithird_party/Wua/src -Isrc '%s' >/dev/null 2>&1", path);
    return system(cmd) == 0;
}

int main(void)
{
    DIR *d = opendir("src");
    if (!d) { fprintf(stderr, "inccheck: no src/\n"); return 2; }
    int findings = 0, checked = 0;
    static char names[IC_MAXF][IC_NAME_W];
    int nn = 0;
    struct dirent *e;
    while ((e = readdir(d)) && nn < IC_MAXF) {
        size_t l = strlen(e->d_name);
        if (l > 2 && strcmp(e->d_name + l - 2, ".c") == 0 && e->d_name[0] != '.')
            snprintf(names[nn++], IC_NAME_W, "%s", e->d_name);
    }
    closedir(d);
    for (int i = 0; i < nn; ++i)
        for (int j = i + 1; j < nn; ++j)
            if (strcmp(names[j], names[i]) < 0) {
                char t[IC_NAME_W];
                memcpy(t, names[i], IC_NAME_W); memcpy(names[i], names[j], IC_NAME_W); memcpy(names[j], t, IC_NAME_W);
            }

    for (int i = 0; i < nn; ++i) {
        char path[512];
        snprintf(path, sizeof path, "src/%s", names[i]);
        char *text = slurp(path);
        if (!text) continue;
        char own[256];
        snprintf(own, sizeof own, "%s", names[i]);
        char *dot = strstr(own, ".c");
        if (dot) { snprintf(dot, 4, ".h"); }

        char *p = text;
        while ((p = strstr(p, "#include \""))) {
            char *linestart = p;
            while (linestart > text && linestart[-1] != '\n') --linestart;
            /* leading whitespace only: a quoted include inside a comment or a string is not an include */
            int ws = 1;
            for (char *c = linestart; c < p; ++c) if (*c != ' ' && *c != '\t') { ws = 0; break; }
            char *q = p + 10, *qe = strchr(q, '"');
            if (!ws || !qe) { ++p; continue; }
            char inc[256];
            size_t il = (size_t)(qe - q);
            if (il >= sizeof inc) il = sizeof inc - 1;
            memcpy(inc, q, il);
            inc[il] = 0;
            char *nl = strchr(qe, '\n');
            /* skip the file's own header and anything outside src/ */
            const char *base = strrchr(inc, '/');
            base = base ? base + 1 : inc;
            if (strcmp(base, own) == 0 || strncmp(inc, "../", 3) == 0) { p = qe; continue; }

            ++checked;
            /* remove exactly this line into a probe file and see whether the module still parses */
            char *after = nl ? nl + 1 : qe + 1;
            FILE *pf = fopen("/tmp/.inccheck_probe.c", "w");
            if (!pf) { free(text); return 2; }
            fwrite(text, 1, (size_t)(linestart - text), pf);
            fwrite(after, 1, strlen(after), pf);
            fclose(pf);
            if (compiles("/tmp/.inccheck_probe.c")) {
                printf("  src/%s: %s\n", names[i], inc);
                ++findings;
            }
            p = qe;
        }
        free(text);
    }
    remove("/tmp/.inccheck_probe.c");
    if (findings) {
        printf("inccheck: FAIL -- %d provably unused include(s) of %d project includes\n", findings, checked);
        return 1;
    }
    printf("inccheck: PASS (%d project includes; none removable)\n", checked);
    return 0;
}
