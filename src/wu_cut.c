/* wu_cut implementation. */
#include "wu_cut.h"
#include "wu_cartoon.h"   /* hold_time: the one hold quantization (see cut_frame) */
#include <stdlib.h>
#include <string.h>

struct Shot {
    float dur;
    float start;
    int hold;
};

struct WuCut {
    int cap;
    int n;
    float total;
    struct Shot *s;
};

WuCut *cut_new(int cap)
{
    if (cap <= 0) return NULL;
    WuCut *c = (WuCut *)calloc(1, sizeof(*c));
    if (!c) return NULL;
    c->s = (struct Shot *)calloc((size_t)cap, sizeof(*c->s));
    if (!c->s) { free(c); return NULL; }
    c->cap = cap;
    return c;
}


/* Growth exists so a film's length is not a number somebody had to guess when they called cut_new. The shot list and
   the cut list must grow together -- the cut is the authority on time, so a shot with no cut (or a cut with no shot)
   is a desync that renders as a film of the wrong length with nothing reporting it. Allocation failure is the only
   remaining refusal, and it is loud. */
int cut_reserve(WuCut *c, int ncap)
{
    if (!c || ncap <= c->cap) return 0;
    struct Shot *ns = (struct Shot *)realloc(c->s, (size_t)ncap * sizeof(*ns));
    if (!ns) return -1;
    memset(ns + c->cap, 0, (size_t)(ncap - c->cap) * sizeof(*ns));
    c->s = ns;
    c->cap = ncap;
    return 1;
}
 void cut_free(WuCut *c)
{
    if (!c) return;
    free(c->s);
    free(c);
}

int cut_add(WuCut *c, float dur_s, int hold)
{
    if (!c || c->n >= c->cap || !(dur_s > 0.0f)) return -1;
    int i = c->n++;
    c->s[i].dur = dur_s;
    c->s[i].start = c->total;
    c->s[i].hold = hold < 1 ? 1 : hold;
    c->total += dur_s;
    return i;
}

int cut_count(const WuCut *c) { return c ? c->n : 0; }
float cut_total(const WuCut *c) { return c ? c->total : 0.0f; }

int    cut_hold(const WuCut *c, int i)
{
    if (!c || i < 0 || i >= c->n) return 1;
    return c->s[i].hold;
}

float  cut_duration(const WuCut *c, int i)
{
    if (!c || i < 0 || i >= c->n) return 0.0f;
    return c->s[i].dur;
}

int cut_index_at(const WuCut *c, float t)
{
    if (!c || c->n == 0 || !(t >= 0.0f) || t >= c->total) return -1;
    /* binary search for the last shot whose start <= t. Written this way so t == start lands on the shot
       that begins there, which is the half-open [start, start+dur) convention made executable. */
    int lo = 0, hi = c->n - 1;
    while (lo < hi) {
        int mid = lo + (hi - lo + 1) / 2;
        if (c->s[mid].start <= t) lo = mid;
        else hi = mid - 1;
    }
    return lo;
}

float cut_local_at(const WuCut *c, float t)
{
    int i = cut_index_at(c, t);
    if (i < 0) return 0.0f;
    float v = t - c->s[i].start;
    return v < 0.0f ? 0.0f : (v > c->s[i].dur ? c->s[i].dur : v);
}

float cut_remaining_at(const WuCut *c, float t)
{
    int i = cut_index_at(c, t);
    if (i < 0) return 0.0f;
    return c->s[i].dur - cut_local_at(c, t);
}

int cut_frame(const WuCut *c, float t, float fps)
{
    int i = cut_index_at(c, t);
    if (i < 0 || !(fps > 0.0f)) return -1;
    float local = cut_local_at(c, t);
    /* The epsilon is not cosmetic. local is a float, so a tick that should land exactly on frame 3 computes
       0.0833333 * 24 = 1.9999999 and truncates to 1 — the frame index then wobbles between neighbours and
       cut_changed() reports an update on nearly every tick. 1e-4 of a frame is far below one sample and far
       above float error at these magnitudes. */
    int f = (int)(local * fps + 1e-4f);
    int hold = c->s[i].hold;
    /* the snap IS hold_time (wu_cartoon): one definition of "the drawing this
       tick belongs to", shared with every other hold consumer. The +1e-4 on
       the way back undoes the q/fps rounding so the integer is exact. */
    if (hold > 1) f = (int)(hold_time(local, fps, hold) * fps + 1e-4f);
    return f;
}

int cut_changed(const WuCut *c, float t, float fps)
{
    if (!c || !(fps > 0.0f)) return 0;
    int f = cut_frame(c, t, fps);
    if (f < 0) return 0;
    int i = cut_index_at(c, t);
    float step = 1.0f / fps;
    /* an update is "the quantised frame is not the one we showed a frame ago". Testing `f == 0` instead was
       wrong: frame 0 spans the whole first hold, so on twos it fired for BOTH of the first two ticks and
       reported 17 renders in a second instead of 12. */
    if (t - step < c->s[i].start) return 1;    /* the shot's first update, wherever the hold falls */
    return cut_frame(c, t - step, fps) != f;
}

int cut_set_duration(WuCut *c, int i, float dur_s)
{
    if (!c || i < 0 || i >= c->n || !(dur_s > 0.0f)) return 0;
    c->s[i].dur = dur_s;
    /* re-lay the timeline from i forward: the total and every later start depend on this one number */
    float t = c->s[i].start;
    for (int k = i; k < c->n; ++k) {
        c->s[k].start = t;
        t += c->s[k].dur;
    }
    c->total = t;
    return 1;
}

int cut_set_hold(WuCut *c, int i, int hold)
{
    if (!c || i < 0 || i >= c->n) return 0;
    c->s[i].hold = hold < 1 ? 1 : hold;
    return 1;
}

/* ---------------------------------------------------------------- the sampling plan

   The frame arithmetic here goes through cut_index_at instead of open-coding floor(start * fps) + k. A plan that
   repeats the boundary rule by hand is a second opinion about which frame belongs to which shot, and the one bug
   this module exists to prevent is exactly a half-open interval written the wrong way round. The estimate is only
   ever wrong by float rounding at a boundary, so a couple of correction steps settle it and the result is checked
   with the same function the renderer calls. */

static long cut_frames_total(const WuCut *c, float fps)
{
    long n = (long)(c->total * fps + 0.5f);
    return n > 0 ? n : 0;
}

int cut_shot_first(const WuCut *c, float fps, int i)
{
    if (!c || !(fps > 0.0f) || i < 0 || i >= c->n) return -1;
    long last = cut_frames_total(c, fps);
    int f = (int)(c->s[i].start * fps + 0.5f);
    if (f < 0) f = 0;
    const int nudge_max = 4; /* frame-nudge search bound: both passes */
    for (int g = 0; g < nudge_max && f > 0 && cut_index_at(c, (float)(f - 1) / fps) == i; ++g) --f;
    for (int g = 0; g < nudge_max && (long)f < last && cut_index_at(c, (float)f / fps) != i; ++g) ++f;
    if ((long)f >= last || cut_index_at(c, (float)f / fps) != i) return -1;
    return f;
}

int cut_shot_frames(const WuCut *c, float fps, int i)
{
    int f = cut_shot_first(c, fps, i);
    if (f < 0) return 0;
    long last = cut_frames_total(c, fps);
    int n = 0;
    while ((long)(f + n) < last && cut_index_at(c, (float)(f + n) / fps) == i) ++n;
    return n;
}

int cut_plan(const WuCut *c, float fps, int per_shot, int *out, int max)
{
    if (!c || !out || max <= 0 || per_shot < 1 || !(fps > 0.0f)) return -1;
    int n = 0;
    for (int i = 0; i < c->n && n < max; ++i) {
        int first = cut_shot_first(c, fps, i);
        int nf = cut_shot_frames(c, fps, i);
        if (first < 0 || nf <= 0) continue;          /* a shot with no frame cannot be sampled */
        int take = per_shot < nf ? per_shot : nf;
        for (int j = 0; j < take && n < max; ++j) {
            /* spread over the shot with both ends included: take == 1 lands in the middle, where a shot is most
               itself, and take == nf is every frame, in order */
            int idx = take == 1 ? nf / 2 : (int)((long)j * (long)(nf - 1) / (long)(take - 1));
            out[n++] = first + idx;
        }
    }
    return n;
}
