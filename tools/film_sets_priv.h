/* film_sets_priv — the set's own record, and the door into its street lane.

   `film_sets.h` is what a caller sees, and it is deliberately opaque: a host names a set, a shot and a
   camera, and cannot reach into the albedo. But a set that had grown to 914 lines was two modules
   pretending to be one, and the second module needs the struct. This header is the seam: it is included
   by film_sets.c and film_street.c, never by a host, so the handle stays opaque where opacity matters
   and the split does not need an accessor for every field.

   The lane behind these declarations is WU_SET_RAIL, WU_SET_CITY and WU_SET_WORKSHOP — the sets imported
   from the box's film lane (WORKQUEUE item 19). They are one module because they are one world: the
   railway's ballast, the street's asphalt and the workshop's crates are painted with the same two tiles,
   and they share the box-with-six-quads primitive, the per-shot prop switches and the street sign buffer.
   Splitting them from each other would put the shared helper in a third file and turn one decision (what
   a street is made of) into three. */
#ifndef FILM_SETS_PRIV_H
#define FILM_SETS_PRIV_H

#include "film_sets.h"
#include "../src/wu_tex.h"   /* Tex: the set owns its albedo tiles */

struct FilmSets {
    uint8_t sign_px[512 * 256 * 3];
    /* the floor is boards too: same reason as the wall, one value under any light reads as a coloured card */
    uint8_t floor_px[16 * 16 * 3];
    uint8_t boxa_px[3], boxb_px[3];
    /* THE WALL IS A SURFACE, NOT A COLOUR. As a 1x1 texture every wall was one value under any light, which is why the
       room read as a purple box no matter what the key did: 16x16 of vertical planks with a seam and a per-plank
       variation gives the eye something to read as a wall. Deterministic by index, like the grass and the asphalt, so the
       film renders identically everywhere. */
    uint8_t wall_px[16 * 16 * 3];
    uint8_t grass_px[8 * 8 * 3];   /* 8x8 detail: one pixel of grass is a flat card at any resolution */
    uint8_t dirt_px[8 * 8 * 3];    /* night ground: warm torchlight on green grass goes olive, on dirt it stays warm */
    /* ROAD: a grey 8x8 with the same kind of deterministic variation as grass and dirt. The street sets were painting
       their ground with floor_tex -- the ROOM's brown floor -- tinted with a colour meant for asphalt, and the result was a
       tan field under every city shot. Material and tint have to agree or the tint is just a brown filter on brown wood. */
    uint8_t road_px[8 * 8 * 3];
    Tex road_tex;
    Tex dirt_tex;
    Tex grass_tex;
    Tex sign_tex, floor_tex, wall_tex, boxa_tex, boxb_tex;
    uint8_t st_px[512 * 128 * 3]; /* RGB bytes, not pixels: 512*128 px at three channels is 196,608 bytes */
    uint8_t st_px2[512 * 128 * 3];/* the same plate, unflipped, for surfaces whose u axis runs the other way */
    Tex st_tex, st_tex2;
    Mesh box;
    Mesh trunk;        /* woodland: a tall brown post, instanced seven times per shot */
    Mesh branch;       /* woodland: a low limb, for the climbing shots */
    Mesh tree;         /* woodland: trunk + canopy as ONE mesh, so a tree is an instance and not a post */
    Mesh car;          /* MAIN STREET: two boxes and a windscreen, driven by `local` */
    Mesh bare;         /* woodland: a trunk with no canopy — the far band, where a canopy is a few pixels of green */
    float one[3];
};

/* Build the lane's own state: the two street-sign tiles and the car mesh. Called by film_sets_new, so a
   set that is never asked for a street is still safe to allocate and free. */
void film_street_init(FilmSets *s);
void film_street_free(FilmSets *s);

/* Draw one rail/street/workshop shot. `local` is the shot's own clock; the car is driven by it. */
void film_street_draw(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                      float local, float dur, const Mesh *extra, V3 extra_pos);

/* The lane's two props primitives, shared so a split does not copy them. `film_street_props.c` (item 22) draws
   the bus and the crossing out of these two calls; every other prop in the lane — rail, city, workshop — is made
   of them as well.
   They are defined in film_street.c and declared here only because the props TU needs them: a second copy of
   "one box, six textured quads" is how two versions of the same prop start drifting apart. */
void film_street_box_quads(Frame *f, Cam *cam, const Tex *t, V3 c, V3 s, const float tint[3], int two_sided);
void film_prop_box_quads(Frame *f, Cam *cam, V3 c, V3 s, const float col[3]);
void plate_quad(Frame *f, Cam *cam, FilmSets *s, V3 c, float w, float h);
void disc_quads(Frame *f, Cam *cam, const Tex *t, V3 c, float r, V3 n, const float *tint, int segs);
void ring_quads(Frame *f, Cam *cam, const Tex *t, V3 c, float r, float w, V3 n, const float *tint, int segs);
int street_ground(Frame *f, Cam *cam, FilmSets *s, const float tint[3], float xa, float xb, float za, float zb, float y, int nx, int nz, float dv, int line);
void film_street_disc_v(Frame *f, Cam *cam, const Tex *t, V3 c, float r, V3 n, const float *tint, int segs);

/* MAIN STREET (item 23): the city branch, moved whole out of film_street.c when that file hit 637 lines. The
   per-shot switches it reads (stand, cover, sign shape, hydrant colours, centre line, crossing, bus, car
   position) moved with it, so the two translation units cannot disagree about which shot is being drawn. */
void film_street_city(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                      float local, const Mesh *extra, V3 extra_pos);

/* The street's moving furniture (item 22): the school bus, and the crossing with its beacons. Two flags each
   and no state of their own — the switches are read by their caller (film_street_city.c since item 23), so the
   translation units cannot disagree about which shot is being drawn. `mode` 0 and `stripes`/`beacons` 0 draw
   nothing. */
void film_street_crossing(Frame *f, Cam *cam, FilmSets *s, int stripes, int beacons);
void film_street_bus(Frame *f, Cam *cam, FilmSets *s, int mode, float px, float pz);
/* the world behind the argument: buildings with windows and doors, trees, lamps, parked cars */
void film_street_dress(Frame *f, Cam *cam, FilmSets *s, const FilmShot *shot);

#endif

/* THE SKY AND THE CROWD live in their own files (the city branch passed the 600-line gate). Both are drawn from
   film_street_city, both take the camera's own axes or the lead's mark, and neither owns state the other needs. */
void film_street_sky(Frame *f, Cam *cam, const Tex *t);
void film_street_crowd(Frame *f, Cam *cam, const Tex *t, float local, float gy);
void film_street_crowd_lead(V3 p);

/* Ranks of N figures behind a lead: the crowd scale reference 11 measures. WU_CROWD_N, 0 = no change. */
void film_set_crowd(int n);
void film_crowd_massing(Frame *f, Cam *cam, const Tex *t, float gy, int count, float tm, float dist0, float dz,
                        float spacing, float yaw);

/* film_street_rail.c -- split out of film_street.c when it reached 690 lines. The signal head and the locomotive share
   no state with the ground, the walkway or the actor's marks. */
void  film_street_rail_lamp(Frame *f, Cam *cam, const Tex *t, float x, float y, float z, float r, float g, float b);
void  film_street_rail_train(Frame *f, Cam *cam, const Tex *t, float cx, float dir);
extern float film_street_train_z;          /* depth offset: a background train belongs on the far road */
int   film_street_emit_off(int line);      /* WU_NO_EMIT=1 bisects the emissive draws by source line */
