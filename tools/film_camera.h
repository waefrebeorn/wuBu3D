/* film_camera — where the camera is, for one instant of one shot.

The timeline knows which shot is playing and what its authored camera is; this module knows how a motion option bends that
authored camera over time. Those are different questions and the answers used to sit in the middle of film_cut's frame loop,
where the only way to test "does the spline pass through the keyframes" was to render a film and look at it.

Three options live here, and each has a rule that cost a render to learn:

  spline  Catmull-Rom through the cameras of the neighbouring shots, so the path passes THROUGH every keyframe and is C1
          across a cut in parameter space even though the cut is hard in time. Clamped at the ends: there is no shot -1.
  boil    Frame-quantised on purpose. The films are on twos, and a boil that changed on a held frame would fight the hold;
          the seed mixes the shot index so two shots never shimmer in lockstep.
  drift   The bare camera moves a little within its own shot. `a` is the drift fraction, and the caller supplies it because
          the fraction depends on the shot's own duration, which the timeline owns.
*/
#ifndef FILM_CAMERA_H
#define FILM_CAMERA_H

#include "../src/wu_math.h"
#include "../src/wu_camera.h"
#include "../src/wu_film.h"

/* Camera for `sh` at drift fraction `a` in [-0.05, 0.05], with the optional spline and boil applied.
   `spline` and `boil` are 0 for plain drift. `frame` and `shot` seed the boil. */
Cam film_camera_solve(const WuFilm *fl, const FilmShot *sh, int shot, float a,
                      int spline, float boil, unsigned frame, int w, int h);

#endif
