/* wu_type.h — the drawing kit shared by the WuBu diagram films.
 *
 * mathfilm and lagfilm both need the same things: a supersampled buffer, anti-aliased strokes, the engine's
 * Anton caption face for headlines and a baked monospace face for anything technical. Keeping one copy means a
 * fix to the mono blitter (which was drawing every glyph at a quarter size because it mixed frame units with
 * buffer pixels) lands in every film instead of in the one it was noticed in.
 *
 * Each film is a single translation unit, so everything here is static: no link-time surprises.
 */
#ifndef WU_TYPE_H
#define WU_TYPE_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_math.h"
#include "wu_text.h"
#include "font_mono.h"

#define SS 2                 /* supersample factor */
#define MAXW 2400            /* sanity ceiling on the drawing buffer */

typedef unsigned char u8;

/* ---- palette (the poster's, so the film and the document are one identity) ---- */
static const u8 BG[3]   = {10, 10, 11};
static const u8 INK[3]  = {239, 236, 226};
static const u8 AMB[3]  = {224, 163, 62};
static const u8 DIM[3]  = {111, 108, 100};
static const u8 LINE[3] = {52, 50, 46};
static const u8 TEAL[3] = {86, 118, 128};

static int DW, DH;           /* drawing buffer size (frame * SS) */

/* ---- small math ---- */
#define MPIF 3.14159265358979f
static float smooth(float a, float b, float t) {
    float u = clampf((t - a) / (b - a + 1e-6f), 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}
static float ease_out(float u) { u = clampf(u, 0, 1); return 1.0f - (1 - u) * (1 - u) * (1 - u); }
static u8 mix8(u8 a, u8 b, float u) { return (u8)(a + (b - a) * clampf(u, 0, 1) + 0.5f); }

static void blend(u8 *p, const u8 c[3], float a) {
    if (a <= 0.0f) return;
    if (a > 1.0f) a = 1.0f;
    for (int i = 0; i < 3; ++i) p[i] = (u8)(p[i] * (1.0f - a) + c[i] * a + 0.5f);
}

/* ---- raster primitives, all in FRAME coordinates (they scale themselves) ---- */
static void px(u8 *B, int x, int y, const u8 c[3], float a) {
    if (x < 0 || y < 0 || x >= DW || y >= DH) return;
    blend(B + ((size_t)y * DW + x) * 3, c, a);
}

static void line(u8 *B, float x0, float y0, float x1, float y1, float th, const u8 c[3], float a) {
    x0 *= SS; y0 *= SS; x1 *= SS; y1 *= SS; th *= SS;
    float minx = fminf(x0, x1) - th - 1, maxx = fmaxf(x0, x1) + th + 1;
    float miny = fminf(y0, y1) - th - 1, maxy = fmaxf(y0, y1) + th + 1;
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx > DW - 1) maxx = (float)DW - 1;
    if (maxy > DH - 1) maxy = (float)DH - 1;
    float dx = x1 - x0, dy = y1 - y0;
    float len2 = dx * dx + dy * dy;
    if (len2 < 1e-9f) len2 = 1e-9f;
    for (int y = (int)miny; y <= (int)maxy; ++y) {
        for (int x = (int)minx; x <= (int)maxx; ++x) {
            float px_ = x + 0.5f - x0, py_ = y + 0.5f - y0;
            float u = (px_ * dx + py_ * dy) / len2;
            u = clampf(u, 0.0f, 1.0f);
            float ex = px_ - u * dx, ey = py_ - u * dy;
            float d = sqrtf(ex * ex + ey * ey);
            float cov = clampf(th * 0.5f + 0.6f - d, 0.0f, 1.0f);
            px(B, x, y, c, cov * a);
        }
    }
}

static void rect_stroke(u8 *B, float x0, float y0, float x1, float y1, float th, const u8 c[3], float a) {
    line(B, x0, y0, x1, y0, th, c, a);
    line(B, x1, y0, x1, y1, th, c, a);
    line(B, x1, y1, x0, y1, th, c, a);
    line(B, x0, y1, x0, y0, th, c, a);
}

static void rect_fill(u8 *B, float x0, float y0, float x1, float y1, const u8 c[3], float a) {
    int ix0 = (int)(x0 * SS), iy0 = (int)(y0 * SS), ix1 = (int)(x1 * SS), iy1 = (int)(y1 * SS);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 > DW) ix1 = DW;
    if (iy1 > DH) iy1 = DH;
    for (int y = iy0; y < iy1; ++y) {
        u8 *p = B + ((size_t)y * DW + ix0) * 3;
        for (int x = ix0; x < ix1; ++x, p += 3) blend(p, c, a);
    }
}

/* a quarter arc, centred (cx,cy), radius r, from angle a0 to a1 (radians, y down) */
static void arc(u8 *B, float cx, float cy, float r, float a0, float a1, float th, const u8 c[3], float a) {
    /* SEGMENTS FOLLOW ARC LENGTH. A fixed 40-segment circle of radius 300 is a visible 30-gon: the eye reads the
       flat spots before it reads the shape, and a diagram about curvature cannot afford that. */
    int n = (int)(fabsf(a1 - a0) * r * 0.35f) + 10;
    if (n > 720) n = 720;
    float px_ = cx + r * cosf(a0), py_ = cy + r * sinf(a0);
    for (int i = 1; i <= n; ++i) {
        float u = (float)i / n;
        float ang = a0 + (a1 - a0) * u;
        float x = cx + r * cosf(ang), y = cy + r * sinf(ang);
        line(B, px_, py_, x, y, th, c, a);
        px_ = x; py_ = y;
    }
}

/* ---- type ---- */
/* Anton (the engine's baked atlas), left-anchored at x, cap top at y, so a typed-on line does not drift.
   The blitter centres on its target and reads y_frac of the target's height, so the glyphs are drawn into a
   temp strip exactly as wide as the line and composited at x. Passing the frame's own height here made y_frac
   exceed 1 and nothing was drawn at all. */
static void anton(u8 *B, float x, float y, float size, const char *s, const u8 c[3], float a) {
    if (!s || !*s || a <= 0.0f) return;
    int wid = (int)text_face_width(s, size * SS);
    int nb = wid + 8 * SS;
    int bh = (int)(size * SS * 1.5f) + 8 * SS;
    if (nb < 8) nb = 8;
    if (nb > MAXW) nb = MAXW;
    u8 *t = (u8 *)calloc((size_t)nb * bh * 3, 1);
    if (!t) return;
    u8 fill[3] = {c[0], c[1], c[2]};
    u8 none[3] = {0, 0, 0};
    text_face_to_buffer(t, nb, bh, s, 0.0f, size * SS, fill, none, 0);
    int ox = (int)(x * SS) - 4 * SS, oy = (int)(y * SS);
    for (int yy = 0; yy < bh; ++yy) {
        for (int xx = 0; xx < nb; ++xx) {
            u8 *q = t + ((size_t)yy * nb + xx) * 3;
            if (!q[0] && !q[1] && !q[2]) continue;
            float cov = (q[0] + q[1] + q[2]) / (3.0f * 255.0f);
            px(B, ox + xx, oy + yy, c, cov * a);
        }
    }
    free(t);
}

/* centred Anton: the common case */
static void anton_c(u8 *B, float cx, float y, float size, const char *s, const u8 c[3], float a) {
    float w = (float)text_face_width(s, size * SS) / SS;   /* back to frame units */
    anton(B, cx - w * 0.5f, y, size, s, c, a);
}

/* typed-on: the line is laid out at its FINAL width, so revealing characters does not make it crawl.
   Centring on the growing prefix is what makes a typed headline look like it is being dragged leftwards. */
static void anton_typed(u8 *B, float cx, float y, float size, const char *full, float u, const u8 c[3], float a) {
    int n = (int)(strlen(full) * clampf(u, 0, 1));
    if (n <= 0) return;
    char buf[128];
    if (n > (int)sizeof buf - 1) n = (int)sizeof buf - 1;
    memcpy(buf, full, (size_t)n);
    buf[n] = 0;
    float w = (float)text_face_width(full, size * SS) / SS;
    anton(B, cx - w * 0.5f, y, size, buf, c, a);
}

/* monospace, left-anchored, cap top at y. All of the arithmetic below is in DRAWING-BUFFER pixels:
   mixing frame units with buffer pixels made every glyph a quarter of its size and offset off the line. */
static void mono(u8 *B, float x, float y, float pxh, const char *s, const u8 c[3], float a) {
    if (!s || a <= 0.0f) return;
    float sc = pxh * SS / (float)WM_PX;
    float pen = x * SS;
    int top = (int)(y * SS);
    for (const char *p = s; *p; ++p) {
        int gi = (u8)*p - WM_FIRST;
        if (gi < 0 || gi >= WM_COUNT) { pen += pxh * SS * 0.6f; continue; }
        /* LINE ORIGIN, NOT GLYPH TOP. Aligning every glyph by its own ink top lifts punctuation to the cap line:
           a full stop renders as an apostrophe and an underscore rides at mid-height. wm_by is the ink's offset
           from the font's own origin, so adding it puts every glyph back on one baseline. */
        int gw = (int)(wm_w[gi] * sc), gh = (int)(wm_h[gi] * sc);
        int gtop = (int)(wm_by[gi] * sc);
        for (int gy = 0; gy < gh; ++gy) {
            for (int gx = 0; gx < gw; ++gx) {
                int sx = wm_x[gi] + (int)(gx / sc);
                int sy = wm_y[gi] + (int)(gy / sc);
                if (sx >= WM_W || sy >= WM_H) continue;
                float cov = wm_atlas[(size_t)sy * WM_W + sx] / 255.0f;
                if (cov <= 0.0f) continue;
                px(B, (int)(pen + wm_bx[gi] * sc + gx), top + gtop + gy, c, cov * a);
            }
        }
        pen += wm_adv[gi] * sc;
    }
}

static float mono_width(float pxh, const char *s) {
    float sc = pxh / (float)WM_PX, w = 0;
    for (const char *p = s; *p; ++p) {
        int gi = (u8)*p - WM_FIRST;
        w += (gi >= 0 && gi < WM_COUNT) ? wm_adv[gi] * sc : pxh * 0.6f;
    }
    return w;
}
static void mono_c(u8 *B, float cx, float y, float pxh, const char *s, const u8 c[3], float a) {
    mono(B, cx - mono_width(pxh, s) * 0.5f, y, pxh, s, c, a);
}

/* letter-spaced mono, for the small caps label */
static void mono_track(u8 *B, float x, float y, float pxh, const char *s, float track, const u8 c[3], float a) {
    float pen = x;
    char one[2] = {0, 0};
    for (const char *p = s; *p; ++p) {
        one[0] = *p;
        mono(B, pen, y, pxh, one, c, a);
        pen += mono_width(pxh, one) + track;
    }
}


/* box-filter the supersampled buffer into an engine Frame: this is where the anti-aliasing comes from */
static void wu_type_resolve(const u8 *B, Frame *f) {
    for (int y = 0; y < f->h; ++y) {
        for (int x = 0; x < f->w; ++x) {
            u8 *d = f->rgb + ((size_t)y * f->w + x) * 3;
            const u8 *s0 = B + (((size_t)(y * SS) * DW) + x * SS) * 3;
            const u8 *s1 = s0 + (size_t)DW * 3;
            for (int c = 0; c < 3; ++c) d[c] = (u8)((s0[c] + s0[c + 3] + s1[c] + s1[c + 3] + 2) >> 2);
        }
    }
}

static void wu_type_clear(u8 *B) {
    for (size_t i = 0; i < (size_t)DW * DH; ++i) { B[i * 3] = BG[0]; B[i * 3 + 1] = BG[1]; B[i * 3 + 2] = BG[2]; }
}

#endif
