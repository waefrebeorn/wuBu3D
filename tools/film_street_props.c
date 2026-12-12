/* film_street_props.c — the street's moving furniture: the school bus and the 1934 crossing.

   Split out of film_street.c by WORKQUEUE item 22, the second time this lane outgrew the size gate: `49a7222`
   added film 9's bus and film 10's crossing inline inside film_street_draw and took that file to 610 lines
   against a limit of 600. The move is a MOVE and not a rewrite — every number, draw order and tint below is the
   text that ran before — which is why street_gate compares rendered frames byte for byte against the unsplit
   build instead of trusting the diff.

   What is here and what is not: the ground, the road, the rail, the towers and the shop are the set, and they
   stay in film_street.c. What moved is the two props a shot can switch on and off (`film_set_bus`,
   `film_set_crosswalk`), because each is the subject of its own film rather than part of the street's
   architecture. A shot with neither switch on draws none of this file.

   The two primitives these props are made of cannot move with them: `film_street_box_quads` and
   `film_street_disc_v` are shared with every other prop in the lane, so they are declared in film_sets_priv.h
   and stay defined in film_street.c. A copy of them here would be exactly what a split must not do — two
   versions of the same box, drifting apart one film at a time.
*/
#include <stdio.h>
#include <stdlib.h>
#include "film_sets_priv.h"

#include "../src/wu_math.h"
#include "../src/wu_tex.h"

/* Crossing paint geometry + bus cream, named once (values unchanged): the stripes sit
   at a measured height above the road strips (anything lower was painted under them). */
#define CROSSING_PAINT_Y  0.032f /* stripe quad height: above the 0.02 road strip pass */
#define CROSSING_Z0       (-1.85f) /* stripe near edge */
#define CROSSING_Z1       (-3.30f) /* stripe far edge */
#define BUS_CREAM_R       0.93f    /* destination board cream (also the magenta-test colour) */
#define BUS_CREAM_G       0.92f
#define BUS_CREAM_B       0.88f

/* Per-shot set switches owned by the caller (toon_camera.c), same pattern as the bus place. */
static int g_whiteline = 0;
void film_set_whiteline(int on) { g_whiteline = on; }

/* The crossing (film 10). Paint first, then the lamps that predate the paint: stripes are what a 1934 crossing
   got after the fact, and the beacons are what it had instead. Two flags in, no state read: the caller owns the
   per-shot switch, so this translation unit cannot disagree with film_street.c about which shot it is. */
void film_street_crossing(Frame *f, Cam *cam, FilmSets *s, int stripes, int beacons)
{
    const float white[3] = { 0.92f, 0.92f, 0.88f };
    /* THE WHITE LINE (twobit): one thick painted stripe across the pavement between the waiting marks
       (z 2.2..2.75) and the kerb (z -1.60), at the walk surface height 0.22 + 0.015. The story is about
       crossing THIS line; before it existed the actors crossed anonymous paving joints and the event
       never happened on screen. Per-shot like the bus: the shot says whether the line is painted. */
    if (g_whiteline) {
        /* an unlit box, not a textured quad: floor_tex multiplies the tint warm, so a white quad painted
           mustard (measured on screen) -- the line must read WHITE or it is just another paving joint. */
        film_prop_box_quads(f, cam, v3(-2.75f, 0.225f, 1.30f), v3(10.5f, 0.03f, 0.28f),
                            (const float[3]){ 0.95f, 0.95f, 0.93f });
    }
    if (stripes)
        for (int k = 0; k < 7; ++k) {
            float x = -4.05f + 1.35f * (float)k;
            /* 0.032, above the strip ground at 0.02: the road is drawn by the generic strip pass and anything painted
               at 0.012-0.013 sat BENEATH it and was never seen — the crossing film had no crossing for a whole render. */
            V3 st[4] = { v3(x, CROSSING_PAINT_Y, CROSSING_Z0), v3(x + 0.62f, CROSSING_PAINT_Y, CROSSING_Z0),
                         v3(x + 0.62f, CROSSING_PAINT_Y, CROSSING_Z1), v3(x, CROSSING_PAINT_Y, CROSSING_Z1) };
            tex_quad_uv(f, cam, &s->floor_tex, st, v3(0, 1, 0), white, 1, 0, 0, 0.4f, 0.6f);
        }
    if (beacons) {
        /* the 1934 crossing: two poles with orange globes, before there was any paint on the road */
        const float pole[3] = { 0.86f, 0.86f, 0.82f };
        for (int k = 0; k < 2; ++k) {
            float bx = k ? 3.60f : -3.60f;
            film_street_box_quads(f, cam, &s->floor_tex, v3(bx, 1.10f, -1.70f), v3(0.10f, 2.20f, 0.10f), pole, 1);
            film_street_disc_v(f, cam, &s->floor_tex, v3(bx, 2.32f, -1.70f), 0.17f, v3(0, 0, 1),
                               (const float[3]){ 1.00f, 0.52f, 0.06f }, 16);
        }
    }
}

/* The school bus (film 9): a body the film can repaint, with a black window band so the legibility test is
   honest — black lettering on a painted coach, in half-dark. Mode 0 draws nothing, because a set that is only
   sometimes a bus stop should not have to be built twice. */
void film_street_bus(Frame *f, Cam *cam, FilmSets *s, int mode, float px, float pz)
{
    if (!mode) return;
    if (getenv("WU_BUSDBG")) fprintf(stderr, "bus drawn mode %d at (%.2f,%.2f)\n", mode, (double)px, (double)pz);
    if (getenv("WU_BUSDBG")) {
        float sx, sy, sz; V3 vv = v3(px, 1.42f, pz);
        V3 cv = cam_view(cam, vv);
        cam_project(cam, cv, &sx, &sy, &sz);
        fprintf(stderr, "bus screen (%.0f,%.0f) depth %.2f frame %dx%d\n",
                (double)sx, (double)sy, (double)sz, f->w, f->h);
    }
    const float body_c[4][3] = { { 0.0f, 0.0f, 0.0f },
                                 { 0.92f, 0.68f, 0.10f },   /* 1 National School Bus Glossy Yellow */
                                 { 0.62f, 0.12f, 0.12f },   /* 2 red */
                                 { 0.16f, 0.42f, 0.24f } }; /* 3 green */
    /* -6.50, not -3.10: at -3.10 the coach's flank filled the left third and cut across the presenter at chest
       height, so the shot read as a character standing behind a yellow counter rather than a street with a bus in it */
    /* LIFTED OFF THE GROUND. The body used to span y = 0 .. 2.10 with its wheels at x = +-1.02, i.e. INSIDE a body
       1.05 half-wide: the wheels were buried in the shell and the whole thing read as a yellow crate sitting on the
       road with no wheels at all. Raise the shell so there is daylight under it and let the wheels fill that gap. */
    /* PROPORTIONS, NOT PLACEMENT. The shell was 1.05 x 0.86 x 3.60 m on 0.84 m wheels -- a hand-cart, standing
       knee-high, which is why a session of colour, lighting, aim and distance work never once made a viewer read a bus:
       its door was half its length and its windows were a strip near the top of a box shorter than the men. A real
       single-decker is about 2.5 wide, 3.2 tall, 11 long, on 1.24 m wheels. Every feature below is sized against that. */
    const float WR = 0.62f;              /* wheel radius */
    V3 b = v3(px, WR + 1.30f, pz);       /* shell centre: wheels on the road, body 2.60 tall */
    { static const float mag[3] = { BUS_CREAM_R, BUS_CREAM_G, BUS_CREAM_B };
      float dim[3] = { body_c[mode & 3][0] * 0.42f, body_c[mode & 3][1] * 0.42f, body_c[mode & 3][2] * 0.42f };
      film_prop_box_quads(f, cam, b, v3(2.50f, 2.60f, 10.50f),
                          getenv("WU_BUS_MAGENTA") ? mag : dim); }
    /* glazing: inside the shell so the paint shows either side of it, upper half where a bus's windows are */
    /* PANES, not a stripe. One 9.60 m quad read as a black painted band with no glass in it; eight bays with 0.20 m
       pillars between them read as a windscreen row, which is what tells the eye "vehicle" at street distance. */
    /* WINDOWS SIT ON THE SKIN, NOT INSIDE THE BODY. A 2.62 x 0.86 x 1.00 box centred on the shell's axis is enclosed by
       the shell's own front and side faces - a closed box cannot show a window, which is why this vehicle read as a white
       van for three commits and why tinting the panes magenta produced only a z-fighting smear at the seam. Each bay is
       now a 6 cm panel proud of the skin on BOTH sides, 0.86 tall, in the same dark glazing colour. */
    for (int i = 0; i < 8; ++i)
        for (int sd = 0; sd < 2; ++sd)
            film_prop_box_quads(f, cam, v3(b.x + (sd ? 1.28f : -1.28f), b.y + 0.62f, b.z - 4.20f + 1.20f * (float)i),
                                v3(0.06f, 0.86f, 1.00f), (const float[3]){ 0.070f, 0.082f, 0.098f });
    /* the one high-contrast mark every bus has: a white destination board under the roofline */
    /* a board, not a roof: at 6.40 m long it covered the whole roofline and the bus read WHITE with a yellow stripe */
    film_prop_box_quads(f, cam, v3(b.x, b.y + 1.16f, b.z + 3.20f), v3(2.30f, 0.18f, 1.80f),
                        (const float[3]){ BUS_CREAM_R, BUS_CREAM_G, BUS_CREAM_B });
    /* kerb-side door, tall enough for a person: this is where the story's boarding happens */
    film_prop_box_quads(f, cam, v3(b.x - 1.27f, b.y - 0.28f, b.z + 3.55f), v3(0.06f, 1.90f, 1.10f),
                        (const float[3]){ 0.86f, 0.86f, 0.84f });
    /* THE FRONT FACE: raked windscreen, blind above it, two lamps low. 2 cm proud of the shell to avoid z-fighting.
       IT WAS ON THE FAR END. Built at b.z + 5.28, the front faced away from the kerb the scene is played on - the men and
       the lens are on the -Z side, so every shot looked at the bus's unbuilt tail and the vehicle read as a yellow wall.
       The front now meets the street. */
    /* THREE BANDS, NOT ONE SLAB. The blind (1.9 m) and the windscreen (2.1 m) were the same width on a 2.5 m vehicle, so
       at kerb distance the cream board swallowed the front and the glass behind it was invisible. Glass 2.1 x 1.2 dark,
       board 1.4 x 0.26 narrow and lifted clear of it: yellow, then glass, then board. */
    film_prop_box_quads(f, cam, v3(b.x, b.y + 0.30f, b.z - 5.28f), v3(2.10f, 1.20f, 0.06f),
                        (const float[3]){ 0.17f, 0.21f, 0.26f });
    film_prop_box_quads(f, cam, v3(b.x, b.y + 1.02f, b.z - 5.26f), v3(1.40f, 0.26f, 0.06f),
                        (const float[3]){ 0.92f, 0.90f, 0.74f });
    for (int k = 0; k < 2; ++k)
        film_street_disc_v(f, cam, &s->floor_tex,
                           v3(b.x + (k ? 0.86f : -0.86f), b.y - 0.62f, b.z - 5.31f),
                           0.17f, v3(0, 0, 1.0f), (const float[3]){ 1.0f, 0.95f, 0.80f }, 10);
    /* TYRE, RIM, HUB. One flat 0.06 disc of radius 0.62 read as a hole punched in the pavement at kerb
       distance - it was mistaken for a lavender puddle for a whole session and survived every ground tint
       because it is not ground. Three discs on the same axis: rubber, a grey rim, a small dark hub. */
    for (int k = 0; k < 2; ++k)
        for (int j = 0; j < 2; ++j) {
            float wx = b.x + (k ? 1.16f : -1.16f);
            float wz = b.z + (j ? 3.30f : -3.30f);
            float nz = k ? 1.0f : -1.0f;
            film_street_disc_v(f, cam, &s->floor_tex, v3(wx, WR, wz + nz * 0.010f), WR * 0.97f,
                               v3(0, 0, nz), (const float[3]){ 0.07f, 0.07f, 0.08f }, 18);
            film_street_disc_v(f, cam, &s->floor_tex, v3(wx, WR, wz + nz * 0.022f), WR * 0.54f,
                               v3(0, 0, nz), (const float[3]){ 0.40f, 0.38f, 0.35f }, 16);
            film_street_disc_v(f, cam, &s->floor_tex, v3(wx, WR, wz + nz * 0.030f), WR * 0.19f,
                               v3(0, 0, nz), (const float[3]){ 0.15f, 0.14f, 0.13f }, 12);
        }
}
