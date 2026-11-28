/* exr_probe — read a multi-pass EXR back through the engine and report what is actually in it.
 *
 * A writer with no reader is a claim, not a fact: `film_cut --exr=N` now exports beauty + Z + normals for a frame and
 * the only honest way to say the export worked is to read the file with an independent path and check the numbers —
 * then write the beauty plane out as a PPM so the picture can be looked at, because a number can pass while the image is
 * wrong.
 *
 * Usage: exr_probe <file.exr> [out.ppm]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/wu_exr.h"

int main(int argc, char **argv)
{
    if (argc < 2) { printf("usage: exr_probe <file.exr> [out.ppm]\n"); return 2; }
    int w = 0, h = 0;
    /* dimensions first: the engine's reader needs buffers, and asking it for size is not part of its contract, so this
       probe peeks at the header itself rather than guessing 540x960. */
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) { printf("cannot open %s\n", argv[1]); return 1; }
    unsigned char hdr[8];
    if (fread(hdr, 1, 8, fp) != 8 || hdr[0] != 0x76 || hdr[1] != 0x2f || hdr[2] != 0x31 || hdr[3] != 0x01) {
        printf("not an EXR (bad magic)\n"); return 1;
    }
    /* scan the attribute list for dataWindow width/height — four ints, little-endian, after the name "dataWindow" */
    long pos = 8;
    while (1) {
        fseek(fp, pos, SEEK_SET);
        char name[256]; int n = 0; int c;
        while ((c = fgetc(fp)) > 0 && n < 255) name[n++] = (char)c;
        name[n] = 0;
        if (c != 0) { printf("truncated header\n"); return 1; }
        if (n == 0) break;                      /* empty name ends the attribute list */
        int typeend = 0; char type[256]; int tn = 0;
        while ((c = fgetc(fp)) > 0 && tn < 255) type[tn++] = (char)c;
        type[tn] = 0; typeend = tn;
        long size_pos = ftell(fp);
        unsigned int sz = 0;
        unsigned char b4[4];
        if (fread(b4, 1, 4, fp) != 4) break;
        sz = (unsigned)b4[0] | ((unsigned)b4[1] << 8) | ((unsigned)b4[2] << 16) | ((unsigned)b4[3] << 24);
        if (!strcmp(name, "dataWindow") && sz == 16) {
            unsigned char dw[16];
            if (fread(dw, 1, 16, fp) != 16) break;
            int x0 = (int)((unsigned)dw[0] | ((unsigned)dw[1] << 8) | ((unsigned)dw[2] << 16) | ((unsigned)dw[3] << 24));
            int y0 = (int)((unsigned)dw[4] | ((unsigned)dw[5] << 8) | ((unsigned)dw[6] << 16) | ((unsigned)dw[7] << 24));
            int x1 = (int)((unsigned)dw[8] | ((unsigned)dw[9] << 8) | ((unsigned)dw[10] << 16) | ((unsigned)dw[11] << 24));
            int y1 = (int)((unsigned)dw[12] | ((unsigned)dw[13] << 8) | ((unsigned)dw[14] << 16) | ((unsigned)dw[15] << 24));
            w = x1 - x0 + 1;
            h = y1 - y0 + 1;
            break;
        }
        pos = size_pos + 4 + (long)sz;
    }
    fclose(fp);
    if (w <= 0 || h <= 0) { printf("no dataWindow\n"); return 1; }

    size_t n = (size_t)w * h;
    float *rgb = malloc(n * 3 * sizeof(float));
    float *z = malloc(n * sizeof(float));
    float *nrm = malloc(n * 3 * sizeof(float));
    if (!rgb || !z || !nrm) { printf("out of memory\n"); return 1; }

    int rw = 0, rh = 0;
    if (exr_read(argv[1], rgb, z, nrm, &rw, &rh) != 0) { printf("exr_read failed\n"); return 1; }

    double zmin = 1e30, zmax = -1e30;
    long zfinite = 0, zzero = 0;
    for (size_t i = 0; i < n; ++i) {
        if (!isfinite(z[i])) continue;
        if (z[i] > 0.0f) { if (z[i] < zmin) zmin = z[i]; if (z[i] > zmax) zmax = z[i]; zfinite++; }
        else zzero++;
    }
    /* distinct normal directions, quantised: a flat frame of "no normals" collapses to one bucket */
    int nb[4096]; memset(nb, 0, sizeof nb);
    long ncount = 0;
    for (size_t i = 0; i < n; ++i) {
        float x = nrm[i * 3], y = nrm[i * 3 + 1], zz = nrm[i * 3 + 2];
        if (x == 0.0f && y == 0.0f && zz == 0.0f) continue;
        int qx = (int)((x * 0.5f + 0.5f) * 15.99f), qy = (int)((y * 0.5f + 0.5f) * 15.99f);
        int idx = (qx * 16 + qy) & 4095;
        nb[idx]++;
        ncount++;
    }
    int buckets = 0;
    for (int i = 0; i < 4096; ++i) if (nb[i]) buckets++;

    double sum = 0.0;
    for (size_t i = 0; i < n * 3; ++i) sum += rgb[i];

    printf("exr_probe %s\n", argv[1]);
    printf("  size %dx%d (%d reported by the reader)\n", w, h, rw);
    printf("  Z    %ld pixels with depth, min %.3f max %.3f | %ld pixels at 0 (background)\n",
           zfinite, zmin, zmax, zzero);
    printf("  N    %ld pixels with a normal, %d distinct quantised directions\n", ncount, buckets);
    printf("  B    mean %.4f over %zu samples\n", sum / (double)(n * 3), n * 3);

    if (argc > 2) {
        FILE *o = fopen(argv[2], "wb");
        if (!o) { printf("cannot write %s\n", argv[2]); return 1; }
        fprintf(o, "P6\n%d %d\n255\n", w, h);
        for (size_t i = 0; i < n * 3; ++i) {
            float v = rgb[i];
            if (!(v > 0.0f)) v = 0.0f;
            if (v > 1.0f) v = 1.0f;
            fputc((int)(v * 255.0f + 0.5f), o);
        }
        fclose(o);
        printf("  wrote %s\n", argv[2]);
    }
    free(rgb); free(z); free(nrm);
    return 0;
}
