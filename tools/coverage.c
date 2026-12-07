/* coverage -- how many sides of the subject does the film actually shoot?
 *
 * The storyboard for film2 shows 29 shots and almost all of them are the same man at the same stand seen from the same
 * side of the same street. That is not a matter of taste and it is not visible in any existing gate: framing_gate is
 * happy because each shot hits the size class it asked for, pace is happy because the cuts are 2.06 s, vis_gate is
 * happy because the ink is inside the frame. A film can satisfy all three and still be one camera angle repeated.
 *
 * The measure is angular. Every shot has an eye and an aim; the aim is where the shot looks, which for a dialogue film
 * is the subject. So the azimuth of the eye around the aim is the side of the subject the shot is on. If most shots sit
 * inside one quarter-turn, the film has one side, whatever its shot sizes say.
 *
 * The tool finds the narrowest arc that covers 75% of the shots. Under 90 degrees is one side of a person.
 *
 * usage: coverage <script.h>
 * exit:  0 pass, 1 one side, 2 cannot read the table
 *
 * Built by make coverage; no dependencies beyond stdio and libm.
 */
#include <stdio.h>

/* Full turn in degrees (both wrap adjustments and the initial best arc). */
#define COV_FULL_DEG 360.0f
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAX_SHOTS 512

typedef struct { int set; float camx, camz, lookx, lookz; int insert; } Row;

/* the generated literals carry an f suffix ("{-0.479f,1.520f,1.540f}") so a chain of strtof stalls on the 'f'
   between numbers: step over anything that is not the start of a number before each read. */
static float next_float(const char **pp)
{
    const char *p = *pp;
    while (*p && !((*p >= '0' && *p <= '9') || *p == '-' || *p == '+')) p++;
    if (!*p) { *pp = p; return 0.0f; }
    char *e = NULL;
    float v = strtof(p, &e);
    *pp = (e && e > p) ? e : p + 1;
    return v;
}

static int cmp_float(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x < y) ? -1 : (x > y);
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "tools/film2_script.h";
    FILE *fp = fopen(path, "r");
    if (!fp) { fprintf(stderr, "coverage: cannot open %s\n", path); return 2; }

    Row rows[MAX_SHOTS];
    int n = 0, in_table = 0;
    char line[4096];
    while (fgets(line, sizeof line, fp)) {
        if (strstr(line, "TOON_SHOT[")) { in_table = 1; continue; }
        if (!in_table) continue;
        if (!strncmp(line, "};", 2)) break;
        if (strncmp(line, "    {", 5)) continue;
        if (n >= MAX_SHOTS) break;

        /* the row is: { set, dur, {camx,camy,camz}, {lookx,looky,lookz}, ... } -- two vector literals is all we need */
        /* the generated literals carry an f suffix ("{-0.479f,1.520f,1.540f}") so sscanf("%f,%f,%f") stops at the
           first 'f' and matches nothing; read three floats with strtof and step over the punctuation by hand. */
        const char *p = strchr(line, '{');            /* the row's own brace */
        if (!p) continue;
        p = strchr(p + 1, '{');                       /* camera vector */
        if (!p) continue;
        float cx = next_float(&p), cy = next_float(&p), cz = next_float(&p);
        p = strchr(p, '{');                           /* aim vector */
        if (!p) continue;
        p++;
        float lx = next_float(&p), ly = next_float(&p), lz = next_float(&p);
        (void)cy; (void)ly;

        int set = 0;
        sscanf(line, "    { %d", &set);
        /* AN INSERT HAS NO SIDE OF THE SUBJECT TO BE ON -- it is a shot of a car. The table marks one with a negative
           ask (want = -1, see film2_build's INSERTS), so it is counted and left out of the arc. */
        int ins = 0;
        { const char *w = strstr(line, "-1.000f },"); if (w) ins = 1; }

        rows[n].set = set;
        rows[n].insert = ins;
        rows[n].camx = cx; rows[n].camz = cz;
        rows[n].lookx = lx; rows[n].lookz = lz;
        n++;
    }
    fclose(fp);
    if (n < 2) { fprintf(stderr, "coverage: no shot rows in %s\n", path); return 2; }

    float az[MAX_SHOTS];
    int nsub = 0, nins = 0;
    for (int i = 0; i < n; ++i) {
        if (rows[i].insert) { nins++; continue; }
        (void)0;
        float dx = rows[i].camx - rows[i].lookx;
        float dz = rows[i].camz - rows[i].lookz;
        float deg;
        if (fabsf(dx) < 1e-4f && fabsf(dz) < 1e-4f) deg = 0.0f;
        else {
            deg = atan2f(dx, dz) * 57.29578f;
            if (deg < 0.0f) deg += COV_FULL_DEG;
        }
        az[nsub++] = deg;
    }
    n = nsub;
    qsort(az, (size_t)n, sizeof(float), cmp_float);

    /* narrowest arc holding 75% of the shots: walk a window over the sorted circle, counting the wrap */
    int need = (n * 3 + 3) / 4;
    float best = COV_FULL_DEG;
    int best_lo = 0;
    for (int i = 0; i < n; ++i) {
        float a0 = az[i], a1 = az[(i + need - 1) % n];
        float span = a1 - a0;
        if (span < 0.0f) span += COV_FULL_DEG;
        if (span < best) { best = span; best_lo = i; }
    }

    int sets = 0, seen[64] = {0};
    for (int i = 0; i < n; ++i) if (rows[i].set >= 0 && rows[i].set < 64 && !seen[rows[i].set]) { seen[rows[i].set] = 1; sets++; }

    printf("coverage: %s\n", path);
    printf("  %d subject shots (%d insert(s) left out), %d set(s), azimuth span of the 75%% core %.1f deg (%d of %d shots in it)\n",
           n, nins, sets, best, need, n);
    printf("  core starts at %.1f deg, from shot with eye at %.2f,%.2f aiming %.2f,%.2f\n",
           az[best_lo], rows[best_lo].camx, rows[best_lo].camz, rows[best_lo].lookx, rows[best_lo].lookz);

    /* the sectors, so a reader can see the shape rather than one number */
    printf("  sectors:");
    for (int s = 0; s < 8; ++s) {
        int c = 0;
        for (int i = 0; i < n; ++i) if ((int)(az[i] / 45.0f) % 8 == s) c++;
        printf(" %d deg:%d", s * 45, c);
    }
    printf("\n");

    int fail = 0;
    if (best < 90.0f) {
        printf("coverage: FAIL the film shoots one side of the subject: 75%% of its shots sit in a %.1f deg arc, "
               "which is a quarter turn and less\n", best);
        fail = 1;
    }
    /* the location count is reported, not failed: a sixty-second episode on one street is one place on purpose and
       the film in this tree is written that way. What is not on purpose is seeing it from one side, and that is the
       check above. An insert (the clock, the stand, the tag) would move this number and does not move the arc. */
    if (sets < 2 && n > 16)
        printf("  note: %d shots and one location -- no insert leaves the street\n", n);
    if (!fail) printf("coverage: PASS\n");
    return fail;
}
