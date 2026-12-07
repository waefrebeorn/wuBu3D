#include "wu_iout.h"

/* Return codes and the 16-bit range (values unchanged). Write "65535" in the header stays a string literal. */
#define PPM16_ERR_ARG   (-1)
#define PPM16_ERR_OPEN  (-2)
#define PPM16_ERR_HDR   (-3) /* header write failed / wrong shape or 8-bit variant */
#define PPM16_ERR_ALLOC (-4)
#define PPM16_ERR_IO    (-5) /* short row/body write or read */
#define PPM16_ERR_CLOSE (-6)
#define PPM16_MAXV      65535
#define PPM16_MAXVF     65535.0f
#define PPM16_NLEVELS   (PPM16_MAXV + 1)
#define IOUT_CH         3 /* RGB stride in the PPM16 I/O passes */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static uint16_t encode16(float e)
{
    /* Already display-referred: `shade_pixel` returns sRGB-encoded 0..255 and `to8` only clamps it. No transfer
       function here, on purpose. */
    if (!(e > 0.0f)) e = 0.0f;                 /* also catches NaN: !(NaN > 0) is true */
    if (e > 1.0f) e = 1.0f;
    return (uint16_t)(e * PPM16_MAXVF + 0.5f);
}

int ppm16_write(const char *path, const float *enc01, int w, int h)
{
    if (!path || !enc01 || w < 1 || h < 1) return PPM16_ERR_ARG;
    FILE *fp = fopen(path, "wb");
    if (!fp) return PPM16_ERR_OPEN;
    if (fprintf(fp, "P6\n%d %d\n65535\n", w, h) < 0 || ferror(fp)) { fclose(fp); return PPM16_ERR_HDR; }

    size_t n = (size_t)w * h * IOUT_CH;
    unsigned char *row = (unsigned char *)malloc(n / 3 * 6);   /* one scanline of big-endian pairs */
    if (!row) { fclose(fp); return PPM16_ERR_ALLOC; }

    int rc = 0;
    for (int y = 0; y < h && rc == 0; ++y) {
        const float *src = enc01 + (size_t)y * w * IOUT_CH;
        for (int i = 0; i < w * IOUT_CH; ++i) {
            uint16_t v = encode16(src[i]);
            row[i * 2] = (unsigned char)(v >> 8);
            row[i * 2 + 1] = (unsigned char)(v & 0xFF);
        }
        if (fwrite(row, 1, (size_t)w * 6, fp) != (size_t)w * 6) rc = PPM16_ERR_IO;
    }
    free(row);
    if (fclose(fp) != 0 && rc == 0) rc = PPM16_ERR_CLOSE;
    return rc;
}

int ppm16_read(const char *path, uint16_t *out, int w, int h)
{
    if (!path || !out || w < 1 || h < 1) return PPM16_ERR_ARG;
    FILE *fp = fopen(path, "rb");
    if (!fp) return PPM16_ERR_OPEN;

    char magic[3] = {0};
    int rw = 0, rh = 0, maxv = 0;
    if (fscanf(fp, "%2s %d %d %d", magic, &rw, &rh, &maxv) != 4 ||
        strcmp(magic, "P6") != 0 || rw != w || rh != h || maxv != PPM16_MAXV) {
        fclose(fp);
        return PPM16_ERR_HDR;                              /* wrong shape or the 8-bit variant: not a 16-bit PPM */
    }
    if (fgetc(fp) == EOF) { fclose(fp); return PPM16_ERR_HDR; }   /* single whitespace after maxval */

    size_t n = (size_t)w * h * IOUT_CH;
    unsigned char *buf = (unsigned char *)malloc(n * 2);
    if (!buf) { fclose(fp); return PPM16_ERR_ALLOC; }
    if (fread(buf, 1, n * 2, fp) != n * 2) { free(buf); fclose(fp); return PPM16_ERR_IO; }
    fclose(fp);

    for (size_t i = 0; i < n; ++i) out[i] = (uint16_t)((buf[i * 2] << 8) | buf[i * 2 + 1]);
    free(buf);
    return 0;
}

int ppm16_levels(const uint16_t *px, int w, int h)
{
    if (!px || w < 1 || h < 1) return PPM16_ERR_ARG;
    unsigned char seen[PPM16_NLEVELS];
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < w * h; ++i) seen[px[(size_t)i * IOUT_CH]] = 1;
    int n = 0;
    for (int v = 0; v < PPM16_NLEVELS; ++v) n += seen[v];
    return n;
}
