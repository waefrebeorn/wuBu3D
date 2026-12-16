/* wu_dae.h -- DAE (Collada) skin bridge to src/wu_skin.c. C11, no deps.
 *
 * wu_dae_scan: quick audit (has_skin, joint-node count, vcount entries).
 * wu_dae_skin_load: the real bridge. Parses the first <skin> controller:
 * joint names in <joints> JOINT-input order (the order vertex_weights
 * indices refer to -- NOT scene node order), inverse bind matrices,
 * bind_shape_matrix, and vertex_weights expanded to dense W[nverts*njoints],
 * the exact layout skin_repair_classified / skin_lbs / skin_dqs consume.
 *
 * Scan-v3 classification is preserved, not repaired here: a vertex whose
 * entries are all valid but sum to zero (incl. vcount 0, or only joint -1
 * bind-shape refs) stays a zero row and counts in zero_valid; a vertex with
 * an invalid entry (joint out of range other than -1, weight index out of
 * range, NaN/inf/negative weight) counts in invalid and its row carries a
 * NaN/negative marker so skin_repair_classified repairs it by distance.
 * Matrices are copied row-major exactly as written in the file.
 * Returns 0 ok, -1 unreadable, -2 no skin controller / malformed skin. */
#ifndef WU_DAE_H
#define WU_DAE_H
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

typedef struct { char joints[128][64]; int njoints; long vcount_count; int has_skin; } WuDaeInfo;

typedef struct {
    char (*joints)[64]; int njoints;   /* JOINT-input order */
    float *inv_bind;                   /* njoints*16, identity if absent */
    float bind_shape[16]; int has_bind_shape;
    float *W; int nverts;              /* dense nverts*njoints */
    int zero_valid, invalid, bind_ref; /* per-vertex counts; bind_ref = -1 entries */
} WuDaeSkin;

static inline char *wu_dae_read(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); return NULL; }
    char *d = malloc((size_t)sz + 1); if (!d) { fclose(f); return NULL; }
    if (sz && fread(d, 1, (size_t)sz, f) != (size_t)sz) { fclose(f); free(d); return NULL; }
    fclose(f); d[sz] = 0; return d;
}

/* attribute value inside one tag [tag, tag_end): attr="value" -> buf, 1 ok */
static inline int wu_dae_attr(const char *tag, const char *tag_end, const char *attr,
                              char *buf, size_t cap) {
    size_t alen = strlen(attr);
    for (const char *p = tag; p + alen + 2 < tag_end; p++) {
        if (!strncmp(p, attr, alen) && p[alen] == '=' && p[alen + 1] == '"') {
            const char *v = p + alen + 2, *q = strchr(v, '"');
            if (!q || q > tag_end || (size_t)(q - v) >= cap) return 0;
            memcpy(buf, v, (size_t)(q - v)); buf[q - v] = 0; return 1;
        }
    }
    return 0;
}

/* In [begin,end), find <input semantic="SEM" ...>: source id (no '#') + offset. */
static inline int wu_dae_input(const char *begin, const char *end, const char *sem,
                               char *src, size_t cap, int *offset) {
    const char *p = begin;
    while (p < end && (p = strstr(p, "<input")) && p < end) {
        const char *te = strchr(p, '>'); if (!te || te > end) return 0;
        char s[64], off[16];
        if (wu_dae_attr(p, te, "semantic", s, sizeof s) && !strcmp(s, sem)) {
            if (!wu_dae_attr(p, te, "source", src, cap)) return 0;
            if (src[0] == '#') memmove(src, src + 1, strlen(src));
            *offset = wu_dae_attr(p, te, "offset", off, sizeof off) ? atoi(off) : 0;
            return 1;
        }
        p = te + 1;
    }
    return 0;
}

/* Text of <tag ...>text</tag> for the <source id="id">, or first such tag in
   [begin,end) when id is NULL. Returns malloc'd text or NULL. */
static inline char *wu_dae_array_text(const char *doc, const char *begin, const char *end,
                                      const char *id, const char *tag) {
    const char *scope = begin;
    if (id) {
        char pat[160]; snprintf(pat, sizeof pat, "id=\"%s\"", id);
        scope = strstr(doc, pat); if (!scope) return NULL;
        end = scope + 65536; /* arrays live inside their source; bound the hunt */
    }
    char open[32]; snprintf(open, sizeof open, "<%s", tag);
    size_t olen = strlen(open);
    const char *p = scope;
    while ((p = strstr(p, open)) && p <= end) {
        char c = p[olen]; /* exact tag: <v> must not match <vcount> */
        if (c == '>' || c == ' ' || c == '\t' || c == '\n' || c == '\r') break;
        p += olen;
    }
    if (!p || p > end) return NULL;
    const char *gt = strchr(p, '>'); if (!gt) return NULL;
    char close[32]; snprintf(close, sizeof close, "</%s>", tag);
    const char *q = strstr(gt, close); if (!q) return NULL;
    size_t n = (size_t)(q - gt - 1);
    char *out = malloc(n + 1); if (!out) return NULL;
    memcpy(out, gt + 1, n); out[n] = 0; return out;
}

static inline int wu_dae_floats(const char *text, float **out) {
    int n = 0, cap = 0; *out = NULL;
    const char *p = text;
    while (*p) {
        char *e; double v = strtod(p, &e);
        if (e == p) { p++; continue; }
        if (n == cap) { cap = cap ? cap * 2 : 256; *out = realloc(*out, (size_t)cap * sizeof **out); if (!*out) return -1; }
        (*out)[n++] = (float)v; p = e;
    }
    return n;
}

static inline void wu_dae_identity(float m[16]) {
    memset(m, 0, 16 * sizeof *m); m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static inline void wu_dae_skin_free(WuDaeSkin *s) {
    if (!s) return;
    free(s->joints); free(s->inv_bind); free(s->W); memset(s, 0, sizeof *s);
}

static inline int wu_dae_skin_load(const char *path, WuDaeSkin *out) {
    memset(out, 0, sizeof *out);
    wu_dae_identity(out->bind_shape);
    char *doc = wu_dae_read(path); if (!doc) return -1;
    const char *skin = strstr(doc, "<skin");
    const char *skin_end = skin ? strstr(skin, "</skin>") : NULL;
    if (!skin || !skin_end) { free(doc); return -2; }
    int rc = -2;
    char *names = NULL, *ibm_text = NULL, *w_text = NULL;
    float *weights = NULL; int nweights = 0;

    /* bind_shape_matrix (optional) */
    char *bs = wu_dae_array_text(doc, skin, skin_end, NULL, "bind_shape_matrix");
    if (bs) {
        float *v = NULL; int n = wu_dae_floats(bs, &v);
        if (n >= 16) { memcpy(out->bind_shape, v, 16 * sizeof *v); out->has_bind_shape = 1; }
        free(v); free(bs);
    }

    /* <joints> inputs: JOINT names + INV_BIND_MATRIX, by source id */
    const char *joints_el = strstr(skin, "<joints");
    const char *joints_end = joints_el ? strstr(joints_el, "</joints>") : NULL;
    char jsrc[128] = "", isrc[128] = ""; int dummy = 0;
    if (joints_el && joints_end && joints_end < skin_end) {
        wu_dae_input(joints_el, joints_end, "JOINT", jsrc, sizeof jsrc, &dummy);
        wu_dae_input(joints_el, joints_end, "INV_BIND_MATRIX", isrc, sizeof isrc, &dummy);
    }
    names = wu_dae_array_text(doc, skin, skin_end, jsrc[0] ? jsrc : NULL, "Name_array");
    if (!names) names = wu_dae_array_text(doc, skin, skin_end, jsrc[0] ? jsrc : NULL, "IDREF_array");
    if (!names) goto done;
    {
        int cap = 0; const char *p = names;
        while (*p) {
            while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
            if (!*p) break;
            const char *q = p;
            while (*q && *q != ' ' && *q != '\t' && *q != '\n' && *q != '\r') q++;
            if (out->njoints == cap) {
                cap = cap ? cap * 2 : 32;
                out->joints = realloc(out->joints, (size_t)cap * sizeof *out->joints);
                if (!out->joints) goto done;
            }
            size_t len = (size_t)(q - p); if (len > 63) len = 63;
            memcpy(out->joints[out->njoints], p, len); out->joints[out->njoints][len] = 0;
            out->njoints++; p = q;
        }
    }
    if (!out->njoints) goto done;

    out->inv_bind = malloc((size_t)out->njoints * 16 * sizeof *out->inv_bind);
    if (!out->inv_bind) goto done;
    for (int i = 0; i < out->njoints; i++) wu_dae_identity(out->inv_bind + i * 16);
    if (isrc[0]) {
        ibm_text = wu_dae_array_text(doc, skin, skin_end, isrc, "float_array");
        if (!ibm_text) goto done;
        float *v = NULL; int n = wu_dae_floats(ibm_text, &v);
        if (n < out->njoints * 16) { free(v); goto done; } /* present but short: malformed */
        memcpy(out->inv_bind, v, (size_t)out->njoints * 16 * sizeof *v);
        free(v);
    }

    /* <vertex_weights count="N"> JOINT/WEIGHT inputs (offsets may be swapped) */
    const char *vw = strstr(skin, "<vertex_weights");
    const char *vw_end = vw ? strstr(vw, "</vertex_weights>") : NULL;
    if (!vw || !vw_end || vw_end > skin_end) goto done;
    {
        const char *te = strchr(vw, '>'); char cnt[32];
        if (!te || !wu_dae_attr(vw, te, "count", cnt, sizeof cnt)) goto done;
        out->nverts = atoi(cnt);
        if (out->nverts < 0) goto done;
    }
    char wsrc[128] = ""; int joff = 0, woff = 1;
    if (!wu_dae_input(vw, vw_end, "JOINT", jsrc, sizeof jsrc, &joff)) goto done;
    if (!wu_dae_input(vw, vw_end, "WEIGHT", wsrc, sizeof wsrc, &woff)) goto done;
    int stride = (joff > woff ? joff : woff) + 1;
    w_text = wu_dae_array_text(doc, skin, skin_end, wsrc, "float_array");
    if (!w_text) goto done;
    nweights = wu_dae_floats(w_text, &weights);
    if (nweights < 0) goto done;

    char *vc_text = wu_dae_array_text(doc, vw, vw_end, NULL, "vcount");
    char *v_text = wu_dae_array_text(doc, vw, vw_end, NULL, "v");
    if (!vc_text || !v_text) { free(vc_text); free(v_text); goto done; }
    out->W = calloc((size_t)(out->nverts ? out->nverts : 1) * (size_t)out->njoints, sizeof *out->W);
    if (!out->W) { free(vc_text); free(v_text); goto done; }
    {
        const char *vcp = vc_text, *vp = v_text; int ok = 1;
        for (int i = 0; i < out->nverts && ok; i++) {
            char *e; long vc = strtol(vcp, &e, 10);
            if (e == vcp || vc < 0) { ok = 0; break; }
            vcp = e;
            float *row = out->W + (size_t)i * (size_t)out->njoints;
            int bad = 0; double sum = 0;
            for (long k = 0; k < vc; k++) {
                long idx[8] = {0};
                if (stride > 8) { ok = 0; break; }
                for (int s = 0; s < stride; s++) {
                    idx[s] = strtol(vp, &e, 10);
                    if (e == vp) { ok = 0; break; }
                    vp = e;
                }
                if (!ok) break;
                long j = idx[joff], wi = idx[woff];
                if (j == -1) { out->bind_ref++; continue; } /* bind-shape ref: valid, no influence */
                if (j < 0 || j >= out->njoints || wi < 0 || wi >= nweights) { bad = 1; continue; }
                float w = weights[wi];
                if (!isfinite(w) || w < 0) bad = 1;
                row[j] += w; sum += w;
            }
            if (!ok) break;
            if (bad) {
                out->invalid++;
                int marked = 0;
                for (int j = 0; j < out->njoints; j++)
                    if (!isfinite(row[j]) || row[j] < 0) marked = 1;
                if (!marked) row[0] = NAN;
            } else if (sum == 0) out->zero_valid++;
        }
        free(vc_text); free(v_text);
        if (!ok) goto done;
    }
    rc = 0;
done:
    free(names); free(ibm_text); free(w_text); free(weights); free(doc);
    if (rc) wu_dae_skin_free(out);
    return rc;
}

static inline int wu_dae_scan(const char *path, WuDaeInfo *out) {
    memset(out, 0, sizeof *out);
    char *d = wu_dae_read(path); if (!d) return -1;
    out->has_skin = strstr(d, "<skin") != NULL;
    const char *p = d;
    while ((p = strstr(p, "<node")) && out->njoints < 128) {
        const char *id = strstr(p, "id=\""); const char *end = strchr(p, '>');
        if (id && end && id < end) { id += 4; const char *q = strchr(id, '"');
            if (q && (size_t)(q - id) < 64) { memcpy(out->joints[out->njoints], id, (size_t)(q - id)); out->joints[out->njoints][q - id] = 0; out->njoints++; } }
        p = end ? end + 1 : p + 5;
    }
    const char *vc = strstr(d, "<vcount>");
    if (vc) { vc += 8; while (*vc && *vc != '<') { char *e; (void)strtol(vc, &e, 10); if (e == vc) break; out->vcount_count++; vc = e; } }
    free(d); return 0;
}
#endif
