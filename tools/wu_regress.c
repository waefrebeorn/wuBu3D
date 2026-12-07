/* wu_regress -- the gate the last strand needed and did not have.
 *
 * DESIGN, FROM THE RESEARCH AND AGAINST THE OBVIOUS CHOICE: perceptual hashes (dHash, aHash, pHash) are built to be
 * TOLERANT - the measurements show dHash still matching after JPEG-40, a 50% resize and a brightness change, because its
 * whole job is finding duplicates. A regression gate needs the opposite: it must notice that one shoe moved two pixels.
 * So there are two numbers per frame. The GATE is an exact 64-bit FNV-1a over the frame's own bytes; any change at all
 * breaks it, and the same render twice must produce the same value or the renderer is not deterministic. The DESCRIPTOR
 * is a dHash, kept only to say how far the picture moved when the gate does break - small distance means a subtle change,
 * large means the frame is somewhere else.
 *
 * Also: the earlier strands trusted a binary that had not been rebuilt. This tool cannot fix that, but a baseline file it
 * writes carries the frame count and the dimensions, so a render at the wrong resolution fails loudly instead of quietly
 * differing everywhere.
 *
 * GATE MODE, given a baseline (this tool's own printed output, approved and checked in): every frame's exact hash must
 * match the baseline's, dimensions and frame count included. Exit 1 on any mismatch, 2 on usage/IO. The dHash distance
 * is reported on a failing frame and never passes one the exact hash failed - tolerance is a report, not a verdict.
 * Without a baseline argument the tool only prints, which is how a baseline is made: wu_regress clip.y4m > base.txt
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* y4m chroma tags as integers: token match and plane sizing must agree. */
#define WR_C420 420
#define WR_C422 422
#define WR_C444 444

static uint64_t fnv1a(const uint8_t *p, size_t n)
{
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 1099511628211ull; }
    return h;
}

/* 9x8 box downsample of the luma plane, then compare neighbouring columns: the classic difference hash. */
static uint64_t dhash(const uint8_t *Y, int w, int h)
{
    float cell[8][9];
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 9; ++c) {
            int x0 = c * w / 9, x1 = (c + 1) * w / 9, y0 = r * h / 8, y1 = (r + 1) * h / 8;
            if (x1 <= x0) x1 = x0 + 1;
            if (y1 <= y0) y1 = y0 + 1;
            double s = 0.0; int n = 0;
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x) { s += Y[y * w + x]; ++n; }
            cell[r][c] = n ? (float)(s / n) : 0.0f;
        }
    uint64_t bits = 0; int b = 0;
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 8; ++c) {
            if (cell[r][c] > cell[r][c + 1]) bits |= (1ull << b);
            ++b;
        }
    return bits;
}

static int popcount64(uint64_t x)
{
    int n = 0;
    while (x) { x &= x - 1; ++n; }
    return n;
}

typedef struct { unsigned long long exact, dhash; } BaseFrame;

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: wu_regress <file.y4m> [baseline.txt]\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "wu_regress: cannot open %s\n", argv[1]); return 2; }
    char line[256];
    if (!fgets(line, sizeof line, f) || strncmp(line, "YUV4MPEG2", 9) != 0) { fprintf(stderr, "not a y4m\n"); return 2; }
    int w = 0, h = 0;
    for (char *p = line; *p; ++p) {
        if (p[0] == 'W') w = atoi(p + 1);
        if (p[0] == 'H') h = atoi(p + 1);
    }
    if (w <= 0 || h <= 0) { fprintf(stderr, "no dimensions\n"); return 2; }
    /* THE CHROMA TAG DECIDES THE FRAME SIZE, and assuming 4:2:0 read exactly one frame before losing sync - this renderer
       writes C444, three full planes, so every byte after the first frame was misaligned. A reader that assumes a layout
       is a reader that reports "1 frame" for a six-frame clip and looks like it worked.
       The tag is read as a TOKEN, not wherever a 'C' occurs (XYSCSS=444 carries a C too), and 422 and 420 are sized
       separately: the first version folded both into one divisor and sized a 420 stream at half, so every frame after
       the first was read offset by half a frame. Absent tag means 420, per the y4m header spec. Chroma plane sizes
       assume even dimensions, which 422/420 streams require anyway. */
    int chroma = WR_C420;
    char *save = NULL;
    for (char *tok = strtok_r(line, " \n", &save); tok; tok = strtok_r(NULL, " \n", &save)) {
        if (tok[0] != 'C') continue;
        if (!strncmp(tok, "C444", sizeof "C444" - 1)) chroma = WR_C444;
        else if (!strncmp(tok, "C422", sizeof "C422" - 1)) chroma = WR_C422;
        else if (!strncmp(tok, "C420", sizeof "C420" - 1)) chroma = WR_C420;
    }
    size_t ysz = (size_t)w * h;
    size_t csz = (chroma == WR_C444) ? ysz : (chroma == WR_C422) ? ysz / 2 : ysz / 4;
    size_t fsz = ysz + 2 * csz;

    int compare = argc > 2;
    BaseFrame *base = NULL;
    size_t nb = 0;
    if (compare) {
        FILE *bf = fopen(argv[2], "r");
        if (!bf) { fprintf(stderr, "wu_regress: cannot open baseline %s\n", argv[2]); return 2; }
        char bl[256];
        size_t cap = 0;
        int bw = 0, bh = 0;
        while (fgets(bl, sizeof bl, bf)) {
            int bx, by, idx;
            unsigned long long ex, dh;
            if (sscanf(bl, "# wu_regress %dx%d", &bx, &by) == 2) { bw = bx; bh = by; }
            else if (sscanf(bl, "%d exact %llx dhash %llx", &idx, &ex, &dh) == 3) {
                if ((size_t)idx >= cap) {
                    cap = cap ? cap * 2 : 64;
                    base = realloc(base, cap * sizeof *base);
                    if (!base) { fprintf(stderr, "wu_regress: out of memory\n"); return 2; }
                }
                base[idx].exact = ex;
                base[idx].dhash = dh;
                if ((size_t)idx + 1 > nb) nb = (size_t)idx + 1;
            }
        }
        fclose(bf);
        if (!bw || !base) { fprintf(stderr, "wu_regress: baseline %s has no dimensions or frames\n", argv[2]); return 2; }
        if (bw != w || bh != h) {
            printf("FAIL dimensions %dx%d, baseline %dx%d\n", w, h, bw, bh);
            free(base);
            return 1;
        }
    }

    uint8_t *frame = malloc(fsz);
    if (!frame) return 2;
    if (!compare) printf("# wu_regress %dx%d\n", w, h);
    int n = 0, fail = 0;
    while (fgets(line, sizeof line, f) && strncmp(line, "FRAME", 5) == 0) {
        if (fread(frame, 1, fsz, f) != fsz) break;
        uint64_t ex = fnv1a(frame, fsz), dh = dhash(frame, w, h);
        if (!compare) {
            printf("%03d exact %016llx dhash %016llx\n", n,
                   (unsigned long long)ex, (unsigned long long)dh);
        } else if ((size_t)n >= nb) {
            printf("FAIL frame %03d: baseline has only %zu frames\n", n, nb);
            fail = 1;
        } else if (ex != base[n].exact) {
            printf("FAIL frame %03d exact %016llx baseline %016llx dhash-distance %d/64\n", n,
                   (unsigned long long)ex, base[n].exact,
                   popcount64(dh ^ base[n].dhash));
            fail = 1;
        }
        ++n;
    }
    free(frame); fclose(f);
    if (!compare) {
        printf("# frames %d\n", n);
        return 0;
    }
    if (!fail && (size_t)n != nb) {
        printf("FAIL frame count %d, baseline %zu\n", n, nb);
        fail = 1;
    }
    if (fail) printf("regress: FAIL %d frames %dx%d against %s\n", n, w, h, argv[2]);
    else printf("regress: PASS %d frames %dx%d exact-match %s\n", n, w, h, argv[2]);
    free(base);
    return fail ? 1 : 0;
}
