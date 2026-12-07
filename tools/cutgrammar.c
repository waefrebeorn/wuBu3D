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
#define CGR_MAXFIELDS 40 /* shot-record floats read positionally (scratch + bound) */
#define CGR_NSECT 8 /* azimuth sectors: divisor and clamp must agree */

typedef struct { double dur, size, ang, mark_x, mark_z, to_x, to_z; int insert, set, pose; } S;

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
        double v[CGR_MAXFIELDS];
        int nv = 0;
        for (const char *q = line; *q && nv < CGR_MAXFIELDS; ) {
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
        double ax = v[9], az = v[10], bx = v[11], bz = v[12];
        int pose = nv >= 18 ? (int)v[17] : 0;
        /* WANT IS THE LAST NUMBER IN THE ROW, whatever the row's length: counting from the front broke the moment
           the struct gained a field and the insert flag was read as 1.30 instead of -1, so a cutaway was judged as a
           close-up and reported as a nudge. */
        double want = nv > 0 ? v[nv - 1] : 0.6;
        (void)ey; (void)ly;
        sh = realloc(sh, sizeof(S) * (size_t)(n + 1));
        S *s = &sh[n++];
        s->set = set;
        s->dur = dur;
        s->size = want;
        s->insert = (want < 0.0);
        s->mark_x = ax;
        s->mark_z = az;
        s->to_x = bx;
        s->to_z = bz;
        s->pose = pose;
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
        int k = (int)((a + 180.0) / (360.0 / CGR_NSECT));
        k = k < 0 ? 0 : k > CGR_NSECT - 1 ? CGR_NSECT - 1 : k;
        sector[k]++;
    }
    double total = 0;
    for (int i = 0; i < n; ++i) total += sh[i].dur;

    /* THE ACTION TEST. Everything above this line is about the camera, and a camera can be perfect around a man who
       never moves. This counts what changes BETWEEN shots that is not the lens: a walk (the shot's second mark differs
       from the first), a pose change, a mark change, or a cutaway to an object. A cut that only moves the camera is a
       pan with extra steps, which is what the last film was. */
    int walks = 0, moved = 0, motivated = 0;
    double walked = 0.0;
    for (int i = 0; i < n; ++i) {
        double dx = sh[i].to_x - sh[i].mark_x, dz = sh[i].to_z - sh[i].mark_z;
        double d = sqrt(dx * dx + dz * dz);
        if (d > 0.05) { walks++; walked += d; }
    }
    for (int i = 1; i < n; ++i) {
        if (sh[i].insert || sh[i - 1].insert) { motivated++; continue; }
        double dmark = sqrt(pow(sh[i].mark_x - sh[i - 1].mark_x, 2) + pow(sh[i].mark_z - sh[i - 1].mark_z, 2));
        int pose_changed = sh[i].pose != sh[i - 1].pose;
        double a = sh[i - 1].size, b = sh[i].size, big = a > b ? a : b;
        int size_changed = big > 0 && fabs(a - b) / big >= 0.30;
        if (dmark > 0.05) moved++;
        if (dmark > 0.05 || pose_changed || size_changed) motivated++;
    }
    double pct = n > 1 ? 100.0 * motivated / (n - 1) : 0.0;
    printf("  walking shots %d (%.1f m of travel), cuts that move him %d, cuts with an action change %.0f %%\n",
           walks, walked, moved, pct);
    /* THE TRAVEL FLOOR IS 2.5 m, NOT 6. A 40 degree lens at 5 m sees about 2 m across, so a long traverse cannot be held
       in one shot -- the lane cuts instead, and the cut carries him further along. What matters is that the figure is
       seen in motion (walks >= 3) or that the cuts move him (moved >= 6), not that any single shot covers six metres. */
    /* THE MOTIVE: does every cut say why it is there? The reference skill's shot breakdown has a "reason to cut" column
       and mine had none, so a cut could be geometrically legal and still arbitrary. This counts the shots whose plan
       states a cue and a reason. */
    int nshots_m = 0, n_mot = 0;
    {
        FILE *h = fopen(argv[1], "r");
        if (h) {
            char l2[1024];
            int inm = 0;
            while (fgets(l2, sizeof l2, h)) {
                if (strstr(l2, "TOON_MOTIVE[")) { inm = 1; continue; }
                if (inm && !strncmp(l2, "};", 2)) break;
                if (!inm) continue;
                char cue[64] = { 0 }, why[256] = { 0 };
                if (sscanf(l2, " { \"%63[^\"]\", \"%255[^\"]\" }", cue, why) == 2) {
                    nshots_m++;
                    if (cue[0] && why[0]) n_mot++;
                }
            }
            fclose(h);
        }
    }
    printf("  motive: %d of %d shots state a cue and a reason\n", n_mot, nshots_m);
    int motive_ok = (nshots_m > 0) ? (n_mot * 100 >= nshots_m * 80) : 0;

    int action_ok = ((walks >= 3 || moved >= 6) && walked >= 2.5 && pct >= 50.0) && motive_ok;
    printf("  setups %d, inserts %d, size classes %d, azimuth arc holding 75 %% %.1f deg\n",
           n - inserts, inserts, classes, arc75 > 1e8 ? 0.0 : arc75);
    printf("  sectors");
    for (int k = 0; k < 8; ++k) printf(" %d", sector[k]);
    printf("\n  grammar: %s\n", bad ? "FAIL" : "PASS");
    free(angs); free(sh);
    return (bad || !action_ok) ? 1 : 0;
}
