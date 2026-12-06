#include <stdio.h>
/* wu_film — see wu_film.h. */
#include <math.h>
#include "wu_film.h"
#include "wu_place.h"
#include "wu_mixspec.h"
#include "wu_loudness.h"

#include "wu_film_local.h"

WuFilm *film_new(int cap, float fps)
{
    if (cap < 1 || !(fps > 0.0f)) return NULL;
    WuFilm *f = calloc(1, sizeof(*f));
    if (!f) return NULL;
    f->cut = cut_new(cap);
    f->shots = calloc((size_t)cap, sizeof(FilmShot));
    if (!f->cut || !f->shots) { cut_free(f->cut); free(f->shots); free(f); return NULL; }
    f->fps = fps;
    f->cap = cap;
    return f;
}

float film_start_of(const WuFilm *f, int i)
{
    if (!f || i <= 0) return 0.0f;
    float t = 0.0f;
    for (int k = 0; k < i; ++k) t += film_duration_of(f, k);
    return t;
}

int film_event_add(WuFilm *f, float t, int kind, float gain)
{
    if (!f || f->nev >= WU_EVENT_CAP || !(t >= 0.0f)) return -1;
    int i = f->nev;
    while (i > 0 && f->ev[i - 1].t > t) { f->ev[i] = f->ev[i - 1]; --i; }
    f->ev[i].t = t;
    f->ev[i].kind = kind;
    f->ev[i].gain = gain < 0.0f ? 0.0f : (gain > 1.0f ? 1.0f : gain);
    f->ev[i].x = f->ev[i].y = f->ev[i].z = 0.0f;
    return f->nev++;
}

int film_event_count(const WuFilm *f) { return f ? f->nev : 0; }

int film_event_set_pos(WuFilm *f, int i, float x, float y, float z)
{
    if (!f || i < 0 || i >= f->nev) return 0;
    f->ev[i].x = x; f->ev[i].y = y; f->ev[i].z = z;
    return 1;
}

int film_event_get_pos(const WuFilm *f, int i, float *x, float *y, float *z)
{
    if (!f || i < 0 || i >= f->nev) return 0;
    if (x) *x = f->ev[i].x;
    if (y) *y = f->ev[i].y;
    if (z) *z = f->ev[i].z;
    return 1;
}

int film_event_get(const WuFilm *f, int i, float *t, int *kind, float *gain)
{
    if (!f || i < 0 || i >= f->nev) return 0;
    if (t) *t = f->ev[i].t;
    if (kind) *kind = f->ev[i].kind;
    if (gain) *gain = f->ev[i].gain;
    return 1;
}

void film_free(WuFilm *f)
{
    if (!f) return;
    cut_free(f->cut);
    free(f->shots);
    free(f);
}

/* A film's shot list is sized at creation and does not grow, so a caller that adds one shot too many gets -1 -- and
   almost no caller checks it. That is the "reader with no writer" failure in reverse: a *writer that fails* with no
   reporter looks exactly like a film that simply had fewer shots, and the render comes out short with every assertion
   passing. Counted and reported once on stderr instead. Growth is the real fix and needs the cut list to grow in step;
   until then the limit is loud. */
static int g_film_refused;

int film_refused_shots(void) { return g_film_refused; }

int film_add(WuFilm *f, float dur_s, int hold, const FilmShot *shot)
{
    if (!f || !shot) return -1;
    if (f->n >= f->cap) {
        /* grow instead of refusing: the length of a film is a property of its script, not of the number somebody
           passed to film_new. Both lists grow together, cut first — if the cut list cannot grow and the shot list
           could, the two would disagree about how many shots exist, which is the desync this pairing exists to
           prevent. */
        int ncap = f->cap < FILM_MIN_CAPACITY ? FILM_FIRST_CAPACITY : f->cap * 2;
        if (cut_reserve(f->cut, ncap) < 0) {
            if (g_film_refused++ == 0)
                fprintf(stderr, "wu_film: out of memory growing the record past %d shots\n", f->cap);
            return -1;
        }
        FilmShot *ns = (FilmShot *)realloc(f->shots, (size_t)ncap * sizeof(*ns));
        if (!ns) {
            if (g_film_refused++ == 0)
                fprintf(stderr, "wu_film: out of memory growing the record past %d shots\n", f->cap);
            return -1;
        }
        memset(ns + f->cap, 0, (size_t)(ncap - f->cap) * sizeof(*ns));
        f->shots = ns;
        f->cap = ncap;
    }
    /* the cut is the authority on time: if it refuses the duration, the film refuses the shot, so the two lists can
       never disagree about how many shots exist */
    int idx = cut_add(f->cut, dur_s, hold);
    if (idx < 0) return -1;
    f->shots[f->n] = *shot;
    return f->n++;
}

int film_caption(WuFilm *f, const char *text, float t0, float dur)
{
    if (!f || !text || !*text || dur <= 0.0f || t0 < 0.0f) return -1;
    if (f->ncues >= WU_CAPTION_CAP) return -1;
    CaptionCue *c = &f->cues[f->ncues];
    size_t len = strlen(text);
    if (len >= WU_CAPTION_MAX_CHARS) len = WU_CAPTION_MAX_CHARS - 1;
    memcpy(c->text, text, len);
    c->text[len] = '\0';
    c->t0 = t0;
    c->t1 = t0 + dur;
    return f->ncues++;
}

int film_caption_count(const WuFilm *f) { return f ? f->ncues : 0; }

const char *film_caption_at(const WuFilm *f, float t, float *alpha)
{
    if (alpha) *alpha = 0.0f;
    if (!f) return NULL;
    /* The LAST cue that contains t wins the "active" slot, and the ramp is applied to its tail only: a caption that
       faded in would pop at every cut, and the reference films never fade a word in — they cut to it. */
    const CaptionCue *hit = NULL;
    for (int i = 0; i < f->ncues; ++i) {
        const CaptionCue *c = &f->cues[i];
        if (t >= c->t0 && t < c->t1) hit = c;
    }
    if (!hit) return NULL;
    if (alpha) {
        const float tail = CAPTION_FADE_TAIL_S;
        float left = hit->t1 - t;
        *alpha = left < tail ? (left / tail) : 1.0f;
        if (*alpha < 0.0f) *alpha = 0.0f;
    }
    return hit->text;
}

int   film_count(const WuFilm *f) { return f ? f->n : 0; }
const WuCut *film_cut(const WuFilm *f) { return f ? f->cut : NULL; }
float film_duration(const WuFilm *f) { return f ? cut_total(f->cut) : 0.0f; }
int   film_fps(const WuFilm *f) { return f ? (int)(f->fps + 0.5f) : 0; }

float film_duration_of(const WuFilm *f, int i)
{
    if (!f || i < 0 || i >= f->n) return 0.0f;
    return cut_duration(f->cut, i);
}

void film_shot_light(const WuFilm *f, int i, float *strength, float *dist,
                     float key[3], float fill[3], float rim[3])
{
    FilmShot s;
    /* defaults: a neutral three-point at 8 m — the values film_cut had to arrive at by rendering three times */
    float st = DEFAULT_LIGHT_STRENGTH, ds = DEFAULT_LIGHT_DIST_M;
    float kc[3] = { 1.00f, DEFAULT_KEY_G, DEFAULT_KEY_B }, fc[3] = { DEFAULT_FILL_R, DEFAULT_FILL_G, 1.00f }, rc[3] = { 1.00f, DEFAULT_RIM_G, DEFAULT_RIM_B };
    if (f && i >= 0 && i < f->n && film_shot(f, i, &s)) {
        if (s.light.strength > 0.0f) st = s.light.strength;
        if (s.light.dist > 0.0f) ds = s.light.dist;
        for (int c = 0; c < RGB_CHANNELS; ++c) {
            if (s.light.key[c] > 0.0f) kc[c] = s.light.key[c];
            if (s.light.fill[c] > 0.0f) fc[c] = s.light.fill[c];
            if (s.light.rim[c] > 0.0f) rc[c] = s.light.rim[c];
        }
    }
    if (strength) *strength = st;
    if (dist) *dist = ds;
    if (key) for (int c = 0; c < RGB_CHANNELS; ++c) key[c] = kc[c];
    if (fill) for (int c = 0; c < RGB_CHANNELS; ++c) fill[c] = fc[c];
    if (rim) for (int c = 0; c < RGB_CHANNELS; ++c) rim[c] = rc[c];
}

int film_hold_of(const WuFilm *f, int i)
{
    if (!f || i < 0 || i >= f->n) return 1;
    return cut_hold(f->cut, i);
}

int film_shot(const WuFilm *f, int i, FilmShot *out)
{
    if (!f || !out || i < 0 || i >= f->n) return 0;
    *out = f->shots[i];
    return 1;
}

FilmFrame film_at(const WuFilm *f, float t)
{
    FilmFrame r = { -1, 0, 0, 0.0f };
    if (!f) return r;
    int i = cut_index_at(f->cut, t);
    if (i < 0) return r;
    r.shot = i;
    r.frame = cut_frame(f->cut, t, f->fps);
    r.changed = cut_changed(f->cut, t, f->fps);
    r.local = cut_local_at(f->cut, t);
    return r;
}

float film_cue_duration(const WuFilm *f, int i)
{
    if (!f || i < 0 || i >= f->n) return 0.0f;
    switch (f->shots[i].cue) {
    case WU_CUE_THUD:   return THUD_DURATION_S;
    case WU_CUE_WHOOSH: return WHOOSH_DURATION_S;
    case WU_CUE_TICK:   return TICK_DURATION_S;
    case WU_CUE_HALL:   return 2.00f;
    default:            return 0.0f;
    }
}

