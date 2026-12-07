/* wu_flicker — temporal-defect measure (GAPS section H, from @Jimosax 2129794309516075152:
   per-frame review misses flashing/jitter/drift; his fix was camera-motion-cancelled frame
   differencing, flashing area 5% -> 1.4%).
   For each consecutive pair: find the integer translation that best aligns frame n+1 to frame n
   (SAD search on a stride-4 grid), then report the FLASHING AREA: fraction of overlapping
   pixels whose luma changed by more than the threshold. Genuine subject motion counts too —
   this is a gate for STATIC segments (locked dialogue shots), where any flashing is a defect
   (aliasing shimmer, light/rig jitter, z-fighting crawl), not a verdict on moving shots.
   Exit 1 if mean flashing exceeds --limit (percent) or any pair exceeds max(3x limit, 8%).
   --selftest: re-measures with alternating-frame brightness injected; PASS = detected. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define MAXF 512
#define FLASH_THRESH 28
/* y4m chroma tags as integers: token match and plane sizing must agree. */
#define WF_C420 420
#define WF_C422 422
#define WF_C444 444

static uint8_t *g_frames[MAXF];
static int g_w, g_h, g_nf;

static int load_y4m(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "wu_flicker: cannot open %s\n", path); return 2; }
    char hdr[512];
    if (!fgets(hdr, sizeof hdr, f) || strncmp(hdr, "YUV4MPEG2", 9)) {
        fprintf(stderr, "wu_flicker: not a y4m stream\n");
        fclose(f);
        return 2;
    }
    int chroma = WF_C420;
    char *save = NULL;
    for (char *tok = strtok_r(hdr, " \n", &save); tok; tok = strtok_r(NULL, " \n", &save)) {
        if (tok[0] == 'W') g_w = atoi(tok + 1);
        else if (tok[0] == 'H') g_h = atoi(tok + 1);
        else if (!strncmp(tok, "C444", sizeof "C444" - 1)) chroma = WF_C444;
        else if (!strncmp(tok, "C422", sizeof "C422" - 1)) chroma = WF_C422;
        else if (!strncmp(tok, "C420", sizeof "C420" - 1)) chroma = WF_C420;
    }
    if (g_w <= 0 || g_h <= 0) { fclose(f); return 2; }
    size_t ysz = (size_t)g_w * (size_t)g_h;
    size_t csz = chroma == WF_C444 ? ysz : chroma == WF_C422 ? ysz / 2 : ysz / 4;
    size_t fsz = ysz + 2 * csz;
    uint8_t *buf = malloc(fsz ? fsz : 1);
    char line[256];
    g_nf = 0;
    while (g_nf < MAXF && fgets(line, sizeof line, f)) {
        if (strncmp(line, "FRAME", 5)) break;
        if (fread(buf, 1, fsz, f) != fsz) break;
        g_frames[g_nf] = malloc(ysz);
        memcpy(g_frames[g_nf], buf, ysz);
        ++g_nf;
    }
    free(buf);
    fclose(f);
    return g_nf >= 2 ? 0 : 2;
}

static int sad_at(const uint8_t *a, const uint8_t *b, int dx, int dy)
{
    long sad = 0;
    int x0 = dx < 0 ? -dx : 0, x1 = dx > 0 ? g_w - dx : g_w;
    int y0 = dy < 0 ? -dy : 0, y1 = dy > 0 ? g_h - dy : g_h;
    for (int y = y0; y < y1; y += 4)
        for (int x = x0; x < x1; x += 4) {
            int d = (int)a[(size_t)y * (size_t)g_w + (size_t)x] - (int)b[(size_t)(y + dy) * (size_t)g_w + (size_t)(x + dx)];
            sad += d < 0 ? -d : d;
        }
    return sad > 2000000000L ? 2000000000 : (int)sad;
}

static double pair_flash(const uint8_t *a, const uint8_t *b, int *odx, int *ody)
{
    int best = 0x7fffffff, bx = 0, by = 0;
    for (int dy = -12; dy <= 12; dy += 2)
        for (int dx = -12; dx <= 12; dx += 2) {
            int s = sad_at(a, b, dx, dy);
            if (s < best) { best = s; bx = dx; by = dy; }
        }
    /* refine +-1 around the coarse winner */
    for (int dy = by - 1; dy <= by + 1; ++dy)
        for (int dx = bx - 1; dx <= bx + 1; ++dx) {
            int s = sad_at(a, b, dx, dy);
            if (s < best) { best = s; bx = dx; by = dy; }
        }
    *odx = bx; *ody = by;
    int x0 = bx < 0 ? -bx : 0, x1 = bx > 0 ? g_w - bx : g_w;
    int y0 = by < 0 ? -by : 0, y1 = by > 0 ? g_h - by : g_h;
    long flash = 0, tot = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            int d = (int)a[(size_t)y * (size_t)g_w + (size_t)x] - (int)b[(size_t)(y + by) * (size_t)g_w + (size_t)(x + bx)];
            if (d < 0) d = -d;
            if (d > FLASH_THRESH) ++flash;
            ++tot;
        }
    return tot ? 100.0 * (double)flash / (double)tot : 0.0;
}

static int analyse(double limit, int verbose)
{
    double sum = 0.0, worst = 0.0;
    int wi = -1;
    for (int i = 0; i + 1 < g_nf; ++i) {
        int dx, dy;
        double fl = pair_flash(g_frames[i], g_frames[i + 1], &dx, &dy);
        sum += fl;
        if (fl > worst) { worst = fl; wi = i; }
        if (verbose) printf("pair %d flash %.3f%% shift %d,%d\n", i, fl, dx, dy);
    }
    double mean = sum / (double)(g_nf - 1);
    double pair_lim = limit * 3.0;
    if (pair_lim < 8.0) pair_lim = 8.0;
    int fail = mean > limit || worst > pair_lim;
    printf("flicker: %d frames %dx%d mean %.3f%% worst %.3f%% (pair %d) limit %.2f%% -> %s\n",
           g_nf, g_w, g_h, mean, worst, wi, limit, fail ? "FAIL" : "PASS");
    return fail ? 1 : 0;
}

int main(int argc, char **argv)
{
    double limit = 2.0;
    int selftest = 0, verbose = 0, opening = 0;
    const char *path = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], "--limit=", 8)) limit = atof(argv[i] + 8);
        else if (!strcmp(argv[i], "--selftest")) selftest = 1;
        else if (!strcmp(argv[i], "--report")) verbose = 1;
        else if (!strcmp(argv[i], "--opening")) opening = 1;
        else path = argv[i];
    }
    if (!path) { fprintf(stderr, "usage: wu_flicker [--limit=PCT] [--report] [--selftest] [--opening] clip.y4m\n"); return 2; }
    int rc = load_y4m(path);
    if (rc) return rc;
    if (opening) {
        /* DESCRIPTIVE ONLY (GAPS H): raw changed-area in the first second vs the second.
           No camera alignment and NO verdict — the article's liked films moved ~5x more in
           their first second; this prints the number so a human can look. Always exit 0. */
        for (int sec = 0; sec < 2; ++sec) {
            int p0 = sec * 24, p1 = (sec + 1) * 24;
            if (p0 + 1 >= g_nf) break;
            if (p1 > g_nf - 1) p1 = g_nf - 1;
            double sum = 0.0;
            size_t ysz = (size_t)g_w * (size_t)g_h;
            for (int i = p0; i < p1; ++i) {
                long ch = 0;
                for (size_t k = 0; k < ysz; ++k) {
                    int d = (int)g_frames[i][k] - (int)g_frames[i + 1][k];
                    if (d < 0) d = -d;
                    if (d > FLASH_THRESH) ++ch;
                }
                sum += 100.0 * (double)ch / (double)ysz;
            }
            printf("opening second %d: changed-area mean %.3f%% over %d pairs (descriptive, no verdict)\n",
                   sec + 1, sum / (double)(p1 - p0), p1 - p0);
        }
        return 0;
    }
    if (selftest) {
        /* inject alternating-frame brightness (+/-35 luma on odd frames): must be caught */
        size_t ysz = (size_t)g_w * (size_t)g_h;
        for (int i = 1; i < g_nf; i += 2)
            for (size_t k = 0; k < ysz; ++k) {
                int v = (int)g_frames[i][k] + 35;
                g_frames[i][k] = (uint8_t)(v > 255 ? 255 : v);
            }
        double sum = 0.0;
        for (int i = 0; i + 1 < g_nf; ++i) { int dx, dy; sum += pair_flash(g_frames[i], g_frames[i + 1], &dx, &dy); }
        double mean = sum / (double)(g_nf - 1);
        printf("flicker selftest: injected mean %.3f%% (limit %.2f%%) -> %s\n", mean, limit,
               mean > limit ? "PASS (detected)" : "FAIL (missed)");
        return mean > limit ? 0 : 1;
    }
    return analyse(limit, verbose);
}
