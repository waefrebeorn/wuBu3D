/* film_keyboard — the giant keyboard a performer stands on.

   GAPS section G: in @qilua02's pond the goose performs on a giant keyboard — a platform shaped like
   the input device of the medium the whole video is made of. There is no such prop kind. This builds
   it at 5x Cherry scale (1u pitch 19.05 mm -> 0.095 m; full ANSI main block, 15u rows, 6.25u
   spacebar), because a keyboard reads by its layout, not its bevels: function row, number row with a
   wide backspace, tab/caps/shift rows at their real unit widths, and the long spacebar as its own
   mesh so a footstep can dip it (press 0..1). Keycap tops sit at KB_TOP_Y in local space — staging
   a character or the dog ON the keyboard is placing their ground point there (tilt aside). */
#ifndef FILM_KEYBOARD_H
#define FILM_KEYBOARD_H

#include "../src/wu_frame.h"   /* Frame, Cam */
#include "../src/wu_math.h"
#include "../src/wu_mesh.h"    /* Mesh */

typedef struct {
    Mesh base;    /* case slab + top plate */
    Mesh keys;    /* every keycap except the spacebar, merged */
    Mesh space;   /* the spacebar alone, so a step can dip it */
} Keyboard;

#define KB_PITCH 0.095f        /* 1u at 5x Cherry (19.05 mm x 5) */
#define KB_TOP_Y 0.085f        /* keycap top surface, keyboard-local */
#define KB_W 1.62f             /* case width including margins */
#define KB_D 0.74f             /* case depth including margins */

Keyboard *keyboard_new(void);
void keyboard_free(Keyboard *kb);

/* Draw at ground point pos, facing yaw_degrees; tilt_degrees raises the back edge (a real keyboard's
   feet). press 0..1 dips the spacebar under a footstep. */
void keyboard_draw(Frame *fr, Cam *cam, const Keyboard *kb, V3 pos, float yaw_degrees, float tilt_degrees,
                   float press);

#endif /* FILM_KEYBOARD_H */
