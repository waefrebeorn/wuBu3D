/* toon_insert.h -- "is this shot an insert?" in one place.
 *
 * INCLUDED AFTER THE SCRIPT HEADER, ALWAYS. A negative ask in the shot table (want = -1) marks a shot the writer placed
 * by hand with no subject in it: the guard and autofix both aim at the actor, and on an insert that is the wrong solver
 * (measured: autofix swung the car cutaway 25 degrees onto the man, and the frame came back flat sky).
 *
 * The guard depends on TOON_SHOT_WANT, which the script header defines. Tidy this block into toon_lens.h and it is
 * compiled BEFORE that header, the macro expands to 0 everywhere, and autofix quietly takes the shot back -- no error,
 * no warning, one wrong frame.
 */
#ifndef TOON_INSERT_H
#define TOON_INSERT_H

#ifdef TOON_SHOT_WANT
#define TOON_INSERT(sh) ((sh)->want < 0.0f)
#else
#define TOON_INSERT(sh) 0
#endif

#endif
