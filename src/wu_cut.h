/* wu_cut — the edit: a timeline of shots, and the arithmetic that turns a wall clock into (shot, local time).
 *
 * Every other module in this engine answers "what does this frame look like". This one answers "which frame is
 * this", which is the question a film actually starts with, and it is the piece the three reference shorts
 * needed and the engine did not have: they are 124-157 s of 3-5 s shots, and nothing here could assemble two
 * shots, let alone hold one on twos.
 *
 * The failure mode this module exists to prevent is boundary arithmetic. A cut at t = 1.0 s belongs to the
 * NEXT shot, not the previous one, and every "which shot am I in" bug in every editor has been that half-open
 * interval written the wrong way round. So shots are stored as [start, start + dur) and the search is written
 * to agree with that at the exact boundary — there is a test for t == 1.0 on the nose.
 *
 * The second thing it owns is HOLD: limited animation renders on twos and threes, and a frame that is held is
 * a frame that does not need to be rendered at all. cut_frame() and cut_changed() are what a renderer calls to
 * skip that work, which on threes is two thirds of the film.
 *
 * Opaque struct, no dependencies, allocation once in cut_new.
 */
#ifndef WU_CUT_H
#define WU_CUT_H

typedef struct WuCut WuCut;

/* A cut owns its shots. cap is the number of shots it can ever hold (no reallocation mid-edit). */
WuCut *cut_new(int cap);
void   cut_free(WuCut *c);

/* Append a shot of dur_s seconds that updates every `hold` frames (1 = on ones, 2 = on twos, 3 = on threes).
   Returns the shot's index, or -1 when full or when dur_s <= 0. */
int    cut_add(WuCut *c, float dur_s, int hold);
int    cut_reserve(WuCut *c, int ncap);   /* grow only; 0 = already big enough, 1 = grown, -1 = out of memory */
int    cut_count(const WuCut *c);
float  cut_total(const WuCut *c);
float  cut_duration(const WuCut *c, int i);
/* The hold of shot i (1 = on ones, 2 = on twos, 3 = on threes); 1 when i is out of range. An editor needs to read
   back what it wrote, and "how many frames does this shot actually spend" is the question an editor asks most. */
int    cut_hold(const WuCut *c, int i);

/* Which shot is live at t seconds: index, or -1 past the end / before the start. t == a shot's start belongs
   to that shot; t == the total length belongs to nothing. */
int    cut_index_at(const WuCut *c, float t);
/* Seconds into the live shot (0 when t is out of range). */
float  cut_local_at(const WuCut *c, float t);
/* Seconds remaining in the live shot (0 when out of range) — what a shot-list scheduler wants. */
float  cut_remaining_at(const WuCut *c, float t);

/* The quantised frame of the live shot: floor(local * fps), then snapped down to the shot's hold. Two
   different t values inside the same hold give the same number, which is the whole point. */
int    cut_frame(const WuCut *c, float t, float fps);
/* True when this t starts a NEW update for the live shot — the renderer's skip test. */
int    cut_changed(const WuCut *c, float t, float fps);

/* Editing: move a boundary without rebuilding the list. Later shots shift; returns 0 if i is out of range. */
int    cut_set_duration(WuCut *c, int i, float dur_s);
int    cut_set_hold(WuCut *c, int i, int hold);

#endif
