/* wu_sheet — the exposure sheet: which DRAWING each layer is on, and therefore what can be skipped.

`wu_cut` owns one hold for the whole film, which is the right first cut and the wrong model for real limited
animation. An anime shot is not uniformly on twos: the body holds on threes while the hair and the effects run on
ones, and the contrast between them is exactly what reads as hand-made rather than as a low frame rate. One global
hold cannot express that, and it makes the renderer pay full price for a held drawing.

So this module is per layer: each layer has its own hold and its own offset (which frame its first drawing starts
on), and `sheet_dirty` answers the only question a renderer actually asks — *which layers changed since the last
frame* — as a bitmask. On threes a third of the pixels need recomputing; on a five-layer shot with three of them
held, most of the work disappears.

This is not a second copy of `cut_frame`'s arithmetic: the rule is the same one (floor the frame index by the hold,
same half-open convention), applied to an integer frame instead of a float time, because a sheet is addressed by
frame. When a caller has seconds, `frame = (int)(t * fps + 1e-4f)` is the same epsilon-for-the-same-reason as in
`wu_cut`. The two modules are adjacent by design and agree by construction, and both are tested at the boundary.

Opaque struct, allocation once in sheet_new, no includes beyond stdint.
*/
#ifndef WU_WU_SHEET_H
#define WU_WU_SHEET_H

typedef struct WuSheet WuSheet;

/* A sheet for `layers` tracks. Returns NULL when layers < 1. Every layer starts on ones at offset 0. */
WuSheet *sheet_new(int layers);
void     sheet_free(WuSheet *s);

int  sheet_layers(const WuSheet *s);

/* hold = frames each drawing is exposed for (1 ones, 2 twos, 3 threes); offset = the frame this layer's drawing 0
   starts on (a negative offset means the layer starts later and holds its first drawing until then).
   Returns 0 when the layer is out of range or hold < 1. */
int  sheet_set(WuSheet *s, int layer, int hold, int offset);
int  sheet_hold(const WuSheet *s, int layer);

/* Which drawing index is exposed on this layer at absolute frame `frame`. Negative frames and frames before the
   layer's offset both give drawing 0 — a layer that has not started holds its first drawing, it does not go blank. */
int  sheet_cell(const WuSheet *s, int layer, int frame);

/* Bit i set when layer i's drawing differs from the previous frame's: the per-layer skip test. At frame 0 every
   layer is dirty, because nothing has been drawn yet. */
unsigned sheet_dirty(const WuSheet *s, int frame);

/* How many DISTINCT drawings this layer shows across `seconds` at `fps` — the layer's cost. On ones that is the
   frame count, on threes a third of it, which is the number that justifies the whole module. */
int  sheet_drawings(const WuSheet *s, int layer, float seconds, float fps);

/* Sum over all layers: the total drawing count for the shot. A 24 fps second of ones+twos+threes is 44, not 72. */
int  sheet_drawings_all(const WuSheet *s, float seconds, float fps);

#endif /* WU_WU_SHEET_H */
