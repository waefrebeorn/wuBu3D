#include <stdio.h>
/* toon_hud.c - see toon_hud.h. Screen-space overlays: a nametag, a system panel, a glitch tear.

Each is drawn into a small RGB scratch buffer and blitted over the finished frame, after the tonemap, the way the
captions are - which is why they do not belong in the world renderer and did not need one. Item 24 moved them out
of toon.c: 602 lines against a 600-line gate, 90 of them this.
*/
#include "toon_hud.h"

#include "../src/wu_text.h"

/* Shared HUD constants (values unchanged): the scratch buffer size, the RGB channel
   stride used by every blit/fill/index, and the location card's max width. */
#define HUD_BUF_W       512  /* scratch buffer width (widest plate: bumper title) */
#define HUD_BUF_H       256  /* scratch buffer height */
#define HUD_CH          3    /* RGB channel stride */
#define HUD_BYTE_MAX  255.0f /* byte normalisation in the bumper blend */
#define LOCCARD_MAX_W   440  /* location card max width (px at reference width) */
#define HUD_PLATE_R       16    /* shared plate background (tag + countdown bar) */
#define HUD_PLATE_G       17
#define HUD_PLATE_B       21
#define HUD_WHITE_R       246   /* shared plate text white (tag + countdown clock) */
#define HUD_WHITE_G       248
#define HUD_WHITE_B       250
#define HUD_BAR_MAX_W     560   /* countdown bar buffer width cap */
#define HUD_BAR_MAX_H     96    /* countdown bar buffer height cap */


/* ---- HUD -----------------------------------------------------------------------------------------

   The reference films carry two devices that are not scenery and not captions: a name tag pinned over a
   character's head, and a system panel floating in the world. Both are screen-space type with a plate
   behind it, drawn after the tonemap like the captions are, and both are tiny buffers of pixels — a
   renderer this shape does not need a UI framework to put a nametag over a head. */

static uint8_t hudbuf[HUD_BUF_W * HUD_BUF_H * HUD_CH];

static void blit(Frame *f, const uint8_t *src, int sw, int sh, int x0, int y0)
{
    for (int y = 0; y < sh; ++y) {
        int dy = y0 + y;
        if (dy < 0 || dy >= f->h) continue;
        for (int x = 0; x < sw; ++x) {
            int dx = x0 + x;
            if (dx < 0 || dx >= f->w) continue;
            const uint8_t *s3 = src + ((size_t)y * sw + x) * HUD_CH;
            uint8_t *d3 = f->rgb + ((size_t)dy * f->w + dx) * HUD_CH;
            d3[0] = s3[0]; d3[1] = s3[1]; d3[2] = s3[2];
        }
    }
}

static void fill(uint8_t *buf, int w, int h, int r, int g, int b)
{
    for (int i = 0; i < w * h; ++i) { buf[i * HUD_CH] = (uint8_t)r; buf[i * HUD_CH + 1] = (uint8_t)g; buf[i * HUD_CH + 2] = (uint8_t)b; }
}

/* a nametag: dark plate, white type, one accent rule under it */
void toon_hud_tag(Frame *f, const char *s, int cx, int cy, int accent)
{
    if (!s || !s[0]) return;
    const int W2 = 300, H2 = 56;
    if (cx - W2 / 2 < 0 || cx + W2 / 2 > f->w) return;   /* a tag cut by the frame edge reads as a mistake */
    fill(hudbuf, W2, H2, HUD_PLATE_R, HUD_PLATE_G, HUD_PLATE_B);
    for (int x = 0; x < W2; ++x) {              /* border */
        for (int y = 0; y < 2; ++y) {
            hudbuf[((size_t)y * W2 + x) * HUD_CH + accent] = 190;
            hudbuf[((size_t)(H2 - 1 - y) * W2 + x) * HUD_CH + accent] = 190;
        }
    }
    const uint8_t white[HUD_CH] = { HUD_WHITE_R, HUD_WHITE_G, HUD_WHITE_B }, dark[HUD_CH] = { 10, 10, 12 };
    text_face_to_buffer(hudbuf, W2, H2, s, 0.16f, 30.0f, white, dark, 2);
    blit(f, hudbuf, W2, H2, cx - W2 / 2, cy - H2 / 2);
}

/* the system panel: green terminal type on near-black, with the three lines the reference uses */
void toon_hud_panel(Frame *f, const char *line1, const char *line2, const char *line3, int hot)
{
    const int W2 = 330, H2 = 132;
    fill(hudbuf, W2, H2, 8, 12, 10);
    for (int x = 0; x < W2; ++x)
        for (int y = 0; y < 2; ++y) {
            uint8_t *p = hudbuf + ((size_t)y * W2 + x) * HUD_CH;
            uint8_t *q = hudbuf + ((size_t)(H2 - 1 - y) * W2 + x) * HUD_CH;
            p[0] = q[0] = hot ? 220 : 90; p[1] = q[1] = hot ? 60 : 220; p[2] = q[2] = hot ? 60 : 120;
        }
    const uint8_t green[HUD_CH] = { 120, 255, 150 }, red[HUD_CH] = { 255, 120, 110 }, dark[HUD_CH] = { 0, 0, 0 };
    const uint8_t *c = hot ? red : green;
    if (line1) text_face_to_buffer(hudbuf, W2, H2, line1, 0.10f, 22.0f, c, dark, 1);
    if (line2) text_face_to_buffer(hudbuf, W2, H2, line2, 0.40f, 22.0f, c, dark, 1);
    if (line3) text_face_to_buffer(hudbuf, W2, H2, line3, 0.70f, 22.0f, c, dark, 1);
    /* 0.04, not 0.11: at 176 px tall and starting an eleventh of the way down, the plate sat on the presenter's
       head in every panel shot. Smaller and higher clears a head that is centred. */
    blit(f, hudbuf, W2, H2, (f->w - W2) / 2, (int)(f->h * 0.04f));
}

/* the lower-third location/name card: dark plate, gold rule, white name over a smaller subtitle,
   centred low inside the title-safe margin (bottom edge at 92% of frame height). Built at the
   frame's own plate size so it scales with the render; fade blends plate over picture. */
void toon_hud_loccard(Frame *f, const char *line1, const char *line2, float fade)
{
    if (!f || !f->rgb || !line1 || !line1[0]) return;
    if (fade <= 0.001f) return;
    if (fade > 1.0f) fade = 1.0f;
    int W2 = (int)(f->w * 0.84f);
    if (W2 > LOCCARD_MAX_W) W2 = LOCCARD_MAX_W;
    if (W2 < 120) W2 = 120;
    const int H2 = W2 * 120 / LOCCARD_MAX_W;
    fill(hudbuf, W2, H2, 18, 19, 24);
    for (int x = 0; x < W2; ++x) {
        for (int y = 0; y < 3; ++y) {           /* gold rule along the top */
            uint8_t *p = hudbuf + ((size_t)y * W2 + x) * HUD_CH;
            p[0] = 220; p[1] = 180; p[2] = 80;
        }
        uint8_t *b = hudbuf + ((size_t)(H2 - 1) * W2 + x) * HUD_CH;   /* 1px bottom border */
        b[0] = 90; b[1] = 95; b[2] = 105;
    }
    for (int y = 0; y < H2; ++y) {              /* side borders */
        uint8_t *l = hudbuf + ((size_t)y * W2) * HUD_CH;
        uint8_t *r = hudbuf + ((size_t)y * W2 + W2 - 1) * HUD_CH;
        l[0] = r[0] = 90; l[1] = r[1] = 95; l[2] = r[2] = 105;
    }
    const uint8_t white[HUD_CH] = { HUD_WHITE_R, HUD_WHITE_G, HUD_WHITE_B }, sub[HUD_CH] = { 198, 204, 214 }, dark[HUD_CH] = { 18, 19, 24 };
    const float sc = (float)W2 / (float)LOCCARD_MAX_W;
    text_face_to_buffer(hudbuf, W2, H2, line1, 0.14f, 30.0f * sc, white, dark, 1);
    if (line2 && line2[0]) text_face_to_buffer(hudbuf, W2, H2, line2, 0.58f, 21.0f * sc, sub, dark, 1);
    const int x0 = (f->w - W2) / 2;
    const int y0 = (int)(f->h * 0.92f) - H2;
    for (int y = 0; y < H2; ++y) {
        const int dy = y0 + y;
        if (dy < 0 || dy >= f->h) continue;
        for (int x = 0; x < W2; ++x) {
            const int dx = x0 + x;
            if (dx < 0 || dx >= f->w) continue;
            const uint8_t *s3 = hudbuf + ((size_t)y * W2 + x) * HUD_CH;
            uint8_t *d3 = f->rgb + ((size_t)dy * f->w + dx) * HUD_CH;
            d3[0] = (uint8_t)(d3[0] * (1.0f - fade) + s3[0] * fade);
            d3[1] = (uint8_t)(d3[1] * (1.0f - fade) + s3[1] * fade);
            d3[2] = (uint8_t)(d3[2] * (1.0f - fade) + s3[2] * fade);
        }
    }
}

/* the logo bumper: the recap's era-join — a static circular vignette (soft edge from 0.80R to R,
   corners fall to near-black) with the title small in the top-left black corner (measured on the
   corpus: frames 630/668/698/700 — logo in the corner, picture inside the circle). Static, not
   an iris: an iris boundary travels; this holds while the picture plays inside the circle. The
   title is screened in by luminance mask (white type adds over the picture, black adds nothing). */
void toon_hud_bumper(Frame *f, const char *title, float fade)
{
    if (!f || !f->rgb || !title || !title[0]) return;
    if (fade <= 0.001f) return;
    if (fade > 1.0f) fade = 1.0f;
    const float cx = (float)f->w * 0.5f, cy = (float)f->h * 0.5f;
    /* R measured against the wide refs: the circle exceeds the frame (cropped by the edges),
       black only in the corners. In portrait that means R from the WIDTH, not the min side. */
    float R = (float)f->w * 0.62f;
    const float Rmax = (float)f->h * 0.75f;
    if (R > Rmax) R = Rmax;
    const float Ri = R * 0.80f;
    for (int y = 0; y < f->h; ++y) {
        for (int x = 0; x < f->w; ++x) {
            const float dx = (float)x - cx, dy = (float)y - cy;
            const float d = sqrtf(dx * dx + dy * dy);
            if (d <= Ri) continue;
            float k = (d - Ri) / (R - Ri);
            if (k > 1.0f) k = 1.0f;
            k = k * k * (3.0f - 2.0f * k) * 0.94f * fade;   /* smoothstep to near-black */
            uint8_t *p = f->rgb + ((size_t)y * f->w + x) * HUD_CH;
            p[0] = (uint8_t)(p[0] * (1.0f - k));
            p[1] = (uint8_t)(p[1] * (1.0f - k));
            p[2] = (uint8_t)(p[2] * (1.0f - k));
        }
    }
    /* Title placement measured on the corpus (frames 630/668/698/700): small, top-left, inside the
       black corner — not centred over the picture. */
    int W2 = (int)(f->w * 0.46f);
    if (W2 > HUD_BUF_W) W2 = HUD_BUF_W;
    float px = (float)(f->w < f->h ? f->w : f->h) * 0.052f;
    if (px < 11.0f) px = 11.0f;
    const int H2 = (int)(px * 1.7f) + 8;
    fill(hudbuf, W2, H2, 0, 0, 0);
    const uint8_t white[HUD_CH] = { 255, 255, 255 }, black[HUD_CH] = { 0, 0, 0 };
    text_face_to_buffer(hudbuf, W2, H2, title, 0.5f, px, white, black, 1);
    const int x0 = (int)(f->w * 0.05f);
    const int y0 = (int)(f->h * 0.045f);
    for (int y = 0; y < H2; ++y) {
        const int dy = y0 + y;
        if (dy < 0 || dy >= f->h) continue;
        for (int x = 0; x < W2; ++x) {
            const int dx = x0 + x;
            if (dx < 0 || dx >= f->w) continue;
            const uint8_t *s3 = hudbuf + ((size_t)y * W2 + x) * HUD_CH;
            const float m = (float)(s3[0] > s3[1] ? (s3[0] > s3[2] ? s3[0] : s3[2]) : (s3[1] > s3[2] ? s3[1] : s3[2])) / HUD_BYTE_MAX * fade;
            if (m <= 0.003f) continue;
            uint8_t *d3 = f->rgb + ((size_t)dy * f->w + dx) * HUD_CH;
            d3[0] = (uint8_t)(d3[0] + (255 - d3[0]) * m * (s3[0] / HUD_BYTE_MAX));
            d3[1] = (uint8_t)(d3[1] + (255 - d3[1]) * m * (s3[1] / HUD_BYTE_MAX));
            d3[2] = (uint8_t)(d3[2] + (255 - d3[2]) * m * (s3[2] / HUD_BYTE_MAX));
        }
    }
}

/* the glitch: bands of rows shifted sideways, plus a channel split, for a handful of frames */
void toon_hud_glitch(Frame *f, unsigned seed)
{
    for (int y = 0; y < f->h; ++y) {
        unsigned h = (unsigned)(y >> 2) * 2654435761u + seed * 2246822519u;
        if (((h >> 27) & 31) != 0) continue;         /* ~3% of the bands move: a tear, not a broken frame */
        int dx = (int)((h >> 13) & 15) - 8;
        if (!dx) continue;
        uint8_t *row = f->rgb + (size_t)y * (size_t)f->w * HUD_CH;
        for (int x = 0; x < f->w; ++x) {
            int sx = x + dx;
            if (sx < 0) sx = 0;
            if (sx >= f->w) sx = f->w - 1;
            row[x * HUD_CH] = row[sx * HUD_CH];
            row[x * HUD_CH + 1] = row[sx * HUD_CH + 1];
            row[x * HUD_CH + 2] = row[sx * HUD_CH + 2];
        }
        /* channel split on the same band */
        if (((h >> 21) & 7) == 0)
            for (int x = 1; x < f->w - 1; ++x) row[x * HUD_CH] = row[(x + 2) * HUD_CH];
    }
}

void toon_hud_score(Frame *f, const char *label, int score)
{
    if (!f || !f->rgb) return;
    /* 224x64, label at 0.42: at 52 px with the label at 0.30 the glyphs ran off the top edge of their own plate. */
    const int W2 = 224, H2 = 64;
    static uint8_t buf[224 * 64 * HUD_CH];
    const int cx = f->w / 2, cy = (int)(0.055f * (float)f->h);
    for (int i = 0; i < W2 * H2 * HUD_CH; i += 3) { buf[i] = 250; buf[i + 1] = 250; buf[i + 2] = 252; }
    for (int x = 0; x < W2; ++x)
        for (int y = 0; y < 3; ++y) {
            int a = (y * W2 + x) * HUD_CH, b = ((H2 - 1 - y) * W2 + x) * HUD_CH;
            buf[a] = buf[a + 1] = buf[a + 2] = 18;
            buf[b] = buf[b + 1] = buf[b + 2] = 18;
        }
    const uint8_t ink[HUD_CH] = { 12, 12, 14 }, clear[HUD_CH] = { 250, 250, 252 };
    text_face_to_buffer(buf, W2, H2, label ? label : "IQ", 0.42f, 26.0f, ink, clear, 0);
    blit(f, buf, W2, H2, cx - W2 / 2, cy - H2 / 2);
    char num[32];
    snprintf(num, sizeof num, "%+d", score);
    /* gold from 1000 up: the reference goes red, green, then a number so large the colour has to change again. */
    static const uint8_t red[HUD_CH] = { 226, 62, 74 }, green[HUD_CH] = { 46, 190, 96 }, gold[HUD_CH] = { 240, 178, 38 };
    const uint8_t *col = score >= 1000 ? gold : (score >= 0 ? green : red);
    static const uint8_t out[HUD_CH] = { 10, 10, 12 };
    text_face_draw(f, num, 0.100f, 0.040f * (float)f->h, col, out, 3);
}

/* the countdown/FINISH bar (GAPS B: "countdown 12:00->11:59, FINISH bar" — the layout HUD the
   primitives above did not add up to): a top-centre plate, elapsed countdown over a FINISH
   progress bar, both driven by film time. Vertical stack because text_face_to_buffer centres
   every line (a left-aligned timer + right-aligned label cannot be placed with it). */
void toon_hud_bar(Frame *f, float t, float t0, float span)
{
    if (!f || !f->rgb || span <= 0.0f) return;
    float el = t - t0;
    if (el < 0.0f) el = 0.0f;
    if (el > span) el = span;
    int W2 = (int)(f->w * 0.75f);
    if (W2 > HUD_BAR_MAX_W) W2 = HUD_BAR_MAX_W;
    if (W2 < 200) W2 = 200;
    int H2 = W2 / 6;
    if (H2 > HUD_BAR_MAX_H) H2 = HUD_BAR_MAX_H;
    if (H2 < 36) H2 = 36;
    static uint8_t buf[HUD_BAR_MAX_W * HUD_BAR_MAX_H * HUD_CH];
    fill(buf, W2, H2, HUD_PLATE_R, HUD_PLATE_G, HUD_PLATE_B);
    for (int x = 0; x < W2; ++x)                       /* accent rules top+bottom, tag style */
        for (int y = 0; y < 2; ++y) {
            uint8_t *a2 = buf + ((size_t)y * W2 + x) * HUD_CH, *b2 = buf + ((size_t)(H2 - 1 - y) * W2 + x) * HUD_CH;
            a2[0] = b2[0] = 46; a2[1] = b2[1] = 190; a2[2] = b2[2] = 96;
        }
    int secs = (int)(el + 0.5f);
    char clock[16];
    snprintf(clock, sizeof clock, "%02d:%02d", secs / 60, secs % 60);
    const uint8_t white[HUD_CH] = { HUD_WHITE_R, HUD_WHITE_G, HUD_WHITE_B }, dark[HUD_CH] = { 16, 17, 21 };
    float px = (float)H2 * 0.42f;
    if (px > 34.0f) px = 34.0f;
    text_face_to_buffer(buf, W2, H2, clock, 0.10f, px, white, dark, 1);
    /* FINISH bar: track inset 12 px, fill = elapsed/span */
    int bx0 = 12, bx1 = W2 - 12, by0 = (int)(H2 * 0.62f), by1 = (int)(H2 * 0.62f) + H2 / 6;
    if (by1 > H2 - 4) by1 = H2 - 4;
    float frac = el / span;
    int fx = bx0 + (int)((float)(bx1 - bx0) * frac + 0.5f);
    for (int y = by0; y < by1; ++y)
        for (int x = bx0; x < bx1; ++x) {
            uint8_t *pp = buf + ((size_t)y * W2 + x) * HUD_CH;
            if (x < fx) { pp[0] = 46; pp[1] = 190; pp[2] = 96; }
            else { pp[0] = 58; pp[1] = 63; pp[2] = 72; }
        }
    text_face_to_buffer(buf, W2, H2, "FINISH", 0.40f, px * 0.55f, white, dark, 1);
    blit(f, buf, W2, H2, (f->w - W2) / 2, (int)(f->h * 0.04f));
}
