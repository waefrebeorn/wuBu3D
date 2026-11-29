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

/* Draw the set for one shot: floor strips, room walls, ceiling, sign board and the two mesh boxes with their shadow map. */
/* `s` is not const: draw_mesh_deferred takes Mesh *, and the engine is not const-correct. The protection is that
   FilmSets is OPAQUE to the caller, not a const qualifier that would have to be cast away three lines in. */
/* `extra` is an optional world-space mesh to include in the shadow-casting scene — the character. It is a plain Mesh and
   not a FilmCast so this module never learns what a cast is: a set knows about props, not about who is walking through.
   `extra_pos` is where that mesh stands. The mesh is authored around its own origin, so without the position the
   character cast its shadow at the world origin while standing three metres away — which reads as a floating body. */
void film_build_set(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                    float local, float dur, const float glow_gain[3], const Mesh *extra, V3 extra_pos, int night);

#endif
