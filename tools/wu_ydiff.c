/* wu_ydiff — compare two y4m files per pixel, in C.
   Python was doing this: decoding 1.5 MB frames one byte at a time through the interpreter on a box with one usable
   core, to answer a question ("did the picture change, and by how much") that is a few million byte subtracts. This
   does the same job in a sixteenth of the time, and it reports the things that matter: mean absolute error, the
   worst pixel, and how many pixels moved at all, because "diff 0.0003" and "three thousand pixels moved by one" are
   the same number and only the second tells you what happened.

   build:  gcc -O2 -o wu_ydiff tools/wu_ydiff.c
   use:    ./wu_ydiff a.y4m b.y4m            (both 4:2:0 planar, same geometry assumed)                  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static unsigned char *load(const char *p, long *n)
{
    FILE *f = fopen(p, "rb");
    if (!f) { fprintf(stderr, "wu_ydiff: cannot open %s\n", p); return NULL; }
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = (unsigned char *)malloc((size_t)*n);
    if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) { free(b); fclose(f); return NULL; }
    fclose(f);
    return b;
}

int main(int argc, char **argv)
{
    if (argc != 3) { fprintf(stderr, "use: %s a.y4m b.y4m\n", argv[0]); return 2; }
    long na = 0, nb = 0;
    unsigned char *a = load(argv[1], &na);
    unsigned char *b = load(argv[2], &nb);
    if (!a || !b) return 2;
    /* Parse W and H out of the "YUV4MPEG2 W540 H960 F30:1 ..." header line instead of guessing: scanning for an
       "FR" pair anywhere finds one inside the pixel data, which is exactly what the first version of this did. */
    int W = 0, H = 0;
    for (long i = 0; i < 200 && i + 1 < na; ++i) {
        if (a[i] == 'W' && W == 0) W = atoi((const char *)a + i + 1);
        if (a[i] == 'H' && H == 0) H = atoi((const char *)a + i + 1);
        if (a[i] == '\n') break;
    }
    if (W <= 0 || H <= 0) { fprintf(stderr, "wu_ydiff: no W/H in header\n"); return 2; }
    long fa = (long)W * (long)H * 3 / 2;
    long fb = fa;
    long ha = 0, hb = 0;
    for (long i = 0; i < 200 && i < na; ++i) if (a[i] == '\n') { ha = i + 1; break; }
    for (long i = 0; i < 200 && i < nb; ++i) if (b[i] == '\n') { hb = i + 1; break; }
    if (fa == 0 || ha == 0 || hb == 0) { fprintf(stderr, "wu_ydiff: bad header\n"); return 2; }
    long n = (na < nb ? na : nb);
    long frames = 0, moved = 0, worst = 0, worst_at = -1;
    unsigned long long sum = 0;
    for (long off = ha; off + fa <= n; off += fa) {
        ++frames;
        for (long i = 0; i < fa; ++i) {
            int d = (int)a[off + i] - (int)b[off + i];
            if (d < 0) d = -d;
            if (d) { ++moved; sum += (unsigned long long)d; if (d > worst) { worst = d; worst_at = off + i; } }
        }
    }
    double px = (double)frames * (double)fa;
    printf("frames %ld  bytes/frame %ld  compared %.0f values\n", frames, fa, px);
    printf("moved %ld (%.3f%% of values)  mean abs diff %.5f  worst %ld at %ld\n",
           moved, px > 0 ? 100.0 * (double)moved / px : 0.0,
           moved ? (double)sum / px : 0.0, worst, worst_at);
    printf("identical: %s\n", moved == 0 ? "yes" : "no");
    free(a); free(b);
    return moved ? 1 : 0;
}
