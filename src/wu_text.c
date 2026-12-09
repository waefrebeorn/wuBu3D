/* wu_text implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_text.h"

/* Run buffer for the *highlight* strip (values unchanged). */
#define TEXT_RUNBUF 512
#define TEXT_CH 3 /* RGB stride: glyph write and atlas addressing */
#include <stdio.h>
#include <string.h>


const uint8_t FONT5X7[40][7] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, /* A */
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, /* B */
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, /* C */
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, /* D */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, /* E */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, /* F */
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, /* G */
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, /* H */
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* I */
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, /* J */
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, /* K */
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, /* L */
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, /* M */
    {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, /* N */
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* O */
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, /* P */
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, /* Q */
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, /* R */
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, /* S */
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, /* T */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* U */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, /* V */
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}, /* W */
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, /* X */
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, /* Y */
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}, /* Z */
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, /* 0 */
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* 1 */
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, /* 2 */
    {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, /* 3 */
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, /* 4 */
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, /* 5 */
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, /* 6 */
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, /* 7 */
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, /* 8 */
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, /* 9 */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, /* space */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04}, /* . */
    {0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00}, /* : */
    {0x00, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00}, /* ! */
};

int glyph_index(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '0' && c <= '9') return 26 + (c - '0');
    if (c == ' ') return 36;
    if (c == '.') return 37;
    if (c == ':') return 38;
    if (c == '!') return 39;
    return 36;
}

/* A face on a block head: two eye cards and a mouth card, parented so they travel with the head and
   unlit so they never go dark. This is how the reference films build expression — decals on geometry,
   not a rigged face. `scale` is the head radius; the cards sit just in front of the surface. */
void node_face(Node *head, float scale, float eye_gap, float mouth_drop)
{
    static int made = 0;
    char nm[32];
    float z = scale * 0.98f, card = scale * 0.16f;

    snprintf(nm, sizeof(nm), "eye_l_%d", made);
    Node *el = node_new(nm, v3(-eye_gap * scale, scale * 0.12f, z));
    el->has_mesh = el->two_sided = el->unlit = 1;
    mesh_push(&el->mesh, quad_make(v3(-card, -card, 0), v3(card, -card, 0), v3(card, card, 0),
                                   v3(-card, card, 0), v3(0, 0, 1), 24, 22, 26));
    node_add(head, el);

    snprintf(nm, sizeof(nm), "eye_r_%d", made);
    Node *er = node_new(nm, v3(eye_gap * scale, scale * 0.12f, z));
    er->has_mesh = er->two_sided = er->unlit = 1;
    mesh_push(&er->mesh, quad_make(v3(-card, -card, 0), v3(card, -card, 0), v3(card, card, 0),
                                   v3(-card, card, 0), v3(0, 0, 1), 24, 22, 26));
    node_add(head, er);

    snprintf(nm, sizeof(nm), "mouth_%d", made);
    Node *mo = node_new(nm, v3(0, -mouth_drop * scale, z));
    mo->has_mesh = mo->two_sided = mo->unlit = 1;
    float hx = card * 1.6f, hy = card * 0.35f;
    mesh_push(&mo->mesh, quad_make(v3(-hx, -hy, 0), v3(hx, -hy, 0),
                                   v3(hx, hy, 0), v3(-hx, hy, 0),
                                   v3(0, 0, 1), 28, 20, 20));
    node_add(head, mo);
    made++;
}

/* text width in world units, for centring a sign */
float text_width(const char *s, float px)
{
    return (float)strlen(s) * 6.0f * px;
}

/* Every lit font pixel becomes one small quad. `billboard` keeps it facing the camera, which is what a
   shop sign or a caption card in these films does; pass 0 for a sign painted on a wall. */
int draw_text3d(Frame *f, Cam *cam, const char *s, V3 pos, float px, const uint8_t col[3],
                       int billboard)
{
    V3 right = billboard ? cam->right : v3(1, 0, 0);
    V3 up = billboard ? cam->up : v3(0, 1, 0);
    V3 nrm = billboard ? vmul(cam->fwd, -1.0f) : v3(0, 0, -1);
    float pen = -text_width(s, px) * 0.5f;
    int quads = 0;
    for (const char *c = s; *c; ++c) {
        int gi = glyph_index(*c);
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = FONT5X7[gi][row];
            for (int cx = 0; cx < 5; ++cx) {
                if (!(bits & (0x10 >> cx))) continue;
                float x0 = pen + (float)cx * px, y0 = (float)(6 - row) * px;
                V3 o = vadd(pos, vadd(vmul(right, x0), vmul(up, y0)));
                V3 a = o, b = vadd(o, vmul(right, px)), c2 = vadd(o, vadd(vmul(right, px), vmul(up, px))),
                   d = vadd(o, vmul(up, px));
                shade_tri_x(f, cam, a, b, c2, nrm, col, 255, 1, 1);
                shade_tri_x(f, cam, a, c2, d, nrm, col, 255, 1, 1);
                quads += 2;
            }
        }
        pen += 6.0f * px;
    }
    return quads;
}

/* A caption is type that belongs to the FRAME, not the world: fixed screen position, no depth test,
   drawn last. These films put every line of dialogue here. */
static int caption_ink(Frame *f, const char *s, float y_frac, float px, const uint8_t col[3],
                       int ox, int oy)
{
    if (!f->rgb) return 0;
    float pen = (float)f->w * 0.5f - text_width(s, px) * 0.5f;
    float base = (float)f->h * y_frac;
    int ink = 0;
    for (const char *c = s; *c; ++c) {
        int gi = glyph_index(*c);
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = FONT5X7[gi][row];
            for (int cx = 0; cx < 5; ++cx) {
                if (!(bits & (0x10 >> cx))) continue;
                int x0 = (int)(pen + (float)cx * px) + ox, y0 = (int)(base + (float)row * px) + oy;
                int x1 = x0 + (int)px, y1 = y0 + (int)px;
                for (int y = y0; y < y1; ++y)
                    for (int x = x0; x < x1; ++x) {
                        if (x < 0 || y < 0 || x >= f->w || y >= f->h) continue;
                        int i = y * f->w + x;
                        f->rgb[i * TEXT_CH] = col[0];
                        f->rgb[i * TEXT_CH + 1] = col[1];
                        f->rgb[i * TEXT_CH + 2] = col[2];
                        ink++;
                    }
            }
        }
        pen += 6.0f * px;
    }
    return ink;
}

int draw_caption(Frame *f, const char *s, float y_frac, float px, const uint8_t col[3])
{
    return caption_ink(f, s, y_frac, px, col, 0, 0);
}

/* Every line of dialogue in both reference films is white type with a heavy dark edge — that edge is
   what keeps it legible over a blown-out classroom or a brick wall. Drawn as eight offset copies of the
   mask, then the fill, which is cheaper than measuring stroke distance per pixel. */
int draw_caption_o(Frame *f, const char *s, float y_frac, float px, const uint8_t col[3],
                   const uint8_t out_col[3], int thick)
{
    if (!f->rgb) return 0;
    if (thick < 1) return draw_caption(f, s, y_frac, px, col);
    int ink = 0;
    for (int dy = -thick; dy <= thick; ++dy) {
        for (int dx = -thick; dx <= thick; ++dx) {
            if (!dx && !dy) continue;
            if (dx * dx + dy * dy > thick * thick + 1) continue;   /* round corners, not a square */
            caption_ink(f, s, y_frac, px, out_col, dx, dy);
        }
    }
    ink = caption_ink(f, s, y_frac, px, col, 0, 0);
    return ink;
}

/* Colour grading: these films change mood by changing the whole image, not by relighting the scene —
   deep blue night, warm sunset, sickly horror pink. One multiply plus a tint, applied last. */

/* --- the display face: Anton, baked ---------------------------------------------------------------
   wu_font_anton.h is generated by tools/bake_font.py and committed. Coverage arrives RLE-encoded and is
   expanded once, on first use, into a static buffer — no font parser, no file, no allocation per draw. */
#include "wu_font_anton.h"

static unsigned char *g_anton = NULL;

static const unsigned char *anton_atlas(void)
{
    if (g_anton) return g_anton;
    size_t total = (size_t)WU_ANTON_W * WU_ANTON_H;
    unsigned char *buf = (unsigned char *)calloc(total, 1);
    if (!buf) return NULL;
    size_t o = 0, i = 0;
    while (i + 1 < (size_t)WU_ANTON_RLE && o < total) {
        unsigned char c = wu_anton_rle[i++];
        if (c & 0x80) {
            int n = c & 0x7f;
            unsigned char v = wu_anton_rle[i++];
            while (n-- > 0 && o < total) buf[o++] = v;
        } else {
            int n = c;
            while (n-- > 0 && i < (size_t)WU_ANTON_RLE && o < total) buf[o++] = wu_anton_rle[i++];
        }
    }
    g_anton = buf;
    return g_anton;
}

static float anton_cov(const unsigned char *a, float sx, float sy)
{
    int x0 = (int)floorf(sx), y0 = (int)floorf(sy);
    float fx = sx - (float)x0, fy = sy - (float)y0;
    if (x0 < 0 || y0 < 0 || x0 + 1 >= WU_ANTON_W || y0 + 1 >= WU_ANTON_H) return 0.0f;
    const unsigned char *r0 = a + (size_t)y0 * WU_ANTON_W + x0;
    const unsigned char *r1 = r0 + WU_ANTON_W;
    float v = (float)r0[0] * (1 - fx) * (1 - fy) + (float)r0[1] * fx * (1 - fy) +
              (float)r1[0] * (1 - fx) * fy + (float)r1[1] * fx * fy;
    return v * (1.0f / 255.0f);
}


/* Coverage cache: anton_cov is a bilinear atlas sample per output pixel, recomputed for every
   glyph of every frame -- and the outline pass draws each glyph (2*thick+1)^2 times. A glyph's
   scaled coverage depends only on (glyph, scale), so cache the bitmap and reuse the identical
   floats. 128-slot FIFO ring bounds memory (~10KB/slot at caption sizes); a caption repeats for
   many frames at one scale, so hit rates are high where it matters. Main-thread text only. */
#define TEXT_GLYPH_CACHE_N 128
typedef struct { int g; unsigned scale_bits; int dw, dh; float *cov; } TextGlyphSlot;
static TextGlyphSlot g_glyph_cache[TEXT_GLYPH_CACHE_N];
static int g_glyph_cache_next;
static const float *anton_glyph_cov(int g, float scale, int dw, int dh, const unsigned char *a)
{
    unsigned bits;
    memcpy(&bits, &scale, sizeof bits);
    for (int i = 0; i < TEXT_GLYPH_CACHE_N; ++i) {
        TextGlyphSlot *s = &g_glyph_cache[i];
        if (s->cov && s->g == g && s->scale_bits == bits) return s->cov;
    }
    TextGlyphSlot *s = &g_glyph_cache[g_glyph_cache_next];
    g_glyph_cache_next = (g_glyph_cache_next + 1) % TEXT_GLYPH_CACHE_N;
    float *cov = (float *)realloc(s->cov, (size_t)dw * (size_t)dh * sizeof(float));
    if (!cov) return NULL;
    for (int yy = 0; yy < dh; ++yy) {
        float sy = (float)wu_anton_y[g] + ((float)yy + 0.5f) / scale;
        for (int xx = 0; xx < dw; ++xx) {
            float sx = (float)wu_anton_x[g] + ((float)xx + 0.5f) / scale;
            cov[yy * dw + xx] = anton_cov(a, sx, sy);
        }
    }
    s->g = g; s->scale_bits = bits; s->dw = dw; s->dh = dh; s->cov = cov;
    return cov;
}

static int anton_ink(TextTarget *t, const char *s, int x0, int y_base, float scale,
                     const uint8_t col[3], int ox, int oy)
{
    const unsigned char *a = anton_atlas();
    if (!a) return 0;
    int pen = x0, ink = 0;
    for (const char *c = s; *c; ++c) {
        int g = (int)(unsigned char)*c - WU_ANTON_FIRST;
        if (g < 0 || g >= WU_ANTON_COUNT) continue;
        int gw = wu_anton_w[g], gh = wu_anton_h[g];
        int adv = (int)((float)wu_anton_adv[g] * scale + 0.5f);
        if (gw > 0 && gh > 0) {
            int dw = (int)((float)gw * scale + 0.5f), dh = (int)((float)gh * scale + 0.5f);
            /* the pen advances by the FONT's advance, while each glyph's own bitmap sits at bx/by from that
               pen — mixing those two up is how text ends up with every letter in the same place */
            /* the pen offset comes from the glyph's BEARING; the atlas row is only where the pixels live.
               Using the atlas row as a bearing put every glyph 256px below the frame and drew nothing. */
            int px0 = pen + ox + (int)((float)wu_anton_bx[g] * scale);
            int py0 = y_base + oy + (int)((float)wu_anton_by[g] * scale);
            const float *gc = anton_glyph_cov(g, scale, dw, dh, a);
            for (int yy = 0; yy < dh; ++yy) {
                int fy = py0 + yy;
                if (fy < 0 || fy >= t->h) continue;
                for (int xx = 0; xx < dw; ++xx) {
                    int fx2 = px0 + xx;
                    if (fx2 < 0 || fx2 >= t->w) continue;
                    float cov = gc ? gc[yy * dw + xx] : 0.0f;
                    if (!gc) {   /* cache alloc failed: exact per-pixel path */
                        float sx = (float)wu_anton_x[g] + ((float)xx + 0.5f) / scale;
                        float sy = (float)wu_anton_y[g] + ((float)yy + 0.5f) / scale;
                        cov = anton_cov(a, sx, sy);
                    }
                    if (cov <= 0.004f) continue;
                    uint8_t *p = t->px + ((size_t)fy * t->w + fx2) * TEXT_CH;
                    for (int k = 0; k < 3; ++k)
                        p[k] = (uint8_t)((float)p[k] * (1.0f - cov) + (float)col[k] * cov + 0.5f);
                    ink++;
                }
            }
        }
        pen += adv;
    }
    return ink;
}

int text_face_width(const char *s, float px)
{
    if (!s || px <= 0.0f) return 0;
    float scale = px * (1.0f / (float)WU_ANTON_PX);
    int w = 0;
    for (const char *c = s; *c; ++c) {
        int g = (int)(unsigned char)*c - WU_ANTON_FIRST;
        if (g < 0 || g >= WU_ANTON_COUNT) continue;
        w += (int)((float)wu_anton_adv[g] * scale + 0.5f);
    }
    return w;
}

int text_face_blit(TextTarget *t, const char *s, float y_frac, float px,
                   const uint8_t col[3], const uint8_t out_col[3], int thick)
{
    if (!t || !t->px || !s || px <= 0.0f) return 0;
    float scale = px * (1.0f / (float)WU_ANTON_PX);
    int wid = text_face_width(s, px);
    int x0 = (t->w - wid) / 2;
    int y = (int)(y_frac * (float)t->h);
    int ink = 0;
    if (thick > 0 && out_col) {
        for (int dy = -thick; dy <= thick; ++dy)
            for (int dx = -thick; dx <= thick; ++dx) {
                if (!dx && !dy) continue;
                if (dx * dx + dy * dy > thick * thick + 1) continue;
                ink += anton_ink(t, s, x0, y, scale, out_col, dx, dy);
            }
    }
    return ink + anton_ink(t, s, x0, y, scale, col, 0, 0);
}

int text_face_draw(Frame *f, const char *s, float y_frac, float px,
                   const uint8_t col[3], const uint8_t out_col[3], int thick)
{
    if (!f || !f->rgb) return 0;
    TextTarget t = { f->rgb, f->w, f->h };      /* a frame is just a target with a depth buffer bolted on */
    return text_face_blit(&t, s, y_frac, px, col, out_col, thick);
}

int text_face_to_buffer(uint8_t *rgb, int w, int h, const char *s, float y_frac, float px,
                        const uint8_t col[3], const uint8_t out_col[3], int thick)
{
    if (!rgb || w <= 0 || h <= 0) return 0;
    TextTarget t = { rgb, w, h };
    return text_face_blit(&t, s, y_frac, px, col, out_col, thick);
}

/* --- keyword runs ----------------------------------------------------------------------------------
   The outline is drawn for every run first, then every fill, so a run's outline can never bite into the fill of the
   run beside it. Runs break on the asterisks only, never inside a word, so the outline seam lands in the gap between
   words, where a caption has one anyway. */
static int face_blit_runs(TextTarget *t, const char *s, float y_frac, float px,
                          const uint8_t col[3], const uint8_t hi[3], const uint8_t out_col[3], int thick)
{
    if (!t || !t->px || !s || px <= 0.0f) return 0;
    char clean[TEXT_RUNBUF];
    unsigned char flag[TEXT_RUNBUF];
    int n = 0, on = 0;
    for (const char *p = s; *p && n < TEXT_RUNBUF - 1; ++p) {
        if (*p == '*') { on = !on; continue; }
        clean[n] = *p; flag[n] = (unsigned char)on; ++n;
    }
    clean[n] = 0; flag[n] = 0;
    if (!n) return 0;
    float scale = px * (1.0f / (float)WU_ANTON_PX);
    int total = text_face_width(clean, px);
    int x = (t->w - total) / 2;
    int y = (int)(y_frac * (float)t->h);
    int ink = 0;
    int i = 0;
    while (i < n) {
        int j = i;
        while (j < n && flag[j] == flag[i]) ++j;
        char run[TEXT_RUNBUF];
        memcpy(run, clean + i, (size_t)(j - i));
        run[j - i] = 0;
        if (thick > 0 && out_col)
            for (int dy = -thick; dy <= thick; ++dy)
                for (int dx = -thick; dx <= thick; ++dx) {
                    if (!dx && !dy) continue;
                    if (dx * dx + dy * dy > thick * thick + 1) continue;
                    ink += anton_ink(t, run, x, y, scale, out_col, dx, dy);
                }
        x += text_face_width(run, px);
        i = j;
    }
    x = (t->w - total) / 2;
    i = 0;
    while (i < n) {
        int j = i;
        while (j < n && flag[j] == flag[i]) ++j;
        char run[TEXT_RUNBUF];
        memcpy(run, clean + i, (size_t)(j - i));
        run[j - i] = 0;
        ink += anton_ink(t, run, x, y, scale, flag[i] ? hi : col, 0, 0);
        x += text_face_width(run, px);
        i = j;
    }
    return ink;
}

int text_face_draw_runs(Frame *f, const char *s, float y_frac, float px,
                        const uint8_t col[3], const uint8_t hi[3],
                        const uint8_t out_col[3], int thick)
{
    if (!f || !s || !f->rgb) return 0;
    TextTarget t = { f->rgb, f->w, f->h };
    return face_blit_runs(&t, s, y_frac, px, col, hi, out_col, thick);
}

int text_face_fit(Frame *f, const char *s, float y_frac, float max_frac_h, float max_frac_w,
                  const uint8_t col[3], const uint8_t out_col[3], int thick, float *used_px)
{
    if (!f || !s) return 0;
    float cap = max_frac_h * (float)f->h;
    int w_cap = text_face_width(s, cap);
    float px = cap;
    if (w_cap > 0) {
        float room = max_frac_w * (float)f->w;
        if ((float)w_cap > room) px = cap * room / (float)w_cap;
    }
    if (used_px) *used_px = px;
    return text_face_draw(f, s, y_frac, px, col, out_col, thick);
}

int text_face_fit_runs(Frame *f, const char *s, float y_frac, float max_frac_h, float max_frac_w,
                       const uint8_t col[3], const uint8_t hi[3],
                       const uint8_t out_col[3], int thick, float *used_px)
{
    if (!f || !s) return 0;
    char clean[512];
    int n = 0;
    for (const char *p = s; *p && n < TEXT_RUNBUF - 1; ++p) if (*p != '*') clean[n++] = *p;
    clean[n] = 0;
    float cap = max_frac_h * (float)f->h;
    int w_cap = text_face_width(clean, cap);
    float px = cap;
    if (w_cap > 0) {
        float room = max_frac_w * (float)f->w;
        if ((float)w_cap > room) px = cap * room / (float)w_cap;
    }
    if (used_px) *used_px = px;
    return text_face_draw_runs(f, s, y_frac, px, col, hi, out_col, thick);
}
