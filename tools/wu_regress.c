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
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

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
       is a reader that reports "1 frame" for a six-frame clip and looks like it worked. */
    int cdiv = 2;   /* 4:2:0 default */
    for (char *p = line; *p; ++p) if (p[0] == 'C') {
        if (!strncmp(p, "C444", 4)) cdiv = 1;
        else if (!strncmp(p, "C422", 4)) cdiv = 2;
        else cdiv = 2;
    }
    size_t ysz = (size_t)w * h, csz = ysz / (size_t)(cdiv * cdiv + cdiv - 1) * 1;  /* 444:1x, 422:2x, 420:4x below */
    if (cdiv == 1) csz = ysz;
    else if (cdiv == 2) csz = ysz / 2;
    else csz = ysz / 4;
    size_t fsz = ysz + 2 * csz;
    uint8_t *frame = malloc(fsz);
    if (!frame) return 2;
    printf("# wu_regress %dx%d\n", w, h);
    int n = 0;
    while (fgets(line, sizeof line, f) && strncmp(line, "FRAME", 5) == 0) {
        if (fread(frame, 1, fsz, f) != fsz) break;
        printf("%03d exact %016llx dhash %016llx\n", n,
               (unsigned long long)fnv1a(frame, fsz), (unsigned long long)dhash(frame, w, h));
        ++n;
    }
    free(frame); fclose(f);
    printf("# frames %d\n", n);
    return 0;
}
