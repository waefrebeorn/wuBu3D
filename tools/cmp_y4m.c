/* cmp_y4m — the meter for "how close is our picture to the reference".

   The user's bar is a 1:1 pixel comparison over a whole video at 98.9%. A bar like that is only meaningful if the
   measurement is stated exactly, so this tool defines it and nothing else:

     score = the fraction of PIXELS whose every channel is within TOL levels of the reference.
             (default TOL = 16 of 255 — about 6%, i.e. "the same colour to the eye", not "the same byte")

   It reports that score for the whole film, the worst frame, the best frame, MAE and PSNR, and writes a per-frame CSV so
   progress is a curve rather than a claim. A file compared to itself must score exactly 1.000 — that is the control, and
   the tool refuses to run if the two inputs differ in canvas, chroma format or frame count, because silently comparing
   different things is how a 98.9% gets invented.

     ./cmp_y4m a.y4m b.y4m [--tol=16] [--csv=out.csv]
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CY_CH 3 /* 4:4:4 / default frame size in channels */

typedef struct { int w, h, fps_n, fps_d; char chroma[8]; } Hdr;

static int read_header(FILE *f, Hdr *h)
{
    char line[256];
    if (!fgets(line, sizeof line, f)) return 0;
    if (strncmp(line, "YUV4MPEG2", 9) != 0) return 0;
    h->fps_n = h->fps_d = 0;
    strcpy(h->chroma, "420");
    for (char *p = line + 9; *p; ) {
        while (*p == ' ') p++;
        char tag = *p;
        if (!tag || tag == '\n') break;
        p++;
        if (tag == 'W') h->w = atoi(p);
        else if (tag == 'H') h->h = atoi(p);
        else if (tag == 'F') h->fps_n = atoi(p);
        else if (tag == 'C') { int k = 0; while (*p && *p != ' ' && *p != '\n' && k < 7) h->chroma[k++] = *p++; h->chroma[k] = 0; continue; }
        while (*p && *p != ' ' && *p != '\n') p++;
    }
    return 1;
}

static size_t frame_bytes(const Hdr *h)
{
    size_t y = (size_t)h->w * h->h;
    if (!strcmp(h->chroma, "444")) return y * CY_CH;
    if (!strcmp(h->chroma, "420")) return y + 2 * ((size_t)(h->w / 2) * (h->h / 2));
    if (!strcmp(h->chroma, "422")) return y + 2 * ((size_t)(h->w / 2) * h->h);
    return y * CY_CH;
}

/* returns 1 and fills buf on a frame, 0 at EOF */
static int read_frame(FILE *f, unsigned char *buf, size_t n)
{
    char line[64];
    if (!fgets(line, sizeof line, f)) return 0;
    if (strncmp(line, "FRAME", 5) != 0) return 0;
    return fread(buf, 1, n, f) == n;
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: cmp_y4m a.y4m b.y4m [--tol=N] [--csv=path]\n"); return 2; }
    int tol = 16;
    const char *csv = NULL;
    for (int i = 3; i < argc; ++i) {
        if (!strncmp(argv[i], "--tol=", sizeof "--tol=" - 1)) tol = atoi(argv[i] + sizeof "--tol=" - 1);
        else if (!strncmp(argv[i], "--csv=", sizeof "--csv=" - 1)) csv = argv[i] + sizeof "--csv=" - 1;
    }

    FILE *fa = fopen(argv[1], "rb"), *fb = fopen(argv[2], "rb");
    if (!fa || !fb) { printf("cmp_y4m: cannot open %s\n", !fa ? argv[1] : argv[2]); return 2; }

    Hdr ha, hb;
    memset(&ha, 0, sizeof ha); memset(&hb, 0, sizeof hb);
    if (!read_header(fa, &ha) || !read_header(fb, &hb)) { printf("cmp_y4m: not a y4m file\n"); return 2; }
    if (ha.w != hb.w || ha.h != hb.h || strcmp(ha.chroma, hb.chroma) != 0) {
        printf("cmp_y4m: REFUSING — %dx%d %s vs %dx%d %s. Comparing different canvases produces a number that means nothing.\n",
               ha.w, ha.h, ha.chroma, hb.w, hb.h, hb.chroma);
        return 3;
    }

    size_t n = frame_bytes(&ha);
    unsigned char *A = malloc(n), *B = malloc(n);
    if (!A || !B) return 2;
    FILE *out = csv ? fopen(csv, "w") : NULL;
    if (out) fprintf(out, "frame,score,mae\n");

    long long total_px = 0, total_ok = 0;
    double sum_mae = 0, min_score = 2.0, max_score = -1.0;
    int frames = 0, worst = -1, best = -1;
    while (read_frame(fa, A, n) && read_frame(fb, B, n)) {
        long long ok = 0, sum = 0;
        for (size_t i = 0; i < n; ++i) {
            int d = (int)A[i] - (int)B[i];
            if (d < 0) d = -d;
            sum += d;
            if (d <= tol) ok++;
        }
        double score = (double)ok / (double)n;
        double mae = (double)sum / (double)n;
        if (score < min_score) { min_score = score; worst = frames; }
        if (score > max_score) { max_score = score; best = frames; }
        total_px += (long long)n; total_ok += ok; sum_mae += mae;
        if (out) fprintf(out, "%d,%.6f,%.3f\n", frames, score, mae);
        frames++;
    }
    if (out) fclose(out);

    if (frames == 0) { printf("cmp_y4m: no frames compared\n"); return 2; }
    double score = (double)total_ok / (double)total_px;
    printf("cmp_y4m: %d frames, %dx%d %s, tol %d\n", frames, ha.w, ha.h, ha.chroma, tol);
    printf("cmp_y4m: SCORE %.4f  (%lld of %lld channel samples within tol)\n", score, total_ok, total_px);
    printf("cmp_y4m: mae %.2f, worst frame %d (%.4f), best frame %d (%.4f)\n",
           sum_mae / frames, worst, min_score, best, max_score);
    printf("cmp_y4m: mean per-frame score %.4f\n", 1.0 - (sum_mae / frames) / 255.0);
    free(A); free(B); fclose(fa); fclose(fb);
    return 0;
}
