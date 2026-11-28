#include "film_sets.h"

#include "../src/wu_math.h"
#include "../src/wu_tex.h"
#include "../src/wu_text.h"
#include "../src/wu_mesh.h"
#include "../src/wu_shadow.h"
#include "../src/wu_render.h"    /* draw_mesh_deferred */
#include <stdlib.h>
#include <string.h>

struct FilmSets {
    uint8_t sign_px[512 * 256 * 3];
    uint8_t floor_px[3], wall_px[3], boxa_px[3], boxb_px[3];
    Tex sign_tex, floor_tex, wall_tex, boxa_tex, boxb_tex;
    Mesh box;
    float one[3];
};



static void build_sign(uint8_t *sign_px)
{
    for (int p = 0; p < 512 * 256; ++p) { sign_px[p * 3] = 10; sign_px[p * 3 + 1] = 4; sign_px[p * 3 + 2] = 5; }
    const uint8_t hot[3] = { 255, 104, 88 }, dim[3] = { 116, 24, 20 };
    text_face_to_buffer(sign_px, 512, 256, "THE", 0.12f, 92.0f, hot, dim, 2);
    text_face_to_buffer(sign_px, 512, 256, "ROOM", 0.48f, 92.0f, hot, dim, 2);
}


FilmSets *film_sets_new(void)
{
    FilmSets *s = (FilmSets *)calloc(1, sizeof *s);
    if (!s) return NULL;
    build_sign(s->sign_px);
    s->sign_tex.px = s->sign_px; s->sign_tex.w = 512; s->sign_tex.h = 256;
    /* albedo, then lit by shade_pass: the earlier values (58/54/62) were copied from a probe that treated albedo as
       light, and under real shading they came out black. These are surfaces that can take a light.
       Back to 132: brightening the floor to make shot 3's shadow read blew out shot 1, which sees the same floor at a
       grazing angle near the key. One albedo cannot serve two shots with different exposure. */
    s->floor_px[0] = 132; s->floor_px[1] = 126; s->floor_px[2] = 138;
    s->wall_px[0] = 104;  s->wall_px[1] = 98;   s->wall_px[2] = 122;
    s->boxa_px[0] = 150;  s->boxa_px[1] = 186;  s->boxa_px[2] = 156;
    s->boxb_px[0] = 196;  s->boxb_px[1] = 152;  s->boxb_px[2] = 132;
    s->floor_tex.px = s->floor_px; s->floor_tex.w = s->floor_tex.h = 1;
    s->wall_tex.px  = s->wall_px;  s->wall_tex.w  = s->wall_tex.h  = 1;
    s->boxa_tex.px  = s->boxa_px;  s->boxa_tex.w  = s->boxa_tex.h  = 1;
    s->boxb_tex.px  = s->boxb_px;  s->boxb_tex.w  = s->boxb_tex.h  = 1;
    s->one[0] = s->one[1] = s->one[2] = 1.0f;
    /* mk_box APPENDS to the mesh it is given, so an uninitialised struct means appending to garbage — which survived
       under ASan's stack layout and segfaulted at -O2. */
    mesh_init(&s->box);
    mk_box(&s->box, v3(0.0f, 0.0f, 0.0f), v3(0.55f, 0.55f, 0.55f), 92, 120, 96);
    return s;
}

void film_sets_free(FilmSets *s)
{
    if (!s) return;
    mesh_free(&s->box);
    free(s);
}

void film_build_set(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                    float local, float dur, const float glow_gain[3])
{
    (void)local;
    /* The floor starts BEHIND the eye if it is written as a fixed quad, and wu_tex rejects any triangle that
       crosses the eye plane — so a camera standing on the floor's near edge loses half the floor, which is
       exactly what shot 3 did (the floor collapsed to a sliver with a box hanging under it). Build the quad in
       front of THIS shot's camera instead: 0.6 m ahead of the eye out to the back wall. */
    /* ONE quad starting 0.6 m ahead left the entire bottom of the frame empty, and the empty part is FLOOR space:
       what read as a diamond-shaped lit patch was the floor's own near edge against the clear colour. The camera
       sees floor from ~0.2 m in front of its feet, so the patch has to reach there.
       A single quad cannot: `wu_tex` rejects any triangle that crosses the eye plane, so a near edge behind the
       camera collapses the floor (shot 3's sliver). So the floor is a strip of quads at GEOMETRICALLY spaced
       depths — 8 cm, 16, 32, … — which covers the bottom pixels without ever putting a corner behind the eye. */
    {
        static const float step_m[] = { 0.08f, 0.16f, 0.32f, 0.64f, 1.28f, 2.56f, 5.12f, 10.24f, 20.0f, 40.0f };
        float zprev = shot->cam[2] - step_m[0];
        for (unsigned si = 1; si < sizeof(step_m) / sizeof(step_m[0]); ++si) {
            float znext = shot->cam[2] - step_m[si];
            V3 strip[4] = { v3(-6, 0, zprev), v3(6, 0, zprev), v3(6, 0, znext), v3(-6, 0, znext) };
            tex_quad(f, cam, &s->floor_tex, strip, v3(0, 1, 0), s->one, 1);
            zprev = znext;
        }
    }

    if (shot->set == WU_SET_STAGE || shot->set == WU_SET_SIGN || shot->set == WU_SET_BOXES) {
        /* A ROOM, not a card. The old backdrop was one tilted quad whose bottom edge stopped 10 cm under the floor
           and whose ends stopped in mid-air, so the set read as a stage flat with the void behind it — and the dust
           in front of that void read as stars. Four walls and a lid cost six quads and remove the problem
           structurally: every camera angle now has something behind it.
           The room is fixed in world space (x ±6, z -6..+3.6, y 0..3.0), which is what a room does; the shots move
           the camera through it, which is what a camera does. */
        const float rx = 6.0f, rz0 = 3.6f, rz1 = -6.0f, ry = 3.0f;
        V3 back_q[4]  = { v3(-rx, ry, rz1), v3(rx, ry, rz1), v3(rx, 0, rz1), v3(-rx, 0, rz1) };
        tex_quad(f, cam, &s->wall_tex, back_q, v3(0, 0, 1), s->one, 1);
        V3 left_q[4]  = { v3(-rx, ry, rz0), v3(-rx, ry, rz1), v3(-rx, 0, rz1), v3(-rx, 0, rz0) };
        tex_quad(f, cam, &s->wall_tex, left_q, v3(1, 0, 0), s->one, 1);
        V3 right_q[4] = { v3(rx, ry, rz1), v3(rx, ry, rz0), v3(rx, 0, rz0), v3(rx, 0, rz1) };
        tex_quad(f, cam, &s->wall_tex, right_q, v3(-1, 0, 0), s->one, 1);
        /* A ceiling, because without one the region above the 2.8 m wall is clear colour and the dust motes that
           happen to be in front of it read as STARS — 1200 lit points on black. The room needed a lid, not dimmer
           dust. Same geometric strip as the floor, mirrored, normal pointing down so it is lit from the rig rather
           than by a flipped normal's accident. */
        {
            static const float cstep[] = { 0.08f, 0.16f, 0.32f, 0.64f, 1.28f, 2.56f, 5.12f, 10.24f, 20.0f, 40.0f };
            float zprev = shot->cam[2] - cstep[0];
            for (unsigned si = 1; si < sizeof(cstep) / sizeof(cstep[0]); ++si) {
                float znext = shot->cam[2] - cstep[si];
                V3 ceil_q[4] = { v3(-6, 3.0f, zprev), v3(6, 3.0f, zprev), v3(6, 3.0f, znext), v3(-6, 3.0f, znext) };
                tex_quad(f, cam, &s->wall_tex, ceil_q, v3(0, -1, 0), s->one, 1);
                zprev = znext;
            }
        }
    }
    if (shot->set == WU_SET_SIGN) {
        V3 board[4] = { v3(-2.3f, 1.75f, -2.95f), v3(1.1f, 1.55f, -4.05f),
                        v3(1.1f, 0.62f, -4.05f), v3(-2.3f, 0.55f, -2.95f) };
        V3 bn = v3(0.48f, 0.10f, 0.87f);
        tex_quad(f, cam, &s->sign_tex, board, bn, s->one, 1);
        tex_quad_emit(f, cam, &s->sign_tex, board, bn, glow_gain, 1);
    }
#ifndef WU_NO_MESH
    if (shot->set == WU_SET_BOXES) {
        /* two boxes as meshes, so the lit path is exercised next to the quads rather than instead of them */
        /* deferred frame, so the mesh must fill the G-buffer; draw_mesh_forward would shade into rgb and then be
           overwritten by shade_pass from an empty buffer. And the last two arguments are (two_sided, unlit) — the
           first version of this call passed unlit=1, so the boxes were never lit even on the forward path. */
        /* A subject that actually moves, because a blur feature cannot be judged on a film whose camera drifts a
           pixel per frame. The first box sweeps across at ~5 m/s; over a 180-degree shutter at 24 fps that is
           0.10 m of travel per frame, about ten pixels at this distance. */
        float sweep = 6.0f * (local / (dur > 0.0f ? dur : 1.0f)) - 3.0f;
        M4 m = m4_identity();
        /* row-major: translation lives in m[3]/m[7]/m[11]. Writing m[12..14] writes the bottom row of a
           projective matrix, which is why the boxes floated under the floor instead of standing on it. */
        m.m[3] = sweep; m.m[7] = 0.55f; m.m[11] = -1.1f;
        draw_mesh_deferred(f, cam, &s->box, m, 0);
        M4 m2 = m4_identity();
        m2.m[3] = 0.85f; m2.m[7] = 0.42f; m2.m[11] = -2.0f;
        draw_mesh_deferred(f, cam, &s->box, m2, 0);
        /* Shadows come from the ENGINE's shadow map, not from shadow_planar. The cheap planar version projects
           every face of a box along the light, and the overlapping sheared quads each darken the floor, so the
           room went near-black the first time — a shadow is not "the mesh again, darker". shadow_build renders
           depth from the key, shade_pixel already consults it via shadow_at(), and PCF softens the edge.
           A two-node scene is all the pass needs. */
        for (int pass = 0; pass < 1; ++pass) {
            Scene sh;
            sh.root = node_new("root", v3(0, 0, 0));
            sh.count = 0;
            if (!sh.root) break;
            /* each node owns its mesh and node_free() frees it — the first version made both nodes borrow `box`
               and then freed them, which is a double free because the same vertex arrays were released twice */
            Node *na = node_new("boxA", v3(-0.9f, 0.55f, -1.1f));
            Node *nb = node_new("boxB", v3(0.85f, 0.42f, -2.0f));
            if (na) { na->has_mesh = 1; mesh_init(&na->mesh); mk_box(&na->mesh, v3(0, 0, 0), v3(0.55f, 0.55f, 0.55f), 92, 120, 96); node_add(sh.root, na); }
            if (nb) { nb->has_mesh = 1; mesh_init(&nb->mesh); mk_box(&nb->mesh, v3(0, 0, 0), v3(0.55f, 0.55f, 0.55f), 92, 120, 96); node_add(sh.root, nb); }
            scene_update(&sh);
            /* bias 0.06, not 0.015: at 0.015 the boxes self-shadowed into a green stipple — acne, which reads
               as a texture and is therefore easy to mistake for one. PCF 2x2 softens the silhouette without
               widening the shadow. */
            f->shadow.pcf = 2;
            f->shadow.pcf_texels = 1.0f;
            f->shadow_radius = 0.45f;    /* a light with a size: the edge gets a penumbra instead of a staircase */
            shadow_build(f, &sh, f->lights[0], v3(0.0f, 0.5f, -1.4f), 256, 62.0f, 0.060f);
            node_free(sh.root);
        }
        (void)s->boxa_tex; (void)s->boxb_tex;
    }
#endif
}
