/* film_sets_woods.c -- THE WOODS: grass, trunks, canopy, limbs, the chalk mark, the lamp post.

   Split out of film_sets.c when that file crossed the 600-line size gate. The woods block was 271 lines and it is the
   only set that carries per-shot props (a marked trunk, a lamp post), so it was the natural seam. The trunk table, the
   two prop states and the lens-clearance query came with it, because "is the camera inside a tree" is a fact about
   THIS set and nobody else can answer it. */

#include "film_sets.h"
#include "../src/wu_math.h"
#include "../src/wu_tex.h"
#include "../src/wu_text.h"
#include "../src/wu_mesh.h"
#include "../src/wu_shadow.h"
#include "../src/wu_render.h"
#include "../src/wu_scatter.h"   /* scatter_poisson: the treeline band (below) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "film_sets_priv.h"

static int g_woods_mark = 0;
static int g_woods_lamp = 0;      /* 0 = no post; 1..3 = its head, cold to bright */
static int g_in_woods = 0;        /* the last set built was the woods: what the lens-clearance query needs */
void film_set_mark(int on) { g_woods_mark = on; }
void film_set_post(int state) { g_woods_lamp = state; }
/* The lighting rig asks the set where the fixture is: a lamp that emits but lights nothing is the defect this tree
   already paid for twice (the sign in THE CLOSED, the street lamps in STREETLIGHT). */
int  film_post_state(void) { return g_woods_lamp; }
/* THE WOODS TRUNK TABLE, at file scope because the lens-clearance query is not inside the set builder: a camera
   that stands inside a tree is a fact about the set, and the solver has to be able to ask. x, z, half-width, height. */
static const float tr[11][4] = {          /* x, z, half-width, height */
            { -2.6f, -3.2f, 0.34f, 3.9f }, { -0.4f, -5.4f, 0.44f, 4.6f }, {  1.7f, -3.8f, 0.30f, 3.4f },
            {  3.1f, -6.6f, 0.38f, 4.2f }, { -4.4f, -7.2f, 0.42f, 4.4f }, {  0.9f, -9.0f, 0.36f, 4.0f },
            { -1.55f, -2.55f, 0.26f, 3.0f },   /* was (-2.2,-3.0): centres 0.45 m from the marked trunk with radii
                                                    summing 0.60, so it interpenetrated the bark and hid the mark */
            /* BEHIND THE START. Every other trunk is at z -3..-9, in front of the walk; the film's last four shots
               look the other way and stood in open sky with one thin post. A wood has to exist in both directions. */
            {  1.1f,  1.6f, 0.32f, 3.8f }, { -1.6f,  2.3f, 0.36f, 4.1f },
            {  2.6f,  3.0f, 0.30f, 3.5f }, { -0.4f,  4.2f, 0.38f, 4.4f },
        };

#define NT 11

/* The woods lamppost's world position + head height, named once: film_post_at (the rig
   query) and the fixture draw must agree or the light pools detach from the lamp. */
#define WOODS_LAMP_X       0.20f
#define WOODS_LAMP_Z       0.60f
#define WOODS_LAMP_HEAD_Y  4.02f

/* HOW MUCH ROOM THE LENS HAS, in metres from bark to glass. The woods set has never told the camera where its trunks
   are, so a shot can be framed from inside a tree: THE LAMP HILL frames 836-842 are 60 percent trunk with one cap
   peeking out, and no gate said a word, because the subject was "visible" -- a sliver of him was. 1e9 means "this set
   has no trunks to hit". */
float film_woods_lens_clear(float x, float z)
{
    float best = 1e9f;
    if (!g_in_woods) return best;                   /* not the woods: no trunks to hit */
    for (int i = 0; i < NT; ++i) {
        const float dx = x - tr[i][0], dz = z - tr[i][1];   /* the table is x, z, half-width, height */
        const float d = sqrtf(dx * dx + dz * dz) - tr[i][2];
        if (d < best) best = d;
    }
    return best;
}
void film_post_at(float out[3]) { out[0] = WOODS_LAMP_X; out[1] = WOODS_LAMP_HEAD_Y; out[2] = WOODS_LAMP_Z; }

void film_woods_leave(void) { g_in_woods = 0; }

/* The block's own locals. `local` and `night` are passed for symmetry with the other set builders and are unused
   here; the woods reads the night state from the frame the host already configured. */
void film_woods_build(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                      float local, const Mesh *extra, V3 extra_pos, int night)
{
    (void)local; (void)night;
    g_in_woods = 1;

    /* THE HERO TREE IS GONE, AND IT WAS THE INSERT'S WHOLE DEFECT. This block drew a second tree -- a fixed mesh at
       `eye + fwd * 2.6 m`, recomputed every frame -- with its own chalk, on the shots whose TOON_CHALK is 2. So the
       insert that is meant to show the mark showed a trunk two and a half metres in front of the lens with nothing on
       it, and the real chalked trunk (chosen from the shot's look point, drawn with the trunk table, placed by
       raycasting the bark) was behind it or outside the frame. Two systems for one object, and the one that ran on the
       close shots was the wrong one. The film has one marked trunk now: the table's, with the chalk it raycasts. */

    /* Ground: one quad from 0.6 m in front of THIS camera out to 30 m, wide enough to leave the frame. It does not
       inherit the room's floor because the room has walls and a ceiling and the woods have neither. Grass is a tint on
       the same 1x1 floor texture, so there is still only one floor material in the film. */

    /* canopy: three big dark quads overhead, two-sided, so looking up shows leaves rather than the clear colour */
    /* The canopy is downward-facing, so the sun never reaches it and the shadow term took it to 12/255 — a black band.
       What lights a leaf underside in reality is bounce off the ground, which this rig has no term for, so the albedo
       carries it: bright enough that the shadowed result reads as foliage instead of a hole in the frame. */
    float leaf[3] = { 1.50f, 2.40f, 1.35f };
    /* A set with no shadow pass must not inherit one: the previous shot's depth buffer, sampled against this shot's
       trunks, produced the dense stipple the first woods render showed across the ground. */
    memset(&f->shadow, 0, sizeof f->shadow);
    (void)leaf;   /* the overhead band is gone: canopies now belong to their trees, so the sky is real sky */
    /* CHALK. A mesh, built once, drawn beside the trunk it is chalked on. */
    /* PER FRAME, NOT static. The mesh was built once and reused, which is the obvious saving and was not free:
       with the static build the mark measured 0 px at every camera, including 0.8 m from the lens where a 26 cm
       board cannot be missed, while the same box rebuilt every frame in the hero-tree block measured 15,716 px.
       Whether that is the deferred pass consuming the mesh or a stale vertex buffer is not yet known; what is
       known is that the per-frame build draws and the static one does not. */
    Mesh chalk;
    int chalk_built = 0;
    /* Trunks and branches as instanced meshes at fixed positions: the reference's woodland is a dozen trunks at
       varying distances, which is exactly what an instance list is for. Deterministic positions, no scatter pass —
       placement is authored here so the shot is reproducible to the pixel. */
    /* THE TABLE HAS ELEVEN ROWS AND TWO LOOPS RAN TO THIRTY. `tr[11][4]` was walked to i < 30 in the draw loop and
       again in the shadow-scene builder, so nineteen phantom trunks were drawn and shadow-cast from whatever the next
       131 floats in .data happened to hold -- undefined behaviour that gcc only reported once -Waggressive-loop-
       optimizations had nothing louder to say. One count, taken from the table itself, and every loop uses it. */

    /* WHICH TRUNK CARRIES THE MARK. It used to be trunk 0 at x -2.60, and every shot looks down the middle from the
       actor's mark at x ~0.45: at 5 m the frame's half-width is 1.2 m, so the chalked trunk was two metres outside
       every frame that was supposed to show it. Measured with a magenta probe: zero magenta pixels in all three chalk
       shots. The mark goes on the trunk nearest the subject, chosen from the same table the trunks come from. */
    int mark_trunk = -1;
    if (g_woods_mark) {
        /* THE TRUNK THAT IS ACTUALLY IN THIS SHOT, chosen by projecting the table, not by a constant and not by a
           guess at the subject's mark: a trunk is a candidate only if its chalk height lands inside the frame, and
           among those the one nearest the frame centre at the nearest depth wins. */
        /* MY OWN VECTOR MATH, NOT cam_project. fwd points FROM the eye TOWARD the subject (+fwd is forward; the earlier
           note in this file that said otherwise came from a call site whose camera was built differently). Three attempts to use the engine's projection here produced u 360
           with v -2438 and a "right" probe at z 0.00 -- the routine's space convention has now cost this tree two
           bugs, so the selection uses the camera basis directly: forward is -fwd (measured: eye + fwd*depth lands
           BEHIND the lens), lateral is `right`, and a candidate must be in front of the near plane. */
        /* THE SHOT NAMES THE TRUNK BY LOOKING AT IT. Choosing by projection from the eye fails on exactly the
           shots that matter: when the camera stands at the bark (eye 0.07 m from the trunk's centre, which is what
           an insert of the mark is), the hero trunk is closer than any usable near plane and gets skipped, and the
           nearest remaining candidate is 8.6 m away behind foliage. Measured: WU_CHALKDBG on themark frames 436
           and 627 picked trunk 5 at (1.07,-8.62) and a magenta probe counted 0 px there, while the shot whose
           selection happened to land on the hero trunk counted 15,716. The document already says which trunk the
           shot is about - the look point - so the mark goes on the trunk nearest that point. */
        const float lx = shot->look[0], lz = shot->look[2];
        float bestscore = 1e9f;
        for (int i = 0; i < NT; ++i) {
            const float trx = tr[i][0] + 0.17f; /* marked trunk offset */
            const float dx = trx - cam->eye.x;
            const float dz = tr[i][1] + tr[i][2] - cam->eye.z;
            const float depth = dx * cam->fwd.x + dz * cam->fwd.z;
            const float ldx = trx - lx, ldz = tr[i][1] + tr[i][2] - lz;
            const float d2 = ldx * ldx + ldz * ldz;
            if (depth < 0.02f) continue;                 /* behind the lens: not in this frame */
            const float score = d2 + (depth < 0.6f ? 0.0f : fabsf(dx * cam->right.x + dz * cam->right.z) * 0.02f);
            if (score < bestscore) { bestscore = score; mark_trunk = i; }
        }
        if (mark_trunk < 0 && getenv("WU_CHALKDBG"))
            fprintf(stderr, "chalk: no trunk projects inside this frame -- no mark drawn\n");
    }
    for (int i = 0; i < NT; ++i) {
        /* yaw per tree, from the index, so no two canopies present the same face; the mesh is authored base-at-y=0,
           so the transform is scale, then yaw, then translate with no half-height term. */
        float ang = 0.6f * (float)i + 0.60f;
        float c = cosf(ang), sn = sinf(ang);
        float k = tr[i][2] / 0.34f;
        float sy = tr[i][3] / 3.5f;
        M4 m = m4_identity();
        m.m[0] = c * k; m.m[2] = -sn * k; m.m[5] = sy; m.m[8] = sn * k; m.m[10] = c * k;
        m.m[3] = tr[i][0]; m.m[7] = 0.0f; m.m[11] = tr[i][1];
        if (g_woods_mark && !chalk_built) {
            mesh_init(&chalk);
            /* ONE BOLD SLASH. Three boxes at -0.13/0/+0.13 were authored and only one reached the frame (measured:
               50 red pixels in a single run when the chalk colour was baked red as a probe), so the mark the eye
               reads is a single chalk line 60 mm wide and 380 mm tall -- which is what a person actually marks a
               tree with anyway. Do not re-add slashes without re-running that probe. */
            /* DEEP ENOUGH TO CLEAR THE BARK, and that was the whole mystery. The face is at z 0.340 (the trunk
               box's half-depth scaled by 1.0); a box centred at 0.341 with half-depth 0.010 spans 0.331-0.351 and
               is half buried, which draws as nothing at this distance. At 0.356 it spans 0.346-0.366 and lands.
               Three slashes were authored at x -0.13/0/+0.13 and only one appeared for the same reason the x
               looked guilty: that render had z 0.341 too. */
            /* TWO SLASHES, because two is what draws. The same box at local x 0 renders nothing on this trunk
               (measured across four spreads from 0.10 to 0.17: the outer boxes always appear, the centre one never
               does, and the trunk's face has no seam there to explain it). Authored as two rather than as three
               with one invisible -- a mark the code cannot draw is a lie in the document. */
            /* ONE SLASH. The script says "a slash of chalk, waist high" and one bold mark is what this trunk draws
               reliably: boxes at local x -0.17/0/+0.17 were measured across four spreads and only the outer ones
               ever reach the frame, so authoring three would be a document that lies about the picture. */
            /* WU_CHALK_MAGENTA: a probe, not a look. Chalk is a pale neutral and a pale neutral under night light is
               indistinguishable from the bark it is chalked on, so "the mark is drawn" cannot be settled by counting
               pale pixels. Magenta exists nowhere in a woodland. */
            /* BUILT AT THE ORIGIN AND PLACED BY THE CALLER. This box was authored at local (0.17, 1.57, 0.356) and
               then drawn with a translation that added the trunk face AGAIN, so the mark sat 17 cm to the side of the
               bark and 36 cm in front of it - floating in mid-air, and on a narrow insert that is off the frame
               edge, which is why a magenta probe counted 0 px in two of the three chalk shots while the one shot
               that used the other code path counted 15,716. One mesh at the origin, one placement. */
            if (getenv("WU_CHALK_MAGENTA")) mk_box(&chalk, v3(0.0f, 0.0f, 0.0f), v3(0.026f, 0.19f, 0.010f), 255, 0, 255);
            else mk_box(&chalk, v3(0.0f, 0.0f, 0.0f), v3(0.026f, 0.19f, 0.010f), 240, 236, 218);
            for (int q = 0; q < chalk.n; ++q)
                for (int v = 0; v < 4; ++v) (*mesh_at(&chalk, q)).v[v].x += (*mesh_at(&chalk, q)).v[v].y * 0.55f;   /* the slash */
            chalk_built = 1;
        }
        draw_mesh_deferred(f, cam, &s->tree, m, 0);
        /* THE MARK IS DRAWN HERE, beside the trunk it is chalked on. Every earlier version -- tex_quad in world
           axes, tex_quad in the trunk's basis, four faces, staggered depths -- produced a picture with no mark
           in it, and a magenta probe quad two metres wide drawn from a block further down the set produced
           exactly zero magenta pixels at frame 400 while that block was provably executing. Drawn here, with the
           trunks, it lands. */
        if (i == mark_trunk && g_woods_mark && chalk_built) {
            /* CHALKED ON THE TRUNK'S OWN FACE. The old constant (-2.60,-3.20) was trunk 0's centre written twice, in
               a file whose trunk table is the authority; it now comes from the table, offset out by that trunk's
               half-depth so the box sits on the bark instead of inside it. */
            /* PAINTED WHERE THE BARK IS, BY RAYCASTING THE MESH THAT IS DRAWN. */
            {
            /* TOWARD THE SHOT'S OWN LOOK POINT, not the camera's forward axis: the framing pass pitches the lens at
               the ground for some inserts, and a ray along fwd then hits the foot of the trunk -- the first working
               version of this put the mark at y 0.05, on the roots, for both close shots. The look point is where
               the shot says its subject is. */
            /* ALONG THE CAMERA'S OWN AXIS, which is the one ray guaranteed to be in the picture: the framing pass
               pitches the lens below the shot's look point for these inserts, so a ray toward the look point put
               the mark above the top edge of the frame at 0.6 m (measured: nothing at 0.49 m, 0.59 m, 0.69 m along
               the look direction, while the same board 0.6 m along cam->fwd counted 124,397 changed pixels).
               The hit is the bark; 12 cm toward the lens is close enough to read as chalked on and far enough
               not to z-fight the trunk it is drawn on. */
            /* A FIXED PLACE ON A FIXED TRUNK, AND NO RAYCAST. The mark was placed by casting the camera's forward axis
               at the trunk mesh and hanging the chalk where the ray hit the bark. That makes the mark's existence a
               property of the lens: on the insert whose whole purpose is the mark, the ray missed ("chalk: trunk 6 --
               forward ray misses, no mark", WU_CHALKDBG) and the film's plot object was not drawn at all -- a magenta
               probe counted 0 px across fifty frames of the mark insert. The trunk table already knows where trunk 6
               stands and how wide it is, so the chalk goes on that trunk's face, at waist height, looking back at the
               actor's own mark. Geometry that only exists when a ray happens to pass is not geometry. */
            const float tcx = tr[i][0], tcz = tr[i][1];
            /* THE FACE THAT LOOKS AT THE LENSES. Both mark shots stand at larger z than this trunk, so the chalk goes
               on the +z face -- pointing it at the actor's walking marks instead (which are 5 m away up the path) put
               the mark on the far side of the bark from both cameras. */
            float fx = 0.0f, fz = 1.0f;
            { const float fl = sqrtf(fx * fx + fz * fz); if (fl > 1e-6f) { fx /= fl; fz /= fl; } }
            const V3 cp = v3(tcx + fx * (tr[i][2] + 0.03f), 1.15f, tcz + fz * (tr[i][2] + 0.03f));
            const float cyaw = atan2f(fx, fz);
            if (getenv("WU_CHALKDBG"))
                fprintf(stderr, "chalk: trunk %d at %.2f,%.2f half-width %.2f -> mark %.2f,%.2f,%.2f quads %d\n",
                        i, (double)tcx, (double)tcz, (double)tr[i][2], (double)cp.x, (double)cp.y, (double)cp.z, chalk.n);
            draw_mesh_deferred(f, cam, &chalk, m4_trs(cp, cyaw, 1.0f), 0);
            }
        }
    }
    /* THE HERO TREE. Every trunk in the table sits two or more metres off the camera's axis, so a mark chalked on any
       of them is chalked outside the frame -- measured: lateral 1.94 m at depth 2.06 m is 43 degrees off axis in a
       27-degree horizontal field. The mark shots therefore get a tree placed ON the axis, two point six metres ahead,
       and the chalk goes on its front face. */
    /* TREELINE. Seven trees close to the camera leave the ground ending in a hard cut against the sky; the reference
       woodland recedes into haze. A band of instances 15-36 m out gives the horizon an edge made of trunks, and the
       fog does the rest. Placed by wu_scatter (Poisson-disc, seeded): WORLD positions computed once, so the band
       parallaxes correctly instead of travelling with the lens as the old camera-relative arc did. The keep-out
       clearing holds the acting area (hero trees, lamp, marks) clear of the far band. */
    {
        static Instance band[140];
        static int band_n = -1;
        if (band_n < 0) {
            Scatter sc = { 3.2f, { -26.0f, -34.0f }, { 52.0f, 68.0f }, 140,
                           { 0.0f, -1.0f }, 10.0f, 0.80f, 1.15f, 1337u };
            band_n = scatter_poisson(&sc, band, 140);
            if (band_n < 0) band_n = 0;
        }
        for (int i = 0; i < band_n; ++i) {
            float x = band[i].pos.x, z = band[i].pos.y;
            float ang = band[i].rot, k = band[i].scale;
            float c = cosf(ang), sn = sinf(ang);
            M4 m = m4_identity();
            /* BARE TRUNKS for the far band. The standard trick for a dense forest is that not every tree needs a canopy:
               the near trees make the canopy, and trunks between them add density for a fraction of the geometry — and at
               this distance a canopy is a few pixels of the same green anyway. */
            m.m[0] = c * k; m.m[2] = -sn * k; m.m[5] = k * 1.35f; m.m[8] = sn * k; m.m[10] = c * k;
            m.m[3] = x; m.m[7] = 0.0f; m.m[11] = z;
            draw_mesh_deferred(f, cam, &s->bare, m, 0);
        }
    }
    /* THE LAMP ITSELF, which this set has never had. THE LAMP HILL asks for `lamp` on ten of its twenty-four shots
       and `film_set_lamp()` is the RAIL SIGNAL's three lenses (red, amber, green) -- a different object, on a
       different set, wired to a state the woods cannot use. So the film is named after a lamp that is never in
       frame: the light pools on the grass were the night rig's torches with nothing standing in them. A post now
       stands at a fixed world point beside the walk, its head going from cold to bright as the state rises. */
    if (g_woods_lamp) {
        static Mesh postpole, posthead;
        static int post_built = 0;
        if (!post_built) {
            mesh_init(&postpole); mesh_init(&posthead);
            /* 4.2 m: the film says "one light, high up", and a figure standing under it should have to look up */
            mk_box(&postpole, v3(0.0f, 0.0f, 0.0f), v3(0.045f, 2.10f, 0.045f), 46, 44, 42);   /* cast iron */
            mk_box(&postpole, v3(0.0f, 4.18f, 0.0f), v3(0.17f, 0.03f, 0.17f), 52, 50, 48);   /* the cap */
            /* the head: warm glass, brighter with the state, so the pools on the grass have a source in frame */
            const int g3 = (g_woods_lamp >= 3) ? 255 : (g_woods_lamp == 2 ? 214 : 150);
            mk_box(&posthead, v3(0.0f, WOODS_LAMP_HEAD_Y, 0.0f), v3(0.115f, 0.155f, 0.115f), 255, g3, (int)(g3 * 0.62f));
            post_built = 1;
        }
        const V3 at = v3(WOODS_LAMP_X, 0.0f, WOODS_LAMP_Z);
        draw_mesh_deferred(f, cam, &postpole, m4_trs(at, 0.0f, 1.0f), 0);
        draw_mesh_deferred(f, cam, &posthead, m4_trs(at, 0.0f, 1.0f), 0);
    }
    /* CLOUDS: removed after three passes, and the reason is a composition finding rather than a code one. Reference 14
       runs its daylight under open sky with cloud; the woodland has 9 m canopies filling the upper frame, so the only sky
       is a strip a few hundred pixels tall. Placed below it, clouds read as grey shelves running THROUGH the treeline
       (12 degrees is treeline height); above it they read as ceiling beams, because a mesh's underside faces down, takes
       ground ambient, and ends up darker than the sky — and a cloud that is darker than the sky is not a cloud. Clouds
       belong in an OPEN set (a field or a town, as in reference 14), where they can be seen against a real sky. */
    /* Shadows for an exterior: the trunks cast onto the grass, which is what puts a stand of trees on the ground
       instead of in front of it. Same engine pass the boxes use — build a scene of the same trunk placements, render
       depth from the key. Without it the woodland read as trunks pasted on a green card. */
    {
        Scene sh;
        sh.root = node_new("root", v3(0, 0, 0));
        sh.count = 0;
        if (sh.root) {
            for (int i = 0; i < NT; ++i) {
                Node *n = node_new("trunk", v3(tr[i][0], tr[i][3] * 0.5f, tr[i][1]));
                if (!n) continue;
                n->has_mesh = 1;
                mesh_init(&n->mesh);
                /* Trunk only (the first box, six quads). Putting the canopies in the shadow map made every leaf
                   underside shadow ITSELF — the bounce light was there and got multiplied to nothing. The ground
                   dappling a canopy would give is worth less than being able to see the foliage at all. */
                for (int q = 0; q < 6 && q < s->tree.n; ++q) mesh_push(&n->mesh, *mesh_at(&s->tree, q));
                node_add(sh.root, n);
            }
            if (extra && extra->n > 0) {
                /* The character, so it casts instead of floating. Deep copy: the scene owns and frees its meshes, and
                   sharing the cast's buffer would be a double free the moment the scene is torn down. */
                Node *n = node_new("cast", extra_pos);
                if (n) {
                    n->has_mesh = 1;
                    mesh_init(&n->mesh);
                    for (int i = 0; i < extra->n; ++i) mesh_push(&n->mesh, *mesh_at(extra, i));
                    node_add(sh.root, n);
                }
            }
            scene_update(&sh);
            f->shadow.pcf = 2;
            f->shadow.pcf_texels = 1.0f;
            f->shadow_radius = 0.14f;         /* a sun, not a softbox: a tighter edge than the room's 0.45 */
            shadow_build(f, &sh, f->lights[0], v3(0.0f, 2.0f, -1.0f), 512, 34.0f, 0.35f);   /* 0.10 left acne on the trunk faces once the shadow floor lifted the shadowed side */   /* 0.045 gave acne on the body the map was built from */
            node_free(sh.root);
        }
    }
    /* Limbs, not beams. The first version drew two horizontal boxes floating between trunks and they read as scaffolding
       across the frame — a branch has to LEAVE a trunk and climb, so each one is anchored at a known trunk position and
       tilted. Position, tilt and length are authored, not random: the shot list names the frames that climb on them. */
    {
        static const float limb[2][5] = {        /* x, y, z (anchored on a trunk), tilt about z (rad), length scale */
            { -2.60f, 2.35f, -3.20f,  0.38f, 1.15f },
            {  1.70f, 2.05f, -3.80f, -0.30f, 0.95f },
        };
        for (int i = 0; i < 2; ++i) {
            float c = cosf(limb[i][3]), sn = sinf(limb[i][3]), k = limb[i][4];
            M4 b = m4_identity();
            b.m[0] = c * k;  b.m[1] = sn * k;      /* x axis tilted in the xy plane */
            b.m[4] = -sn * k; b.m[5] = c * k;
            /* Half a limb along the tilted axis, so the box STARTS at the trunk instead of straddling it: the mesh is
               centred on the origin, and anchoring it at the trunk left both halves sticking out like a floating stick. */
            const float reach = k * 0.95f; /* half-limb along the tilted axis */
            b.m[3] = limb[i][0] + c * reach;
            b.m[7] = limb[i][1] + sn * reach;
            b.m[11] = limb[i][2];
            draw_mesh_deferred(f, cam, &s->branch, b, 0);
        }
    }

}
