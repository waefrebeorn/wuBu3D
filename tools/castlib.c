/* castlib -- the character catalog -> (a) cast_looks.h for the cartoon pool, (b) one OBJ+MTL
   per character, (c) a manifest.

   The catalog is the document: assets/cast_catalog.txt, one row per character, pipe-delimited.
   The model is generated from the same CastLook the renderer uses, so the exported mesh and the
   on-screen body cannot drift apart. Copyrighted characters are recorded as reference/stand-ins:
   the mesh is an original blocky build in that character's palette and silhouette language, not a
   ripped scan. That is the honest provenance the film can state on screen.

   Usage: castlib [catalog.txt] [outdir]
*/
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>

#include "../src/wu_mesh.h"
#include "film_cast_body.h"

#define MAXF 17
#define MAXLINE 2048

typedef struct {
    char id[32], name[128], franchise[128], debut[32], era[64], tier[32], tag[64];
    unsigned char shirt[3], pants[3], hair[3], skin[3];
    int hs, face, mood, pattern;
    float scale;
    char notes[512];
} Row;

static int cmp_str(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

static int hex2int(const char *h, int n, int *out)
{
    if (n != 2) return -1;
    unsigned v = 0;
    for (int i = 0; i < 2; ++i) {
        char c = h[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        else return -1;
    }
    *out = (int)v;
    return 0;
}

static int color_rgb(const char *name, unsigned char out[3])
{
    static const struct { const char *n; unsigned char r, g, b; } t[] = {
        { "black", 24, 24, 28 }, { "gray", 120, 122, 130 }, { "grey", 120, 122, 130 },
        { "silver", 170, 174, 182 }, { "white", 242, 240, 232 }, { "bone", 226, 214, 190 },
        { "blond", 224, 190, 142 }, { "bald", 34, 28, 26 },
        { "red", 204, 42, 42 }, { "rust", 170, 82, 42 }, { "darkred", 120, 26, 30 }, { "maroon", 110, 28, 38 },
        { "orange", 236, 132, 40 }, { "amber", 232, 168, 52 }, { "yellow", 244, 206, 64 },
        { "gold", 224, 178, 64 }, { "green", 62, 150, 78 }, { "darkgreen", 34, 92, 62 },
        { "lime", 140, 200, 70 }, { "teal", 42, 144, 146 }, { "cyan", 78, 204, 214 },
        { "lightblue", 112, 172, 232 }, { "blue", 54, 92, 214 }, { "navy", 34, 54, 116 },
        { "purple", 124, 74, 178 }, { "violet", 124, 92, 190 }, { "pink", 234, 138, 168 },
        { "magenta", 210, 74, 150 }, { "brown", 124, 82, 54 }, { "tan", 196, 156, 112 },
        { "peach", 238, 188, 146 }, { "pale", 224, 214, 202 }, { "cream", 242, 232, 206 },
        { "olive", 112, 116, 58 }, { "transparent", 255, 255, 255 },
    };
    for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); ++i)
        if (strcasecmp(name, t[i].n) == 0) { out[0] = t[i].r; out[1] = t[i].g; out[2] = t[i].b; return 0; }
    /* deterministic fallback from the spelling, so an unknown colour still renders as a distinct body */
    unsigned h = 2166136261u;
    for (const char *p = name; *p; ++p) { h ^= (unsigned char)*p; h *= 16777619u; }
    out[0] = (unsigned char)(24 + (h & 228));
    h >>= 8;
    out[1] = (unsigned char)(24 + (h & 228));
    h >>= 8;
    out[2] = (unsigned char)(24 + (h & 228));
    return -1;
}

static int mkdir_p(const char *path)
{
    char tmp[1024];
    snprintf(tmp, sizeof tmp, "%s", path);
    size_t n = strlen(tmp);
    if (n == 0) return -1;
    for (size_t i = 1; i <= n; ++i) {
        if (i == n || tmp[i] == '/') {
            char save = tmp[i];
            tmp[i] = 0;
            if (mkdir(tmp, 0777) != 0 && errno != EEXIST) return -1;
            tmp[i] = save;
        }
    }
    return 0;
}

static int parse_row(char *line, Row *r)
{
    char *f[MAXF];
    int n = 0;
    char *p = line;
    while (n < MAXF - 1) {
        f[n++] = p;
        char *bar = strchr(p, '|');
        if (!bar) break;
        *bar = 0;
        p = bar + 1;
    }
    f[n] = 0;
    if (n < 16) return -1;
    snprintf(r->id, sizeof r->id, "%s", f[0]);
    snprintf(r->name, sizeof r->name, "%s", f[1]);
    snprintf(r->franchise, sizeof r->franchise, "%s", f[2]);
    snprintf(r->debut, sizeof r->debut, "%s", f[3]);
    snprintf(r->era, sizeof r->era, "%s", f[4]);
    snprintf(r->tier, sizeof r->tier, "%s", f[5]);
    snprintf(r->tag, sizeof r->tag, "%s", f[6]);
    if (color_rgb(f[7], r->shirt)) return -1;
    if (color_rgb(f[8], r->pants)) return -1;
    if (color_rgb(f[9], r->hair)) return -1;
    if (color_rgb(f[10], r->skin)) return -1;
    r->hs = atoi(f[11]);
    r->face = atoi(f[12]);
    r->mood = atoi(f[13]);
    r->pattern = atoi(f[14]);
    r->scale = strtof(f[15], NULL);
    snprintf(r->notes, sizeof r->notes, "%s", f[16]);
    return 0;
}

static void look_from_row(const Row *r, CastLook *l)
{
    memset(l, 0, sizeof *l);
    l->shirt[0] = r->shirt[0]; l->shirt[1] = r->shirt[1]; l->shirt[2] = r->shirt[2];
    l->pants[0] = r->pants[0]; l->pants[1] = r->pants[1]; l->pants[2] = r->pants[2];
    l->hair[0] = r->hair[0]; l->hair[1] = r->hair[1]; l->hair[2] = r->hair[2];
    l->skin[0] = r->skin[0]; l->skin[1] = r->skin[1]; l->skin[2] = r->skin[2];
    l->hair_style = r->hs;
    l->face = r->face;
    l->mood = r->mood;
    l->pattern = r->pattern;
}

static void export_obj(const char *obj_path, const char *mtl_path, const char *tag, const Mesh *m)
{
    FILE *o = fopen(obj_path, "w");
    FILE *t = fopen(mtl_path, "w");
    if (!o || !t) { if (o) fclose(o); if (t) fclose(t); return; }
    fprintf(t, "# castlib generated %s\nnewmtl default\nKd 0.8 0.8 0.8\n\n", tag);
    fprintf(o, "# castlib generated %s\nmtllib %s\no %s\n", tag, strrchr(mtl_path, '/') ? strrchr(mtl_path, '/') + 1 : mtl_path, tag);
    /* vertices: four per quad, no dedupe; the engine's OBJ round trip does the same */
    int base = 1;
    for (int i = 0; i < m->n; ++i) {
        const Quad *q = mesh_at(m, i);
        for (int k = 0; k < 4; ++k)
            fprintf(o, "v %.5f %.5f %.5f\n", q->v[k].x, q->v[k].y, q->v[k].z);
    }
    int cur = -1;
    for (int i = 0; i < m->n; ++i) {
        const Quad *q = mesh_at(m, i);
        int key = (q->col[0] << 16) | (q->col[1] << 8) | q->col[2];
        if (key != cur) {
            fprintf(o, "usemtl c_%02x%02x%02x\n", q->col[0], q->col[1], q->col[2]);
            fprintf(t, "newmtl c_%02x%02x%02x\nKd %.4f %.4f %.4f\n\n", q->col[0], q->col[1], q->col[2],
                    q->col[0] / 255.0, q->col[1] / 255.0, q->col[2] / 255.0);
            cur = key;
        }
        fprintf(o, "f %d %d %d %d\n", base, base + 1, base + 2, base + 3);
        base += 4;
    }
    fclose(o);
    fclose(t);
}

int main(int argc, char **argv)
{
    const char *cat = argc > 1 ? argv[1] : "assets/cast_catalog.txt";
    const char *outdir = argc > 2 ? argv[2] : "assets/cast_models";
    char header_path[1024], manifest_path[1024];
    snprintf(header_path, sizeof header_path, "%s", "tools/cast_looks.h");
    snprintf(manifest_path, sizeof manifest_path, "%s/manifest.csv", outdir);

    FILE *in = fopen(cat, "r");
    if (!in) { fprintf(stderr, "castlib: cannot open %s\n", cat); return 1; }
    Row rows[1024];
    int n = 0;
    char line[MAXLINE];
    while (n < 1024 && fgets(line, sizeof line, in)) {
        if (line[0] == '#' || line[0] == '\n' || strncmp(line, "id|", 3) == 0) continue;
        /* strip CR */
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0]) continue;
        if (parse_row(line, &rows[n]) != 0) {
            fprintf(stderr, "castlib: bad row %d: %.120s\n", n + 1, line);
            continue;
        }
        ++n;
    }
    fclose(in);
    if (n == 0) { fprintf(stderr, "castlib: no rows\n"); return 1; }

    char dir[1024];
    snprintf(dir, sizeof dir, "%s", outdir);
    mkdir_p(dir);

    FILE *h = fopen(header_path, "w");
    if (!h) { fprintf(stderr, "castlib: cannot write %s\n", header_path); return 1; }
    fprintf(h, "/* GENERATED by tools/castlib.c -- do not edit. %d characters from %s */\n", n, cat);
    fprintf(h, "#ifndef CAST_LOOKS_H\n#define CAST_LOOKS_H\n\n#include <string.h>\n#include \"film_cast.h\"\n\n");
    fprintf(h, "#define TOON_POOL_N %d\n\n", n);
    fprintf(h, "typedef struct {\n    const char *tag;\n    const char *name;\n    float scale;\n    CastLook look;\n} CastAsset;\n\n");
    fprintf(h, "static const CastAsset TOON_ASSETS[%d] = {\n", n);
    FILE *man = fopen(manifest_path, "w");
    if (man) fprintf(man, "id,name,tag,obj,scale,tier\n");
    for (int i = 0; i < n; ++i) {
        Row *r = &rows[i];
        CastLook l;
        look_from_row(r, &l);
        char obj[1024], mtl[1024];
        snprintf(obj, sizeof obj, "%s/%s.obj", outdir, r->tag);
        snprintf(mtl, sizeof mtl, "%s/%s.mtl", outdir, r->tag);
        Mesh m;
        mesh_init(&m);
        cast_build_body(&m, v3(0, 0, 0), r->scale, &l);
        export_obj(obj, mtl, r->tag, &m);
        mesh_free(&m);
        fprintf(h, "    { \"%s\", \"%s\", %.2ff, { .shirt = { %d, %d, %d }, .pants = { %d, %d, %d }, .hair = { %d, %d, %d }, .skin = { %d, %d, %d }, .hair_style = %d, .face = %d, .mood = %d, .pattern = %d } },\n",
                r->tag, r->name, r->scale,
                l.shirt[0], l.shirt[1], l.shirt[2],
                l.pants[0], l.pants[1], l.pants[2],
                l.hair[0], l.hair[1], l.hair[2],
                l.skin[0], l.skin[1], l.skin[2],
                l.hair_style, l.face, l.mood, l.pattern);
        if (man) fprintf(man, "%s,%s,%s,%s.obj,%.2f,%s\n", r->id, r->name, r->tag, r->tag, r->scale, r->tier);
    }
    fprintf(h, "};\n\nconst CastAsset *toon_asset_find(const char *tag)\n{\n    for (int i = 0; i < TOON_POOL_N; ++i)\n        if (strcmp(TOON_ASSETS[i].tag, tag) == 0) return &TOON_ASSETS[i];\n    return NULL;\n}\n\n#endif /* CAST_LOOKS_H */\n");
    fclose(h);
    if (man) fclose(man);

    printf("castlib: %d characters -> %s (%d OBJ/MTL pairs)\n", n, header_path, n);
    int classic = 0, meme = 0;
    for (int i = 0; i < n; ++i) {
        if (strcmp(rows[i].tier, "meme") == 0) ++meme; else ++classic;
    }
    printf("  classic/PS2-and-below: %d\n  meme/viral: %d\n", classic, meme);
    return 0;
}