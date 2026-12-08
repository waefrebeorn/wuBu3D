/* wu_mesh OBJ I/O — split out of the 461-line wu_mesh.c.

   Split by job, not by line count: topology, OBJ I/O, simplification and primitive construction were four unrelated
   pieces of code sharing one translation unit, so editing a constructor rebuilt the QEM solver and a reader of
   mesh_weld scrolled past six primitives. Declarations stay in wu_mesh.h (the mesh module's contract); each unit
   includes only what it uses.

   The QEM helpers (`SVtx`, `quadric_plane`, `quadric_error`, `tri_quadric`) moved here with `mesh_simplify`: they were
   file-static in the middle of the core, which is exactly why the first attempt at this split failed to compile — the
   solver was never self-contained, it only looked that way from inside one file. */
#define _POSIX_C_SOURCE 200809L
#include "wu_mesh.h"

/* Default face colour for OBJ faces without one (values unchanged). */
#define MESH_IO_DEFCOL   200
#define MESH_IO_DEFALPHA 255
#include <string.h>
#include <stdio.h>

int mesh_load_obj(Mesh *m, const char *path)
{
    if (!m || !path) return -1;
    FILE *f = fopen(path, "r");
    if (!f) return -2;
    V3 *verts = NULL;
    int nv = 0, capv = 0;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == 'v' && (line[1] == ' ' || line[1] == '\t')) {
            float x, y, z;
            if (sscanf(line + 1, "%f %f %f", &x, &y, &z) == 3) {
                if (nv == capv) {
                    capv = capv ? capv * 2 : 64;
                    V3 *nv2 = (V3 *)realloc(verts, (size_t)capv * sizeof(V3));
                    if (!nv2) { free(verts); fclose(f); return -2; }
                    verts = nv2;
                }
                verts[nv++] = v3(x, y, z);
            }
        } else if (line[0] == 'f' && (line[1] == ' ' || line[1] == '\t')) {
            int idx[16], n = 0;
            char *p = line + 1;
            while (n < 16) {
                while (*p == ' ' || *p == '\t') ++p;
                if (*p < '0' || *p > '9') break;
                idx[n++] = atoi(p) - 1;
                while (*p && *p != ' ' && *p != '\t' && *p != '\n') ++p;   /* skip /uv/normal */
            }
            /* a 4-gon stays one quad — fanning it into two triangles would double the count on every
               round trip and turn the engine's one primitive into two */
            if (n == 4 && idx[0] >= 0 && idx[1] >= 0 && idx[2] >= 0 && idx[3] >= 0 &&
                idx[0] < nv && idx[1] < nv && idx[2] < nv && idx[3] < nv) {
                Quad q;
                q.v[0] = verts[idx[0]]; q.v[1] = verts[idx[1]];
                q.v[2] = verts[idx[2]]; q.v[3] = verts[idx[3]];
                q.n = v3(0, 0, 1);
                q.col[0] = MESH_IO_DEFCOL; q.col[1] = MESH_IO_DEFCOL; q.col[2] = MESH_IO_DEFCOL;
                q.alpha = MESH_IO_DEFALPHA;
                mesh_push(m, q);
            } else {
                for (int k = 1; k + 1 < n; ++k) {
                    int a = idx[0], b = idx[k], c = idx[k + 1];
                    if (a < 0 || b < 0 || c < 0 || a >= nv || b >= nv || c >= nv) continue;
                    Quad q;
                    q.v[0] = verts[a]; q.v[1] = verts[b]; q.v[2] = verts[c]; q.v[3] = verts[c];
                    q.n = v3(0, 0, 1);
                    q.col[0] = MESH_IO_DEFCOL; q.col[1] = MESH_IO_DEFCOL; q.col[2] = MESH_IO_DEFCOL;
                    q.alpha = MESH_IO_DEFALPHA;
                    mesh_push(m, q);
                }
            }
        }
    }
    free(verts);
    fclose(f);
    mesh_normals(m);
    return 0;
}

int mesh_save_obj(const Mesh *m, const char *path)
{
    if (!m || !path) return -1;
    FILE *f = fopen(path, "w");
    if (!f) return -2;
    int vcount = 0;
    for (int i = 0; i < m->n; ++i)
        for (int k = 0; k < 4; ++k) {
            V3 p = (*mesh_at(m, i)).v[k];
            fprintf(f, "v %.6f %.6f %.6f\n", p.x, p.y, p.z);
            vcount++;
        }
    for (int i = 0; i < m->n; ++i) {
        int base = i * 4 + 1;
        /* a degenerate quad (v3 == v2) is written as the triangle it is */
        if (vlen(vsub((*mesh_at(m, i)).v[3], (*mesh_at(m, i)).v[2])) < 1e-9f)
            fprintf(f, "f %d %d %d\n", base, base + 1, base + 2);
        else
            fprintf(f, "f %d %d %d %d\n", base, base + 1, base + 2, base + 3);
    }
    fclose(f);
    return 0;
}
