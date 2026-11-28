/* wu_exr implementation: a minimal uncompressed scanline writer, and the reader that checks it. */
#define _POSIX_C_SOURCE 200809L
#include "wu_exr.h"

typedef struct { uint8_t *p; size_t n, cap; } Buf;

static int put(Buf *b, const void *src, size_t n)
{
    if (b->n + n > b->cap) {
        size_t cap = b->cap ? b->cap : 1024;
        while (cap < b->n + n) cap *= 2;
        uint8_t *np = (uint8_t *)realloc(b->p, cap);
        if (!np) return -1;
        b->p = np;
        b->cap = cap;
    }
    memcpy(b->p + b->n, src, n);
    b->n += n;
    return 0;
}

static int put_str(Buf *b, const char *s) { return put(b, s, strlen(s) + 1); }

static int put_i32(Buf *b, int32_t v) { return put(b, &v, 4); }

/* float -> IEEE half, round to nearest even */
static uint16_t to_half(float f)
{
    union { float f; uint32_t u; } v;
    v.f = f;
    uint32_t sign = (v.u >> 16) & 0x8000u;
    int32_t exp = (int32_t)((v.u >> 23) & 0xFF) - 127 + 15;
    uint32_t mant = v.u & 0x7FFFFFu;
    if (((v.u >> 23) & 0xFF) == 0xFF) return (uint16_t)(sign | 0x7C00u);      /* inf/nan */
    if (exp >= 31) return (uint16_t)(sign | 0x7C00u);
    if (exp <= 0) {
        if (exp < -10) return (uint16_t)sign;
        mant |= 0x800000u;
        int shift = 14 - exp;
        uint32_t h = mant >> shift;
        if ((mant >> (shift - 1)) & 1) h++;
        return (uint16_t)(sign | h);
    }
    uint32_t h = ((uint32_t)exp << 10) | (mant >> 13);
    if (mant & 0x1000u) h++;                                                   /* round to nearest */
    return (uint16_t)(sign | h);
}

static float from_half(uint16_t h)
{
    uint32_t sign = (uint32_t)(h & 0x8000u) << 16;
    uint32_t exp = (h >> 10) & 0x1F;
    uint32_t mant = h & 0x3FFu;
    union { uint32_t u; float f; } v;
    if (exp == 0) {
        if (mant == 0) { v.u = sign; return v.f; }
        exp = 1;
        while (!(mant & 0x400u)) { mant <<= 1; exp--; }
        mant &= 0x3FFu;
        v.u = sign | ((exp + 127 - 15) << 23) | (mant << 13);
        return v.f;
    }
    if (exp == 31) { v.u = sign | 0x7F800000u | (mant << 13); return v.f; }
    v.u = sign | ((exp + 127 - 15) << 23) | (mant << 13);
    return v.f;
}

/* One channel description in a chlist: name, HALF, sampling 1:1. */
static int put_channel(Buf *b, const char *name)
{
    if (put_str(b, name) != 0) return -1;
    if (put_i32(b, 1) != 0) return -1;      /* pixelType: HALF */
    uint8_t linear = 0, pad[3] = {0, 0, 0};
    if (put(b, &linear, 1) != 0 || put(b, pad, 3) != 0) return -1;
    if (put_i32(b, 1) != 0 || put_i32(b, 1) != 0) return -1;
    return 0;
}

/* name -> value bytes attribute */
static int put_attr(Buf *b, const char *name, const char *type, const void *val, uint32_t len)
{
    if (put_str(b, name) != 0 || put_str(b, type) != 0) return -1;
    if (put_i32(b, (int32_t)len) != 0) return -1;
    return put(b, val, len);
}

typedef struct {
    const float *rgb, *z, *nrm;
    int w, h;
} Passes;

static int write_exr(const char *path, Passes p)
{
    if (!path || !p.rgb || p.w < 1 || p.h < 1) return -1;
    Buf b;
    memset(&b, 0, sizeof(b));

    int32_t magic = 0x01312f76;                       /* 0x76 0x2f 0x31 0x01 little endian */
    int32_t version = 2;
    if (put(&b, &magic, 4) != 0 || put(&b, &version, 4) != 0) { free(b.p); return -2; }

    /* chlist: B, G, NX, NY, NZ, R, Z — alphabetical, because readers assume it */
    Buf ch;
    memset(&ch, 0, sizeof(ch));
    put_channel(&ch, "B");
    put_channel(&ch, "G");
    if (p.nrm) { put_channel(&ch, "NX"); put_channel(&ch, "NY"); put_channel(&ch, "NZ"); }
    put_channel(&ch, "R");
    if (p.z) put_channel(&ch, "Z");
    uint8_t term = 0;
    put(&ch, &term, 1);
    if (put_attr(&b, "channels", "chlist", ch.p, (uint32_t)ch.n) != 0) { free(ch.p); free(b.p); return -2; }
    free(ch.p);

    uint8_t comp = 0;                                 /* NO_COMPRESSION */
    if (put_attr(&b, "compression", "compression", &comp, 1) != 0) { free(b.p); return -2; }

    int32_t box[4] = {0, 0, p.w - 1, p.h - 1};
    if (put_attr(&b, "dataWindow", "box2i", box, 16) != 0) { free(b.p); return -2; }
    if (put_attr(&b, "displayWindow", "box2i", box, 16) != 0) { free(b.p); return -2; }

    uint8_t line_order = 0;                           /* INCREASING_Y */
    if (put_attr(&b, "lineOrder", "lineOrder", &line_order, 1) != 0) { free(b.p); return -2; }
    float par = 1.0f;
    if (put_attr(&b, "pixelAspectRatio", "float", &par, 4) != 0) { free(b.p); return -2; }
    float swc[2] = {0.0f, 0.0f};
    if (put_attr(&b, "screenWindowCenter", "v2f", swc, 8) != 0) { free(b.p); return -2; }
    float sww = 1.0f;
    if (put_attr(&b, "screenWindowWidth", "float", &sww, 4) != 0) { free(b.p); return -2; }

    term = 0;                                          /* end of header */
    if (put(&b, &term, 1) != 0) { free(b.p); return -2; }

    /* scanlines, uncompressed: y, size, then each channel in chlist order */
    int nch = 3 + (p.nrm ? 3 : 0) + (p.z ? 1 : 0);
    int32_t line_bytes = p.w * 2 * nch;
    for (int y = 0; y < p.h; ++y) {
        put_i32(&b, y);
        put_i32(&b, line_bytes);
        for (int pass = 0; pass < nch; ++pass) {
            for (int x = 0; x < p.w; ++x) {
                int i = y * p.w + x;
                float v = 0.0f;
                /* chlist order: B, G, [NX, NY, NZ], R, [Z] */
                if (pass == 0) v = p.rgb[i * 3 + 2];
                else if (pass == 1) v = p.rgb[i * 3 + 1];
                else if (p.nrm && pass >= 2 && pass <= 4) v = p.nrm[i * 3 + (pass - 2)];
                else if (pass == (p.nrm ? 5 : 2)) v = p.rgb[i * 3];
                else v = p.z[i];
                uint16_t hv = to_half(v);
                put(&b, &hv, 2);
            }
        }
    }

    FILE *f = fopen(path, "wb");
    if (!f) { free(b.p); return -3; }
    size_t wrote = fwrite(b.p, 1, b.n, f);
    fclose(f);
    free(b.p);
    return wrote == b.n ? 0 : -4;
}

int exr_write_rgb(const char *path, const float *rgb, int w, int h)
{
    Passes p = {rgb, NULL, NULL, w, h};
    return write_exr(path, p);
}

int exr_write_rgb_z(const char *path, const float *rgb, const float *z, int w, int h)
{
    Passes p = {rgb, z, NULL, w, h};
    return write_exr(path, p);
}

int exr_write_passes(const char *path, const float *rgb, const float *z, const float *nrm, int w, int h)
{
    Passes p = {rgb, z, nrm, w, h};
    return write_exr(path, p);
}

/* ---------------------------------------------------------------- reader */

static int32_t rd_i32(const uint8_t *d) { int32_t v; memcpy(&v, d, 4); return v; }

static const char *rd_str(const uint8_t *d, size_t n, size_t *off)
{
    size_t start = *off;
    while (*off < n && d[*off]) (*off)++;
    if (*off >= n) return NULL;
    const char *s = (const char *)d + start;
    (*off)++;                                          /* skip the NUL */
    return s;
}

int exr_read(const char *path, float *rgb, float *z, float *nrm, int *w, int *h)
{
    if (!path) return -1;
    FILE *f = fopen(path, "rb");
    if (!f) return -2;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 16) { fclose(f); return -3; }
    uint8_t *d = (uint8_t *)malloc((size_t)sz);
    if (!d) { fclose(f); return -2; }
    if (fread(d, 1, (size_t)sz, f) != (size_t)sz) { free(d); fclose(f); return -3; }
    fclose(f);

    if (rd_i32(d) != 0x01312f76) { free(d); return -4; }        /* not an EXR */

    size_t off = 8;
    int width = 0, height = 0, nch = 0;
    char names[8][3];
    int have_z = 0, have_nrm = 0;
    while (off < (size_t)sz && d[off]) {
        const char *name = rd_str(d, (size_t)sz, &off);
        const char *type = rd_str(d, (size_t)sz, &off);
        if (!name || !type || off + 4 > (size_t)sz) { free(d); return -5; }
        int32_t len = rd_i32(d + off);
        off += 4;
        if (off + (size_t)len > (size_t)sz) { free(d); return -5; }
        const uint8_t *val = d + off;
        if (strcmp(name, "dataWindow") == 0 && len >= 16) {
            width = rd_i32(val + 8) + 1;
            height = rd_i32(val + 12) + 1;
        } else if (strcmp(name, "channels") == 0) {
            size_t co = 0;
            while (co < (size_t)len && val[co]) {
                size_t no = co;
                while (no < (size_t)len && val[no]) no++;
                if (nch < 8) {
                    names[nch][0] = (char)val[co];
                    names[nch][1] = (char)(no - co > 1 ? val[co + 1] : 0);
                    names[nch][2] = 0;
                    if (strcmp(names[nch], "Z") == 0) have_z = 1;
                    if (strcmp(names[nch], "NX") == 0) have_nrm = 1;
                    nch++;
                }
                co = no + 1 + 16;                       /* name + pixelType + pLinear/pad + sampling */
            }
        }
        off += (size_t)len;
    }
    off++;                                              /* header terminator */
    if (width <= 0 || height <= 0 || nch < 3) { free(d); return -6; }

    for (int y = 0; y < height; ++y) {
        if (off + 8 > (size_t)sz) { free(d); return -7; }
        int32_t ly = rd_i32(d + off);
        int32_t bytes = rd_i32(d + off + 4);
        off += 8;
        if (ly != y || off + (size_t)bytes > (size_t)sz) { free(d); return -7; }
        for (int c = 0; c < nch; ++c) {
            for (int x = 0; x < width; ++x) {
                uint16_t hv;
                memcpy(&hv, d + off, 2);
                off += 2;
                float v = from_half(hv);
                int i = y * width + x;
                const char *cn = names[c];
                if (rgb && (cn[0] == 'R' && !cn[1])) rgb[i * 3] = v;
                else if (rgb && (cn[0] == 'G' && !cn[1])) rgb[i * 3 + 1] = v;
                else if (rgb && (cn[0] == 'B' && !cn[1])) rgb[i * 3 + 2] = v;
                else if (z && (cn[0] == 'Z' && !cn[1])) z[i] = v;
                else if (nrm && cn[0] == 'N' && cn[1] == 'X') nrm[i * 3] = v;
                else if (nrm && cn[0] == 'N' && cn[1] == 'Y') nrm[i * 3 + 1] = v;
                else if (nrm && cn[0] == 'N' && cn[1] == 'Z') nrm[i * 3 + 2] = v;
            }
        }
    }
    if (w) *w = width;
    if (h) *h = height;
    (void)have_z; (void)have_nrm;
    free(d);
    return 0;
}
