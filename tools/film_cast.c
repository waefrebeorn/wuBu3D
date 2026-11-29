/* film_cast.c — see film_cast.h. */
#include "film_cast.h"

#include "../src/wu_mesh.h"
#include "../src/wu_skin.h"
#include "../src/wu_render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct FilmCast {
    Mesh      body;        /* rest mesh, 36 quads */
    Mesh      posed;       /* same topology, vertices moved by skinning */
    Skeleton  sk;
    V3        rest[WU_RIG_JOINTS];
    V3        posed_j[WU_RIG_JOINTS];
    float     rot[WU_RIG_JOINTS];      /* per-joint rotation about z, radians */
    float    *W;                       /* n_slots * bones */
    float    *mats;                    /* 16 * bones */
    float    *pos;                     /* 3 * n_slots */
    int       slots;
    V3        origin;
    float     scale;
};

static void build_body(Mesh *m, V3 o, float s)
{
    mesh_init(m);
    const float u = s;                       /* one unit = scale metres */
    /* legs, torso, arms, head: proportions measured off the reference shorts (head ~1/5 of height, limbs half torso) */
    mk_box(m, v3(o.x - 0.18f * u, o.y + 0.38f * u, o.z), v3(0.13f * u, 0.38f * u, 0.13f * u), 62, 70, 92);
    mk_box(m, v3(o.x + 0.18f * u, o.y + 0.38f * u, o.z), v3(0.13f * u, 0.38f * u, 0.13f * u), 62, 70, 92);
    /* Teal shirt, not the sign's own red: the first render put a red torso in front of a red board and the character
       disappeared into it. Identity in these films is clothing colour against the set, and the set's hero colour is red. */
    mk_box(m, v3(o.x, o.y + 1.07f * u, o.z),              v3(0.31f * u, 0.32f * u, 0.16f * u), 24, 92, 108);
    mk_box(m, v3(o.x - 0.44f * u, o.y + 1.06f * u, o.z),  v3(0.11f * u, 0.31f * u, 0.11f * u), 24, 92, 108);
    mk_box(m, v3(o.x + 0.44f * u, o.y + 1.06f * u, o.z),  v3(0.11f * u, 0.31f * u, 0.11f * u), 24, 92, 108);
    /* 1.52, not 1.62: the torso tops out at 1.39 (1.07 + 0.32) and a head centred at 1.62 starts at 1.44, which left a
       5 cm gap. The first render showed a floating head and it is the kind of bug only a picture finds. */
    mk_box(m, v3(o.x, o.y + 1.52f * u, o.z),              v3(0.18f * u, 0.18f * u, 0.18f * u), 232, 190, 150);
}

FilmCast *cast_new(V3 origin, float scale)
{
    if (!(scale > 0.0f)) return NULL;
    FilmCast *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->origin = origin;
    c->scale = scale;
    build_body(&c->body, origin, scale);

    int rc = skin_autorig(&c->body, &c->sk);
    if (rc != 0 || c->sk.n < 4) { mesh_free(&c->body); free(c); return NULL; }

    c->slots = c->body.n * 4;
    c->W = calloc((size_t)c->slots * WU_RIG_JOINTS, sizeof(float));
    c->mats = calloc((size_t)16 * WU_RIG_JOINTS, sizeof(float));
    c->pos = calloc((size_t)c->slots * 3, sizeof(float));
    if (!c->W || !c->mats || !c->pos) { cast_free(c); return NULL; }

    for (int i = 0; i < c->sk.n; ++i) { c->rest[i] = c->sk.j[i].pos; c->posed_j[i] = c->sk.j[i].pos; }

    /* vertex positions in a flat array, as the skinning API wants them */
    for (int q = 0; q < c->body.n; ++q)
        for (int k = 0; k < 4; ++k) {
            int slot = q * 4 + k;
            c->pos[slot * 3 + 0] = c->body.q[q].v[k].x;
            c->pos[slot * 3 + 1] = c->body.q[q].v[k].y;
            c->pos[slot * 3 + 2] = c->body.q[q].v[k].z;
        }

    /* one bone per joint: the segment from its parent to itself */
    V3 a[WU_RIG_JOINTS], b[WU_RIG_JOINTS];
    for (int i = 0; i < c->sk.n; ++i) {
        int p = c->sk.j[i].parent;
        a[i] = p >= 0 ? c->rest[p] : c->rest[i];
        b[i] = c->rest[i];
        if (p < 0) b[i] = v3(c->rest[i].x, c->rest[i].y + 0.25f * c->scale, c->rest[i].z);
    }
    skin_weights_by_distance(a, b, c->sk.n, c->pos, c->slots, 2.0f, c->W);
    skin_normalize(c->W, c->slots, c->sk.n);

    /* the posed mesh starts as a copy so its topology and colours are identical to the rest mesh */
    mesh_init(&c->posed);
    for (int q = 0; q < c->body.n; ++q) mesh_push(&c->posed, c->body.q[q]);
    return c;
}

void cast_free(FilmCast *c)
{
    if (!c) return;
    mesh_free(&c->body);
    mesh_free(&c->posed);
    free(c->W); free(c->mats); free(c->pos); free(c);
}

int cast_joints(const FilmCast *c) { return c ? c->sk.n : 0; }

float cast_hand_lift(const FilmCast *c)
{
    if (!c || c->sk.n < 4) return 0.0f;
    /* the lowest leaf joint in rest is a hand or a foot; report how far the pose moved the leftmost-and-topmost one */
    int best = -1;
    for (int i = 0; i < c->sk.n; ++i) {
        if (c->sk.j[i].parent < 0) continue;
        if (best < 0 || c->rest[i].y > c->rest[best].y) best = i;
    }
    if (best < 0) return 0.0f;
    float dy = c->posed_j[best].y - c->rest[best].y;
    return dy < 0 ? -dy : dy;
}

/* Forward kinematics: rotate each joint about its parent, in hierarchy order, carrying its children with it. */
static void solve_pose(FilmCast *c)
{
    for (int i = 0; i < c->sk.n; ++i) c->posed_j[i] = c->rest[i];
    for (int i = 0; i < c->sk.n; ++i) {
        int p = c->sk.j[i].parent;
        float ang = c->rot[i];
        if (p < 0) continue;
        /* the posed parent already carries its own ancestors' rotation */
        float ca = cosf(ang), sa = sinf(ang);
        V3 d = vsub(c->rest[i], c->rest[p]);
        V3 rd = v3(d.x * ca - d.z * sa, d.y, d.x * sa + d.z * ca);
        c->posed_j[i] = vadd(c->posed_j[p], rd);
    }
    /* bone matrices, rest segment -> posed segment */
    for (int i = 0; i < c->sk.n; ++i) {
        int p = c->sk.j[i].parent;
        V3 ra = p >= 0 ? c->rest[p] : c->rest[i];
        V3 rb = c->rest[i];
        V3 pa = p >= 0 ? c->posed_j[p] : c->posed_j[i];
        V3 pb = c->posed_j[i];
        if (p < 0) { rb = v3(rb.x, rb.y + 0.25f * c->scale, rb.z); pb = v3(pb.x, pb.y + 0.25f * c->scale, pb.z); }
        skin_bone_matrix(ra, rb, pa, pb, c->mats + 16 * i);
    }
}

int cast_pose_idle(FilmCast *c, float t)
{
    if (!c) return 0;
    int moved = 0;
    for (int i = 0; i < c->sk.n; ++i) c->rot[i] = 0.0f;
    /* Arms swing: the joints at arm height, alternating. Names come from the autotrigger where it has them. */
    for (int i = 0; i < c->sk.n; ++i) {
        if (c->sk.j[i].parent < 0) continue;
        if (c->rest[i].y > 0.9f * c->scale && c->rest[i].y < 1.4f * c->scale &&
            fabsf(c->rest[i].x) > 0.3f * c->scale) {
            c->rot[i] = 0.25f * sinf(t * 2.2f + (c->rest[i].x > 0 ? 3.14159f : 0.0f));
            moved++;
        }
    }
    solve_pose(c);

    /* skin into the posed mesh */
    float *out = calloc((size_t)c->slots * 3, sizeof(float));
    if (!out) return moved;
    skin_lbs(c->pos, c->W, c->slots, c->sk.n, c->mats, out);
    for (int q = 0; q < c->posed.n; ++q)
        for (int k = 0; k < 4; ++k) {
            int slot = q * 4 + k;
            c->posed.q[q].v[k] = v3(out[slot * 3], out[slot * 3 + 1], out[slot * 3 + 2]);
        }
    free(out);
    return moved;
}

int cast_draw(FilmCast *c, Frame *f, Cam *cam)
{
    if (!c || !f || !cam) return 0;
    M4 id = m4_identity();
    draw_mesh_deferred(f, cam, &c->posed, id, 0);
    return c->posed.n;
}
