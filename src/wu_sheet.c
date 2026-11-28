/* wu_sheet — see wu_sheet.h for why a film needs more than one hold. */
#include <stdlib.h>

#include "wu_sheet.h"

typedef struct { int hold, offset; } Track;

struct WuSheet {
    Track *t;
    int n;
};

WuSheet *sheet_new(int layers)
{
    if (layers < 1) return NULL;
    WuSheet *s = (WuSheet *)calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->t = (Track *)calloc((size_t)layers, sizeof(Track));
    if (!s->t) { free(s); return NULL; }
    s->n = layers;
    for (int i = 0; i < layers; ++i) { s->t[i].hold = 1; s->t[i].offset = 0; }
    return s;
}

void sheet_free(WuSheet *s)
{
    if (!s) return;
    free(s->t);
    free(s);
}

int sheet_layers(const WuSheet *s) { return s ? s->n : 0; }

int sheet_set(WuSheet *s, int layer, int hold, int offset)
{
    if (!s || layer < 0 || layer >= s->n || hold < 1) return 0;
    s->t[layer].hold = hold;
    s->t[layer].offset = offset;
    return 1;
}

int sheet_hold(const WuSheet *s, int layer)
{
    if (!s || layer < 0 || layer >= s->n) return 0;
    return s->t[layer].hold;
}

int sheet_cell(const WuSheet *s, int layer, int frame)
{
    if (!s || layer < 0 || layer >= s->n) return 0;
    const Track *t = &s->t[layer];
    int f = frame - t->offset;
    if (f < 0) return 0;                      /* not started: hold drawing 0, do not go blank */
    return f / t->hold;                       /* floor for non-negative f, the same rule as wu_cut's quantiser */
}

unsigned sheet_dirty(const WuSheet *s, int frame)
{
    if (!s) return 0;
    unsigned bits = 0;
    for (int i = 0; i < s->n && i < 32; ++i)
        if (frame <= 0 || sheet_cell(s, i, frame) != sheet_cell(s, i, frame - 1)) bits |= 1u << i;
    return bits;
}

int sheet_drawings(const WuSheet *s, int layer, float seconds, float fps)
{
    if (!s || layer < 0 || layer >= s->n || !(seconds > 0.0f) || !(fps > 0.0f)) return 0;
    int frames = (int)(seconds * fps + 1e-4f);       /* same epsilon, same reason as wu_cut: float ticks truncate */
    if (frames < 1) return 0;
    /* count the changes rather than dividing: an offset that does not land on a hold boundary makes the first
       drawing shorter, and a division would quietly be wrong by one on short shots */
    int drawings = 1, prev = sheet_cell(s, layer, (int)(s->t[layer].offset > 0 ? s->t[layer].offset : 0));
    for (int f = (int)(s->t[layer].offset > 0 ? s->t[layer].offset : 0) + 1; f < frames; ++f) {
        int c = sheet_cell(s, layer, f);
        if (c != prev) { drawings++; prev = c; }
    }
    return drawings;
}

int sheet_drawings_all(const WuSheet *s, float seconds, float fps)
{
    int total = 0;
    for (int i = 0; i < (s ? s->n : 0); ++i) total += sheet_drawings(s, i, seconds, fps);
    return total;
}
