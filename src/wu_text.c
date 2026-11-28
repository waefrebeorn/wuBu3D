/* wu_text implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_text.h"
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
    mesh_push(&mo->mesh, quad_make(v3(-card * 1.6f, -card * 0.35f, 0), v3(card * 1.6f, -card * 0.35f, 0),
                                   v3(card * 1.6f, card * 0.35f, 0), v3(-card * 1.6f, card * 0.35f, 0),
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
                        f->rgb[i * 3] = col[0];
                        f->rgb[i * 3 + 1] = col[1];
                        f->rgb[i * 3 + 2] = col[2];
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
