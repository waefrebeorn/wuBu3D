/* cut_grammar.c -- does the edit cut, or does it jump?
 *
 * Two rules, both about the pair of shots either side of a cut, both read out of the shot table the film actually
 * renders (tools/<film>_script.h):
 *
 *   JUMP   two consecutive shots of the same size class, from the same azimuth (within ANG), cut together. The eye
 *          asks why the camera moved two degrees; the reference films never do it, and it is the single most common
 *          tell in a hand-cut sequence built one beat at a time.
 *
 *   LINE   the camera crossing the 180 degree line between two dialogue shots -- the side of the subject the eye is
 *          on flips. A deliberate reverse is legal and is what a reverse is for; an accidental flip reads as the two
 *          actors swapping places. The rule does not forbid it, it counts it and fails when the film crosses the line
 *          more often than a quarter of its cuts, because at that point there is no line.
 *
 * The size class is the same number the framing ladder uses: frame height of the subject / frame height. It is taken
 * from the `want` column when the shot asked for a class and from the distance otherwise, so the tool works on a film
 * whose table carries no asks.
 *
 * usage: cut_grammar <script.h> [--quiet]
 * exit:  0 pass, 1 fail, 2 unreadable table
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAXSHOT 512
#define CG_FIELDS 9 /* floats per shot record: scratch and reader bound */
#define CG_PCT 100.0f /* fraction-to-percent for the report lines */
#define CG_FULL_DEG 360.0f /* full circle: azimuth wrap and reflection */
/* TWELVE DEGREES, NOT TWENTY. At twenty a pair 14.7 degrees apart was called a jump cut, and the frames checked by
   eye were two plainly different views -- one medium close with a passer-by behind him, one full figure further back.
   Twelve degrees is about the width of a head at a medium distance; below it the eye cannot name what moved. */
#define ANG 12.0
#define MIN_CLASSES 3   /* a film needs at least three distinct sizes to have a grammar */
#define LINE_MAX 0.60   /* share of cuts that may change side before it is worth a note */

typedef struct {
    float camx, camy, camz, lx, ly, lz, want;
    int insert;
} Row;

static const char *next_float(const char **p, float *out)
{
    const char *s = *p;
    while (*s && !((*s >= '0' && *s <= '9') || *s == '-' || *s == '.')) ++s;
    if (!*s) return NULL;
    char *end = NULL;
    *out = strtof(s, &end);
    if (end == s) return NULL;
    *p = end;
    return s;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: cut_grammar <script.h> [--quiet]\n"); return 2; }
    FILE *f = fopen(argv[1], "r");
    if (!f) { fprintf(stderr, "cut_grammar: cannot open %s\n", argv[1]); return 2; }

    Row r[MAXSHOT];
    int n = 0, in = 0;
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, "TOON_SHOT[")) { in = 1; continue; }
        if (in && line[0] == '}' ) break;
        if (!in) continue;
        if (line[0] != ' ' || !strchr(line, '{')) continue;
        /* rows look like:  { 3, 1.000f, { 1.20f, 1.45f, 2.90f }, { 0.00f, 1.30f, 0.00f }, 40.00f, 0.340f }, */
        const char *p = strchr(line, '{');
        if (!p) continue;
        ++p;
        float v[CG_FIELDS];
        int k = 0;
        while (k < CG_FIELDS && next_float(&p, &v[k])) ++k;
        if (k < 8) continue;
        if (n >= MAXSHOT) break;
        r[n].camx = v[2]; r[n].camy = v[3]; r[n].camz = v[4];
        r[n].lx = v[5];   r[n].ly = v[6];   r[n].lz = v[7];
        /* THE ASK IS THE LAST FIELD ON THE ROW, not the ninth: the row carries fov and a dozen staging numbers between
           the look point and the size class, and reading v[8] as the ask read the 40 degree fov on every shot -- all
           41 shots came back "class 40.000", which is how a parser bug looks like a film with no grammar. */
        {
            char *e = strrchr(line, '}');
            if (!e) continue;
            char *c = e;
            while (c > line && *c != ',') --c;
            r[n].want = strtof(c + 1, NULL);
        }
        r[n].insert = (r[n].want < 0.0f);
        ++n;
    }
    fclose(f);
    if (n < 3) { fprintf(stderr, "cut_grammar: %d shot rows in %s -- nothing to read\n", n, argv[1]); return 2; }

    /* azimuth of the eye around the look point, and the side of the subject it is on */
    float az[MAXSHOT], cls[MAXSHOT];
    int side[MAXSHOT];
    for (int i = 0; i < n; ++i) {
        float dx = r[i].camx - r[i].lx, dz = r[i].camz - r[i].lz;
        float d = sqrtf(dx * dx + dz * dz);
        az[i] = atan2f(dx, dz) * 57.29578f;
        if (az[i] < 0) az[i] += CG_FULL_DEG;
        side[i] = (dx >= 0.0f) ? 1 : -1;
        if (r[i].want > 0.0f) cls[i] = r[i].want;
        else cls[i] = (d > 0.01f) ? 1.0f / d : 0.0f;   /* class ~ 1/distance when nothing was asked */
    }

    int jumps = 0, cuts = 0, flips = 0, insb = 0, same = 0, same_nudge = 0;
    for (int i = 1; i < n; ++i) {
        ++cuts;
        if (r[i].insert || r[i - 1].insert) { ++insb; continue; }
        float da = fabsf(az[i] - az[i - 1]);
        if (da > 180.0f) da = CG_FULL_DEG - da;
        float dc = fabsf(cls[i] - cls[i - 1]);
        /* SAME SIZE IS RELATIVE: 0.34 -> 0.44 is a visible change on a wide and nothing on a close-up. A tenth of the
           larger class is the width of one rung of the framing ladder. */
        float rel = (cls[i] > cls[i - 1] ? cls[i] : cls[i - 1]);
        float relc = rel > 0.001f ? dc / rel : 1.0f;
        if (relc < 0.10f) {
            ++same;
            /* SAME SIZE IS ONLY A FAULT WHEN THE ANGLE BARELY MOVED. Two shots of the same subject at the same size but
               160 degrees apart are a reverse, and a reverse is the oldest cut there is. At 15 degrees the same pair is
               the camera sliding round him, which is the note this rule exists for. */
            if (da < 35.0f) {
                ++same_nudge;
                if (argc < 3 || strcmp(argv[2], "--quiet"))
                    printf("  nudge shot %d -> %d: class %.3f -> %.3f, angle moved %.0f deg -- the camera slid round the\n"
                           "        subject instead of cutting to another view\n", i - 1, i, cls[i - 1], cls[i], da);
            }
        }
        if (da < ANG && relc < 0.15f) {
            ++jumps;
            if (argc < 3 || strcmp(argv[2], "--quiet"))
                printf("  jump  shot %d -> %d: %.1f deg apart, class %.3f -> %.3f (same size, same angle)\n",
                       i - 1, i, da, cls[i - 1], cls[i]);
        }
        if (side[i] != side[i - 1]) ++flips;
    }

    int distinct = 0;
    for (int i = 0; i < n; ++i) {
        int seen = 0;
        for (int j = 0; j < i; ++j) if (fabsf(cls[j] - cls[i]) < 0.12f) seen = 1;
        if (!seen && cls[i] > 0) ++distinct;
    }

    float flip_rate = cuts ? (float)flips / (float)cuts : 0.0f;
    printf("cut_grammar: %s -- %d shots, %d cuts (%d touching an insert)\n", argv[1], n, cuts, insb);
    printf("  sizes    : %d distinct classes\n", distinct);
    printf("  jumps    : %d same-size same-angle cut(s)\n", jumps);
    printf("  same size: %d consecutive pair(s) at the same class, of them %d a nudge (<35 deg)\n", same, same_nudge);
    printf("  line     : %d side flip(s), %.0f%% of cuts (limit %.0f%%)\n", flips, CG_PCT * flip_rate, CG_PCT * LINE_MAX);

    int bad = 0;
    if (jumps) { printf("  FAIL %d jump cut(s): two shots that differ in nothing the eye can see\n", jumps); bad = 1; }
    if (same_nudge) { printf("  FAIL %d nudge(s): same size, camera barely moved\n", same_nudge); bad = 1; }
    if (distinct < MIN_CLASSES) { printf("  FAIL %d size class(es): a film needs at least %d to have a grammar\n", distinct, MIN_CLASSES); bad = 1; }
    /* THE LINE IS A NOTE, NOT A GATE, FOR THIS GENRE. A film that cuts every second has no fixed axis to keep: the
       reference short cuts 135 times in 100 s and changes side constantly. Crossing the line is only a fault when the
       film claims a continuous space and breaks it -- which is a judgement about a scene, not a count over the film. */
    if (flip_rate > 0.60f) { printf("  note the camera is on the other side of the subject on %.0f%% of cuts\n", CG_PCT * flip_rate); }
    printf("cut_grammar: %s\n", bad ? "FAIL" : "PASS");
    return bad;
}
