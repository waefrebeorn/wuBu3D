/* film_sets — the SET: everything the camera looks at, built once and drawn per shot.
   Split out of film_cut.c, which had grown to 587 lines of timeline, set, lighting and post in one function. A set is a
   coherent module: it owns its albedo textures, the sign's pixel buffer and the box mesh, and exposes an OPAQUE handle so
   the host cannot reach in and start poking pixels — the last time the RGB lived in film_cut's locals, three different
   shots disagreed about what the floor was.
   Self-contained: this header pulls in only what a caller needs to name, not what the set needs to work. */
#ifndef FILM_SETS_H
#define FILM_SETS_H

#include "../src/wu_mesh.h"   /* Mesh, for the optional shadow caster */

#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_film.h"      /* FilmShot: the set name and camera the host passes in */

typedef struct FilmSets FilmSets;    /* opaque: albedo, the sign buffer, the box mesh */

FilmSets *film_sets_new(void);
void      film_sets_free(FilmSets *);
/* WHERE AN INSERT'S SUBJECT ACTUALLY IS, in world space, for the shots whose object has a fixed home in the set.
   Returns 1 when the set knows, 0 when it does not (the caller keeps the authored look point). The camera uses this
   because an insert is pointed at an authored look point, not at the object: on THE CLOSED the sign spans x -1.2..1.6
   while the look point sits at x -0.6, and the board came out two thirds across the frame with "THE ROOM" clipped. */
int       film_insert_aim(int set, float out[3]);

/* Draw the set for one shot: floor strips, room walls, ceiling, sign board and the two mesh boxes with their shadow map. */
/* `s` is not const: draw_mesh_deferred takes Mesh *, and the engine is not const-correct. The protection is that
   FilmSets is OPAQUE to the caller, not a const qualifier that would have to be cast away three lines in. */
/* `extra` is an optional world-space mesh to include in the shadow-casting scene — the character. It is a plain Mesh and
   not a FilmCast so this module never learns what a cast is: a set knows about props, not about who is walking through.
   `extra_pos` is where that mesh stands. The mesh is authored around its own origin, so without the position the
   character cast its shadow at the world origin while standing three metres away — which reads as a floating body. */
/* Per-shot properties of WU_SET_RAIL. A signal's lamp state and a train's position belong to the shot, but they
   are not worth a field on FilmShot: every other caller would have to learn about a railway to render a room. */
void film_set_lamp(int state);           /* 0 = red+white, 1 = red+green, 2 = red+amber+green */
void film_set_train(int x10, int two);
void film_set_wet(int wet);
void film_set_mark(int on);
/* the lamp post in the WOODS set: 0 = none, 1..3 = head brightness. */
void film_set_post(int state);
int  film_post_state(void);
void film_post_at(float out[3]);
float film_woods_lens_clear(float x, float z);
/* the woods builder itself, split into film_sets_woods.c to keep this file's dispatcher under the size gate */
void film_woods_build(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                      float local, const Mesh *extra, V3 extra_pos, int night);
/* the classroom builder (film_classroom.c): shell + desk rows + chalkboard/poster/clock tiles */
void film_classroom_build(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                          float local, float dur, const float glow_gain[3], const Mesh *extra,
                          V3 extra_pos, int night);
void film_woods_leave(void);            /* WOODS: the chalk mark on the near trunk (1 = the shot shows it) */              /* 1 = ground is wet: puddles drawn on the ballast */   /* train centre in tenths of a metre; two = a second train nose-to-nose */
void film_set_night(int on);            /* 1 = the street is lit for night: no day clouds, no daylight sky */
void film_set_car(float x);              /* MAIN STREET: park the car at x instead of driving it on the clock (-999 = clock) */
void film_set_stand(int on);                          /* 0 = the hot dog stand is gone (the town edited it out) */
void film_set_crowd(int n);                           /* ranks of n figures behind the lead (0 = none); the shot's crowd field */
void film_set_cover(int on);
void film_set_signmode(int m);
void film_set_hydrant(int body, int cap);
void film_set_centre(int mode);
void film_set_crosswalk(int on, int beacon);
void film_set_bus(int mode);
int  film_night(void);   /* the hour, for set code that has to know whether it is drawing dusk */
void film_set_bus_place(float x, float z);   /* the shot says where; the builder no longer decides */
void film_set_whiteline(int on);             /* paint the pavement white line this shot (0 = none) */
/* 1 if the point is inside the street stand's volume; the derived-framing pass refuses to put the lens there. */
int  film_set_stand_blocks(int set, float x, float y, float z);   /* is this point inside the MAIN ST stand? (item 28) */

void film_build_set(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                    float local, float dur, const float glow_gain[3], const Mesh *extra, V3 extra_pos, int night);

#endif
void film_sets_frame(int k);
