/* film_street_ground -- the city ground/disc/ring/plate quad helpers, moved out of film_street_city.c by
   the size gate (679 lines). The city draw path and its prop-switch globals stay in film_street_city.c;
   these helpers take everything as parameters and touch no global state. Declarations in film_sets_priv.h. */
#include "film_sets_priv.h"

/* Full turn for the disc/ring fan loops (value unchanged). */
#define SG_TAU 6.28318531f
#include "../src/wu_math.h"
#include "../src/wu_tex.h"
#include "../src/wu_mesh.h"
#include "../src/wu_shadow.h"
#include "../src/wu_render.h"    /* draw_mesh_deferred */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

void plate_quad(Frame *f, Cam *cam, FilmSets *s, V3 c, float w, float h)
{
    float z = c.z + (cam->eye.z > c.z ? 0.004f : -0.004f);
    int front = cam->eye.z > c.z;
    V3 q[4];
    if (front) {
        q[0] = v3(c.x + w * 0.5f, c.y - h * 0.5f, z); q[1] = v3(c.x - w * 0.5f, c.y - h * 0.5f, z);
        q[2] = v3(c.x - w * 0.5f, c.y + h * 0.5f, z); q[3] = v3(c.x + w * 0.5f, c.y + h * 0.5f, z);
    } else {
        q[0] = v3(c.x - w * 0.5f, c.y - h * 0.5f, z); q[1] = v3(c.x + w * 0.5f, c.y - h * 0.5f, z);
        q[2] = v3(c.x + w * 0.5f, c.y + h * 0.5f, z); q[3] = v3(c.x - w * 0.5f, c.y + h * 0.5f, z);
    }
    /* DARKENED, BECAUSE THE SIGN WAS WINNING THE EYE. Critic 3: the first thing a viewer looks at in frame 600 was the
       saturated green plate, not the face -- a background element brighter than the subject. The texture is unchanged; the
       quad is tinted to 0.70/0.76/0.72, which drops it a quarter in value and pulls the saturation back, so the sign still
       reads as a street sign and the face gets the first look. */
    const float plate_tint[3] = { 0.70f, 0.76f, 0.72f };
    tex_quad_uv(f, cam, &s->st_tex2, q, v3(0, 0, front ? 1.0f : -1.0f), plate_tint, 1, 0, 0, 1.0f, 1.0f);
}

/* A disc, built from the existing quad primitive: each wedge is a quad whose last two vertices are the same
   point, so tex_quad's second triangle is degenerate and tex_tri rejects it on zero area, leaving one clean
   triangle per segment. 24 segments reads as a circle at 540 px; 8 reads as an octagon.
   This is the engine's first round prop: wheels, coins, gauges, covers. */
void disc_quads(Frame *f, Cam *cam, const Tex *t, V3 c, float r, V3 n, const float *tint, int segs)
{
    for (int i = 0; i < segs; ++i) {
        float a0 = SG_TAU * (float)i / (float)segs;
        float a1 = SG_TAU * (float)(i + 1) / (float)segs;
        V3 q[4];
        q[0] = c;
        q[1] = v3(c.x + cosf(a0) * r, c.y, c.z + sinf(a0) * r);
        q[2] = v3(c.x + cosf(a1) * r, c.y, c.z + sinf(a1) * r);
        q[3] = q[2];
        tex_quad(f, cam, t, q, n, tint, 1);
    }
}

/* A ring of radius r and half-width w — the lip of a hole, seen from above. */
void ring_quads(Frame *f, Cam *cam, const Tex *t, V3 c, float r, float w, V3 n, const float *tint, int segs)
{
    for (int i = 0; i < segs; ++i) {
        float a0 = SG_TAU * (float)i / (float)segs;
        float a1 = SG_TAU * (float)(i + 1) / (float)segs;
        V3 q[4];
        q[0] = v3(c.x + cosf(a0) * (r - w), c.y, c.z + sinf(a0) * (r - w));
        q[1] = v3(c.x + cosf(a0) * (r + w), c.y, c.z + sinf(a0) * (r + w));
        q[2] = v3(c.x + cosf(a1) * (r + w), c.y, c.z + sinf(a1) * (r + w));
        q[3] = v3(c.x + cosf(a1) * (r - w), c.y, c.z + sinf(a1) * (r - w));
        tex_quad(f, cam, t, q, n, tint, 1);
    }
}

/* A ground plane, tiled in BOTH axes. tex_tri refuses a triangle whose corner sits behind the eye plane — there is no
   near clipping anywhere in this rasteriser — and a ground quad 24 m wide always has a corner behind the view plane
   once the camera is yawed even 15 degrees. That is why the road and both pavements were silently missing from every
   street frame while the yellow centre line (a narrow quad) drew fine: the pavement was not bright, it was absent.
   Columns of ~3 m keep the tile under the lens in front of it — the same 9-column trick the generic floor strips use.
   `zb` may be less than `za`; adjacent tiles share their edge exactly, never overlap (an overlap is coplanar
   z-fighting, which reads as a bright shimmering seam). */
int street_ground(Frame *f, Cam *cam, FilmSets *s, const float tint[3], float xa, float xb,
                         float za, float zb, float y, int nx, int nz, float dv, int line)
{
    /* dv IS THE PAVEMENT'S GRAIN AND IT USED TO BE DEAD. This leaf took a repeat argument and then threw it away -
       `(void)dv; the step is authored by the caller's grid` - while the UV below hardcoded 0.25 for every tile of every
       ground in the film. Two caller-side changes to that argument therefore did nothing at all, which is exactly what two
       byte-identical renders said, and the hardcoded 0.25 is the paving lattice: 0.25 UV over an 8-texel road texture is
       one texel per half metre, and at that magnification the grain reads as a grid of joints. Honouring the argument makes
       the repeat a property of the surface instead of a fact about this function, and lets the near pavement be finer than
       the far one without a second copy of the leaf. */
    /* THE GROUND HAD NO ADDRESS. Four colour edits went nowhere because this pass emits through tex_quad_uv, which the
       bq draw log never saw, so the plane the whole film stands on could not be named in a frame. Now it says who it is. */
    if (getenv("WU_DRAW_LOG"))
        fprintf(stderr, "ground %d tint %.3f %.3f %.3f  x %g..%g z %g..%g y %g n %dx%d\n",
                line, tint[0], tint[1], tint[2], xa, xb, za, zb, y, nx, nz);
    int px = 0;
    for (int iz = 0; iz < nz; ++iz) {
        float z0 = za + (zb - za) * (float)iz / (float)nz;
        float z1 = za + (zb - za) * (float)(iz + 1) / (float)nz;
        for (int ix = 0; ix < nx; ++ix) {
            float x0 = xa + (xb - xa) * (float)ix / (float)nx;
            float x1 = xa + (xb - xa) * (float)(ix + 1) / (float)nx;
            /* OVERLAP, DO NOT ABUT. These tiles meet edge to edge at one height, and two quads that abut rasterise a
               hairline gap along every shared edge - which draws the pavement as a grid of squares the size of the tile,
               about 1.7 m here. It is not the texture and not the UV: it is the join. Growing each tile 1.5 cm past its
               neighbour closes the seam, and because both tiles sample the same material at the same height the overlap
               is invisible where they share pixels. */
            /* 1.5 cm WAS NOT ENOUGH. The tile overlap was tried at 15 mm and the dark lines survived on a flat magenta
               pavement, which is the proof that they are the ROAD showing through the joins rather than anything in the
               material: with the walk tinted magenta the surface went magenta and the lines stayed dark. At this tile size
               a 15 mm lap is under one per cent of the gap's visible width once perspective spreads it, so the lap is now
               5 cm - still invisible where two tiles share pixels, and wide enough that no seam survives it. */
            /* THE LAP WENT THE WRONG WAY DOWN Z, AND THAT IS THE SKY THROUGH THE PAVEMENT. This call runs za 7.20 to
               zb -1.60 - z DECREASING - while the quad added +0.05 to z1 unconditionally, so on this axis the "overlap"
               SUBTRACTED five centimetres from every tile and opened a 5 cm hole along every row boundary instead of
               closing one. Through those holes the frame's clear colour shows, which is why the bands of sky in the paving
               are the exact colour of the sky, why they are perfect rows parallel to the horizon, and why every albedo
               probe read pavement: there is no surface there at all. It also explains the note above - 15 mm and then
               5 cm of lap "changed nothing" because each one made the gaps wider while looking like a fix. */
            float zlap = (zb >= za) ? 0.05f : -0.05f;
            V3 q[4] = { v3(x0, y, z0), v3(x1 + 0.05f, y, z0), v3(x1 + 0.05f, y, z1 + zlap), v3(x0, y, z1 + zlap) };
            /* ROAD MATERIAL, not the room's floor. `tint` has always been an asphalt colour, but it was multiplying a
               BROWN WOOD material, and brown x asphalt-grey is tan -- the dirt field every city shot stood on. */
            /* TESTED AND REVERTED: sampling a flat white tile here did not remove the lavender patch at the actors'
               feet (so the ground texture is not its source) and it turned the pavement cream by dropping the material
               that darkens it. The road_tex stays; the patch lives in the cast. */
            /* THE GRID WAS A UV RESET, NOT A SEAM. tex_quad_uv takes u0/v0 and this call passed 0,0 for every tile, so each
               tile restarted the texture at its own corner and the grain pattern jumped along every boundary - a grid the
               size of the tile, about 1.7 m, drawn by the texture rather than by the geometry. (Overlapping the tiles by
               1.5 cm first changed nothing, which is what proved the join was not the cause.) The origin now comes from the
               tile's WORLD position, so the texture runs continuously across the whole pavement and the only thing repeating
               is the material itself. */
            int got = tex_quad_uv(f, cam, &s->road_tex, q, v3(0, 1, 0), tint, 1,
                                  x0 * dv, z0 * dv, (x1 - x0) * dv, (z1 - z0) * dv);
            if (getenv("WU_GROUND_DEBUG") && iz == 1 && ix == 3) {
                V3 a = cam_view(cam, q[0]), b = cam_view(cam, q[1]), c2 = cam_view(cam, q[2]), d2 = cam_view(cam, q[3]);
                fprintf(stderr, "  tile(%d,%d) y=%.2f z %.2f..%.2f -> %d px  viewz %.2f %.2f %.2f %.2f\n",
                        iz, ix, (double)y, (double)z0, (double)z1, got,
                        (double)a.z, (double)b.z, (double)c2.z, (double)d2.z);
            }
            px += got > 0;
        }
    }
    return px;
}
