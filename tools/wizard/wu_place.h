/* wu_place.h -- cast placer (gap 4): catalog row -> model -> placed mesh.
 *
 * Catalog: assets/cast_catalog.txt, pipe rows
 *   id|name|franchise|debut|era|tier|tag|...|scale|notes   (scale = field 15)
 * Lookup by id, tag or name, case-insensitive. Model resolution follows
 * LINK_DEPOT: a downloaded real model in the local dir wins, the repo
 * stand-in <cast_dir>/<tag>.obj is the fallback; downloads never commit.
 *
 * Placement: scale to base_h * catalog scale, feet on ground_y, model
 * centre over (x,z), rotated about Y by heading (level spawn convention:
 * heading 0 faces +Z, pi/2 faces +X, as wu_level spawn headings give).
 * C11, no deps beyond libc/libm. */
#ifndef WU_PLACE_H
#define WU_PLACE_H
#include "wu_obj.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

typedef struct { char id[16], name[64], tag[64]; float scale; } WuCastRow;
typedef struct { WuCastRow *rows; int n, cap; } WuCatalog;

static inline int wu_catalog_load(const char *path, WuCatalog *c) {
    memset(c, 0, sizeof *c);
    FILE *f = fopen(path, "r"); if (!f) return -1;
    char line[2048];
    while (fgets(line, sizeof line, f)) {
        char *fld[24]; int nf = 0; fld[nf++] = line;
        for (char *p = line; *p && nf < 24; p++)
            if (*p == '|') { *p = 0; fld[nf++] = p + 1; }
        if (nf < 16 || !strcmp(fld[0], "id")) continue; /* header/short row */
        char *nl = strchr(fld[nf - 1], '\n'); if (nl) *nl = 0;
        if (c->n == c->cap) {
            int cap = c->cap ? c->cap * 2 : 64;
            WuCastRow *r = realloc(c->rows, (size_t)cap * sizeof *r);
            if (!r) { fclose(f); return -1; }
            c->rows = r; c->cap = cap;
        }
        WuCastRow *r = &c->rows[c->n++];
        snprintf(r->id, sizeof r->id, "%s", fld[0]);
        snprintf(r->name, sizeof r->name, "%s", fld[1]);
        snprintf(r->tag, sizeof r->tag, "%s", fld[6]);
        r->scale = (float)atof(fld[15]);
        if (r->scale <= 0) r->scale = 1.0f;
    }
    fclose(f);
    return c->n ? 0 : -1;
}
static inline void wu_catalog_free(WuCatalog *c) {
    free(c->rows); memset(c, 0, sizeof *c);
}
static inline int wu_cast_eq(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == *b;
}
static inline const WuCastRow *wu_catalog_find(const WuCatalog *c,
                                               const char *key) {
    for (int i = 0; i < c->n; i++)
        if (wu_cast_eq(c->rows[i].id, key) || wu_cast_eq(c->rows[i].tag, key) ||
            wu_cast_eq(c->rows[i].name, key))
            return &c->rows[i];
    return NULL;
}
/* Resolve a row to a model file. Returns 1 = local downloaded model,
 * 0 = repo stand-in, -1 = neither exists (out still holds stand-in path). */
static inline int wu_cast_model_path(const WuCastRow *r, const char *local_dir,
                                     const char *cast_dir, char *out, size_t cap) {
    if (local_dir && *local_dir) {
        snprintf(out, cap, "%s/%s.obj", local_dir, r->tag);
        FILE *f = fopen(out, "rb");
        if (f) { fclose(f); return 1; }
    }
    snprintf(out, cap, "%s/%s.obj", cast_dir, r->tag);
    FILE *f = fopen(out, "rb");
    if (f) { fclose(f); return 0; }
    return -1;
}

typedef struct {
    float scale;      /* model units -> world */
    float ox, oy, oz; /* world centre x, ground y, centre z */
    float cx, cy, cz; /* model centre x, min y, centre z */
    float ch, sh;     /* cos/sin of heading */
} WuPlacement;

static inline WuPlacement wu_place_at(const WuObj *o, float target_h,
                                      float x, float ground_y, float z,
                                      float heading) {
    WuPlacement p; float h = wu_obj_height(o);
    p.scale = h > 0 ? target_h / h : 1.0f;
    p.ox = x; p.oy = ground_y; p.oz = z;
    p.cx = (o->bmin[0] + o->bmax[0]) * 0.5f;
    p.cy = o->bmin[1];
    p.cz = (o->bmin[2] + o->bmax[2]) * 0.5f;
    p.ch = cosf(heading); p.sh = sinf(heading);
    return p;
}
/* Catalog-aware: target height is base_h times the row's catalog scale. */
static inline WuPlacement wu_place_cast(const WuObj *o, const WuCastRow *r,
                                        float base_h, float x, float ground_y,
                                        float z, float heading) {
    return wu_place_at(o, base_h * (r ? r->scale : 1.0f), x, ground_y, z,
                       heading);
}
static inline WuPlacement wu_place_ground(const WuObj *o, float target_h,
                                          float gx, float gz) {
    return wu_place_at(o, target_h, gx, 0.0f, gz, 0.0f);
}
static inline WuV3 wu_place_apply(WuPlacement p, WuV3 v) {
    float lx = (v.x - p.cx) * p.scale, lz = (v.z - p.cz) * p.scale;
    WuV3 r = { p.ox + lx * p.ch + lz * p.sh,
               p.oy + (v.y - p.cy) * p.scale,
               p.oz - lx * p.sh + lz * p.ch };
    return r;
}
#endif
