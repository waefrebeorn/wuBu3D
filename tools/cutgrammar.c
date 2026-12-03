/* cutgrammar — the cut is a pair, not a shot. C11, against the compiled shot table.
 *
 * This is the gate the last two films needed and did not have. Pacing gates measure single shot lengths and were green
 * while the picture read as a camera being swung around a face: two shots of the same actor at the same size, six
 * degrees apart, are a jump cut, and two at the same size thirty degrees apart are a nudge -- the camera slid instead of
 * cutting. Both are invisible to a mean-shot number and both are what "weird panning, weird jittering" means.
 *
 * The rules, from the measured references:
 *   JUMP CUT   same size class (within 10 % of the larger) and azimuths within 12 degrees.
 *   NUDGE      same size class, azimuth moved less than 35 degrees.
 *   a size change of a third (as a fraction of the larger class) is a legal cut on its own.
 *
 * It also prints the coverage numbers that say whether there is a film or a talking head: the setup count, the azimuth
 * arc holding 75 % of the shots, a sector histogram, and how many distinct size classes the edit uses.
 *
 * usage: cutgrammar <header.h> [--verbose]
 * Exit 0 pass, 1 fail, 2 unreadable.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979323846

typedef struct { double dur, size, ang, mark_x, mark_z; int insert, set; } S;

static double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: cutgrammar <header.h> [--verbose]\n"); return 2; }
    int verbose = (argc > 2 && !strcmp(argv[2], "--verbose"));
    FILE *f = fopen(argv[1], "r");
    if (!f) { fprintf(stderr, "cutgrammar: cannot read %s\n", argv[1]); return 2; }

    char line[4096];
    S *sh = NULL;
    int n = 0, in_table = 0;
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, "TOON_SHOT[")) { in_table = 1; continue; }
        if (in_table && !strncmp(line, "};", 2)) break;
        if (!in_table || !strchr(line, '{')) continue;
        /* { set, dur, {ex,ey,ez}, {lx,ly,lz}, fov, ax,az, bx,bz, ayaw, cx,cz, byaw, pose_a, pose_b, talker,
             line, line_t0, night, light_strength, light_dist, expo, tags..., fx, lamp, tx, two, tag_c, tagc, car_x,
             stand_on, want } */
        /* READ THE ROW POSITIONALLY. The emitted initialiser is a long list of numbers with two string triples in the
           middle, so the parse is: every number in order, skipping quoted text. Field order comes from the header's own
           struct.
             0 set  1 dur  2-4 eye  5-7 look  8 fov  9 ax  10 az  11 bx  12 bz  13 ayaw  14 cx  15 cz  16 byaw
             17 pose_a  18 pose_b  19 talker  20 line  21 line_t0  22 night  23 ls  24 ld  25 expo
             26 fx  27 lamp  28 train  29 two  then tagc 30,31,32  33 car_x  34 stand_on  35 want */
        double v[40];
        int nv = 0;
        for (const char *q = line; *q && nv < 40; ) {
            if (*q == '"') { ++q; while (*q && *q != '"') ++q; if (*q) ++q; continue; }
            if ((*q >= '0' && *q <= '9') || *q == '-' || (*q == '.' && q[1] >= '0' && q[1] <= '9')) {
                char *end = NULL;
                double d = strtod(q, &end);
                if (end == q) { ++q; continue; }
                /* -999.000f is the sentinel car; it is a number like any other */
                v[nv++] = d;
                q = end;
                continue;
            }
            ++q;
        }
        if (nv < 20) continue;
        int set = (int)v[0];
        double dur = v[1], ex = v[2], ey = v[3], ez = v[4], lx = v[5], ly = v[6], lz = v[7];
        double ax = v[9], az = v[10];
        double want = nv >= 36 ? v[35] : 0.6;
        (void)ey; (void)ly;
        sh = realloc(sh, sizeof(S) * (size_t)(n + 1));
        S *s = &sh[n++];
        s->set = set;
        s->dur = dur;
        s->size = want;
        s->insert = (want < 0.0);
        s->mark_x = ax;
        s->mark_z = az;
        double dx = ex - lx, dz = ez - lz;
        s->ang = atan2(dx, dz) * 180.0 / PI;
    }
    fclose(f);
    if (n < 2) { fprintf(stderr, "cutgrammar: no shot rows parsed from %s (found %d)\n", argv[1], n); return 2; }

    int bad = 0;
    for (int i = 1; i < n; ++i) {
        if (sh[i].insert || sh[i - 1].insert) continue;      /* a cutaway is meant to be a different place */
        double a = sh[i - 1].size, b = sh[i].size;
        if (a <= 0 || b <= 0) continue;
        double big = a > b ? a : b;
        double dsize = fabs(a - b) / big;
        double dang = fabs(sh[i].ang - sh[i - 1].ang);
        if (dang > 180.0) dang = 360.0 - dang;
        if (dsize < 0.10 && dang < 12.0) {
            printf("  cut %2d -> %2d  JUMP CUT   size %.2f -> %.2f  angle %.1f deg\n", i, i + 1, a, b, dang);
            bad++;
        } else if (dsize < 0.10 && dang < 35.0) {
            printf("  cut %2d -> %2d  NUDGE      size %.2f -> %.2f  angle %.1f deg\n", i, i + 1, a, b, dang);
            bad++;
        } else if (verbose) {
            printf("  cut %2d -> %2d  ok         size %.2f -> %.2f (%.0f %%)  angle %.1f deg\n",
                   i, i + 1, a, b, dsize * 100.0, dang);
        }
    }

    /* coverage */
    double *angs = malloc(sizeof(double) * (size_t)n);
    int na = 0, inserts = 0, classes = 0;
    double seen[16];
    for (int i = 0; i < n; ++i) {
        if (sh[i].insert) { inserts++; continue; }
        angs[na++] = sh[i].ang;
        int found = 0;
        for (int k = 0; k < classes; ++k) if (fabs(seen[k] - sh[i].size) < 0.12) found = 1;
        if (!found && classes < 16) seen[classes++] = sh[i].size;
    }
    for (int i = 0; i < na; ++i) for (int j = i + 1; j < na; ++j) if (angs[j] < angs[i]) { double t = angs[i]; angs[i] = angs[j]; angs[j] = t; }
    double arc75 = 0;
    if (na > 2) {
        int win = (int)(0.75 * na + 0.5);
        if (win < 2) win = 2;
        arc75 = 1e9;
        for (int i = 0; i + win <= na; ++i) {
            double w = angs[i + win - 1] - angs[i];
            if (w < arc75) arc75 = w;
        }
    }
    int sector[8] = { 0 };
    for (int i = 0; i < na; ++i) {
        double a = angs[i];
        int k = (int)((a + 180.0) / 45.0);
        k = k < 0 ? 0 : k > 7 ? 7 : k;
        sector[k]++;
    }
    double total = 0;
    for (int i = 0; i < n; ++i) total += sh[i].dur;

    printf("cutgrammar: %d shots, %.2f s, mean %.2f s\n", n, total, total / n);
    printf("  setups %d, inserts %d, size classes %d, azimuth arc holding 75 %% %.1f deg\n",
           n - inserts, inserts, classes, arc75 > 1e8 ? 0.0 : arc75);
    printf("  sectors");
    for (int k = 0; k < 8; ++k) printf(" %d", sector[k]);
    printf("\n  grammar: %s\n", bad ? "FAIL" : "PASS");
    free(angs); free(sh);
    return bad ? 1 : 0;
}
