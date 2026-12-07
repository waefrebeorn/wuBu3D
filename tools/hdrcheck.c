/* hdrcheck -- does every header compile on its own?  (C11 replacement for tools/header_check.py)
 *
 * "Keep every module self-contained" has a mechanical test: a translation unit whose whole content is
 * #include "wu_x.h" must compile. If it does not, that header is relying on some other header being included first, which
 * means every consumer has to know an invisible include order -- the exact coupling the rule exists to prevent.
 *
 * The failure mode is quiet: a header only ever included after wu_math.h looks fine in every real build, and the first
 * person to include it alone gets `unknown type name 'V3'` with no idea why.
 *
 * WHY C: the pipeline is C11. A gate that runs on Python is a gate that stops running the day Python is removed, which is
 * the point of removing it.
 *
 * usage: hdrcheck [--fix]
 * exit 0 = every header compiles alone, 1 = at least one does not
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

#define MAXH 256
#define HC_NAME_W 256 /* header-name width: storage, copy bound and sort temp */

static const struct { const char *token; const char *inc; } PROBES[] = {
    { "V3", "#include \"wu_math.h\"" },
    { "M4", "#include \"wu_math.h\"" },
    { "uint8_t", "#include <stdint.h>" },
    { "uint16_t", "#include <stdint.h>" },
    { "uint32_t", "#include <stdint.h>" },
    { "uint64_t", "#include <stdint.h>" },
    { "int8_t", "#include <stdint.h>" },
    { "size_t", "#include <stddef.h>" },
    { "FILE", "#include <stdio.h>" },
    { "va_list", "#include <stdarg.h>" },
    { "malloc", "#include <stdlib.h>" },
    { "free", "#include <stdlib.h>" },
    { "memcpy", "#include <string.h>" },
    { "memset", "#include <string.h>" },
    { "strlen", "#include <string.h>" },
    { "sqrtf", "#include <math.h>" },
    { "fabsf", "#include <math.h>" },
    { "tanf", "#include <math.h>" },
};
#define NPROBES ((int)(sizeof PROBES / sizeof PROBES[0]))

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

/* gcc -fsyntax-only on a one-line translation unit, stderr captured to a file we read back: a gate must see the whole
 * error, not a log level's worth of it. */
static int probe(const char *srcfile, const char *inc, char *err, size_t errsz)
{
    char cmd[2048];
    snprintf(cmd, sizeof cmd, "gcc -fsyntax-only -std=c11 -Isrc '%s' 2>&1", srcfile);
    FILE *p = popen(cmd, "r");
    if (!p) return 0;
    size_t used = 0;
    err[0] = 0;
    size_t got;
    while ((got = fread(err + used, 1, errsz - 1 - used, p)) > 0) {
        used += got;
        if (used >= errsz - 1) break;
    }
    err[used] = 0;
    int rc = pclose(p);
    return rc == 0;
}

static char *read_all(const char *path)
{
    return slurp(path);
}

int main(int argc, char **argv)
{
    const int fix = (argc > 1 && strcmp(argv[1], "--fix") == 0);
    DIR *d = opendir("src");
    if (!d) { fprintf(stderr, "hdrcheck: no src/\n"); return 2; }

    static char names[MAXH][HC_NAME_W];
    int nh = 0;
    struct dirent *e;
    while ((e = readdir(d)) && nh < MAXH) {
        size_t l = strlen(e->d_name);
        if (l > 2 && strcmp(e->d_name + l - 2, ".h") == 0 && e->d_name[0] != '.')
            snprintf(names[nh++], HC_NAME_W, "%s", e->d_name);
    }
    closedir(d);
    /* sorted, so the report is stable and two runs can be diffed */
    for (int i = 0; i < nh; ++i)
        for (int j = i + 1; j < nh; ++j)
            if (strcmp(names[j], names[i]) < 0) {
                char t[HC_NAME_W];
                memcpy(t, names[i], HC_NAME_W);
                memcpy(names[i], names[j], HC_NAME_W);
                memcpy(names[j], t, HC_NAME_W);
            }

    int broken = 0;
    char err[8129];
    char probe_path[512];
    snprintf(probe_path, sizeof probe_path, "src/.hdrprobe_XXXXXX.c");
    /* one probe file, rewritten per header: no tempfile churn, and it lands in src/ so -Isrc resolves as it does for real */
    for (int i = 0; i < nh; ++i) {
        FILE *pf = fopen("src/.hdrprobe.c", "w");
        if (!pf) { fprintf(stderr, "hdrcheck: cannot write probe\n"); return 2; }
        fprintf(pf, "#include \"%s\"\n", names[i]);
        fclose(pf);
        if (probe("src/.hdrprobe.c", names[i], err, sizeof err)) continue;

        ++broken;
        char text_path[512];
        snprintf(text_path, sizeof text_path, "src/%s", names[i]);
        char *text = read_all(text_path);
        char missing[8][64];
        int nm = 0;
        for (int k = 0; k < NPROBES; ++k)
            if (strstr(err, PROBES[k].token) && (!text || !strstr(text, PROBES[k].inc))) {
                int dup = 0;
                for (int m = 0; m < nm; ++m) if (strcmp(missing[m], PROBES[k].inc) == 0) dup = 1;
                if (!dup && nm < 8) snprintf(missing[nm++], 64, "%s", PROBES[k].inc);
            }
        printf("  %s: needs ", names[i]);
        if (!nm) printf("unknown -- read the error\n");
        else { for (int m = 0; m < nm; ++m) printf("%s%s", m ? ", " : "", missing[m]); printf("\n"); }

        if (fix && nm) {
            /* insert after the include guard's #define, keeping the guard first */
            char out[8192];
            size_t used = 0;
            const char *p = text ? text : "";
            while (*p && used < sizeof out - 1) out[used++] = *p++;
            out[used] = 0;
            char *guard = strstr(out, "#define");
            if (guard) {
                char *nl = strchr(guard, '\n');
                if (nl) {
                    char ins[512];
                    size_t il = 0;
                    for (int m = 0; m < nm; ++m) il += (size_t)snprintf(ins + il, sizeof ins - il, "%s\n", missing[m]);
                    char tail[8192];
                    snprintf(tail, sizeof tail, "%s", nl + 1);
                    nl[1] = 0;
                    used = strlen(out);
                    snprintf(out + used, sizeof out - used, "%s%s", ins, tail);
                }
            }
            FILE *of = fopen(text_path, "w");
            if (of) { fputs(out, of); fclose(of); printf("    -> inserted\n"); }
        }
        free(text);
        (void)probe_path;
    }
    remove("src/.hdrprobe.c");

    if (!broken) { printf("hdrcheck: %d headers, every one compiles alone\n", nh); return 0; }
    printf("hdrcheck: %d of %d headers do NOT compile alone\n", broken, nh);
    if (fix) printf("hdrcheck: re-run without --fix to confirm\n");
    return 1;
}
