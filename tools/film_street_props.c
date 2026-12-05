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

/* The crossing (film 10). Paint first, then the lamps that predate the paint: stripes are what a 1934 crossing
   got after the fact, and the beacons are what it had instead. Two flags in, no state read: the caller owns the
   per-shot switch, so this translation unit cannot disagree with film_street.c about which shot it is. */
void film_street_crossing(Frame *f, Cam *cam, FilmSets *s, int stripes, int beacons)
{
    const float white[3] = { 0.92f, 0.92f, 0.88f };
    if (stripes)
        for (int k = 0; k < 7; ++k) {
            float x = -4.05f + 1.35f * (float)k;
            /* 0.032, above the strip ground at 0.02: the road is drawn by the generic strip pass and anything painted
               at 0.012-0.013 sat BENEATH it and was never seen — the crossing film had no crossing for a whole render. */
            V3 st[4] = { v3(x, 0.032f, -1.85f), v3(x + 0.62f, 0.032f, -1.85f),
                         v3(x + 0.62f, 0.032f, -3.30f), v3(x, 0.032f, -3.30f) };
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
    V3 b = v3(px, 1.42f, pz);
    /* FAILED 2026-12-05: dropping the texture (NULL, flag 0) to let the shell take body_c[1] yellow turned the body
       BLACK, not yellow -- so the 4th argument is not a texture switch but a shade/colour switch, and the shell's
       colour is being sampled from floor_tex, which is why a mode-1 bus renders maroon-brown at every distance.
       Reverted to the textured call; the real fix is a flat-colour draw path for props. */
    { static const float mag[3] = { 1.0f, 0.0f, 1.0f };
      film_prop_box_quads(f, cam, b, v3(1.05f, 0.86f, 3.60f),
                          getenv("WU_BUS_MAGENTA") ? mag : body_c[mode & 3]); }
    /* FAILED 2026-12-05 and fixed: the band was 1.13 wide against a 1.05 shell (deliberately proud "so it is not a
       stripe painted inside"), which from the side covered the whole flank and made a yellow bus read BLACK between two
       men. Inside the shell (1.02/1.03) and thinner (0.22), so the glazing is a strip and the paint is the vehicle. */
    film_prop_box_quads(f, cam, v3(b.x, b.y + 0.44f, b.z), v3(1.02f, 0.22f, 3.34f),
                          (const float[3]){ 0.06f, 0.07f, 0.09f });
    /* A BUS HAS TO BE READ AS A BUS AT TEN METRES, not as a fence with wheels. Three things carry the read and none of
       them were there: brighter glass so the window band is not dark-on-dark against a shaded flank, a white
       destination board above it (the one high-contrast mark a bus always has), and a door on the kerb side so the
       thing the story needs -- someone getting on -- has somewhere to happen. */
    film_prop_box_quads(f, cam, v3(b.x, b.y + 0.44f, b.z), v3(1.03f, 0.22f, 3.36f),
                          (const float[3]){ 0.30f, 0.38f, 0.46f });
    film_prop_box_quads(f, cam, v3(b.x, b.y + 0.66f, b.z), v3(1.14f, 0.07f, 3.20f),
                          (const float[3]){ 0.93f, 0.92f, 0.88f });
    film_prop_box_quads(f, cam, v3(b.x - 1.08f, b.y - 0.06f, b.z + 2.35f),
                          v3(0.03f, 0.62f, 0.50f), (const float[3]){ 0.86f, 0.86f, 0.84f });
    /* THE FRONT FACE. A bus is legible by its end: a swept windscreen, a destination blind above it and two lamps
       low down. Without these the body is a shed with windows from every angle but the flat side, which is exactly what
       the bus beat rendered. z + 3.62 is the nose the street sees from the kerb, 2 cm proud of the shell so it is not z-fighting with the panel. */
    film_prop_box_quads(f, cam, v3(b.x, b.y + 0.40f, b.z + 3.62f), v3(0.86f, 0.42f, 0.03f),
                          (const float[3]){ 0.22f, 0.27f, 0.32f });
    film_prop_box_quads(f, cam, v3(b.x, b.y + 0.74f, b.z + 3.60f), v3(0.80f, 0.11f, 0.04f),
                          (const float[3]){ 0.90f, 0.88f, 0.70f });
    for (int k = 0; k < 2; ++k)
        film_street_disc_v(f, cam, &s->floor_tex,
                           v3(b.x + (k ? 0.62f : -0.62f), b.y - 0.34f, b.z + 3.63f),
                           0.13f, v3(0, 0, 1.0f), (const float[3]){ 1.0f, 0.95f, 0.80f }, 10);
    for (int k = 0; k < 2; ++k)
        for (int j = 0; j < 2; ++j)
            film_street_disc_v(f, cam, &s->floor_tex,
                               v3(b.x + (k ? 1.04f : -1.04f), 0.42f, b.z + (j ? 2.30f : -2.30f)),
                               0.42f, v3(0, 0, k ? 1.0f : -1.0f), (const float[3]){ 0.06f, 0.06f, 0.07f }, 14);
}
