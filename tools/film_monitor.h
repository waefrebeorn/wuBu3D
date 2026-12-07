/* film_monitor — the screen inside the set: a giant CRT standing in the pond, playing its own making-of.

   GAPS section G: @qilua02's goose video performs in front of a huge CRT whose screen shows the video
   being made — clay viewport, then the edit timeline, then export progress, then the upload view
   count. There is no screen-content plane in the engine, so a monitor could only ever be a beige box.
   This adds the missing primitive in the engine's own terms: the screen is a Tex (the wu_tex view over
   an RGB buffer painted here per state) on a perspective-correct tex_quad, exactly like a sign tile,
   carried by a bevelled-box CRT body in the cast's construction language.

   Four states, painted at build: CLAY (gray viewport, grid floor, clay boxes), EDIT (preview pane,
   ruler, three tracks with a waveform lane, red playhead), EXPORT (62% progress bar), UPLOAD (full
   bar + view counter). monitor_draw takes the state; shot-record staging (a monitor_state field) is
   the remaining half, as with the dog's first build. */
#ifndef FILM_MONITOR_H
#define FILM_MONITOR_H

#include "../src/wu_frame.h"   /* Frame, Cam */
#include "../src/wu_math.h"
#include "../src/wu_mesh.h"    /* Mesh */
#include "../src/wu_tex.h"     /* Tex */

#define MON_W 256
#define MON_H 192

typedef enum { MON_CLAY = 0, MON_EDIT, MON_EXPORT, MON_UPLOAD, MON_NSTATES } MonState;

typedef struct {
    Mesh body;                 /* CRT shell, bezel, stand — authored in monitor-local space */
    uint8_t *px[MON_NSTATES];  /* painted screen buffers, one per state */
    Tex tex[MON_NSTATES];      /* views over px[] */
} Monitor;

Monitor *monitor_new(void);
void monitor_free(Monitor *m);

/* Draw at ground point pos (the stand's base centre; sink it below the waterline from the caller),
   facing yaw_degrees, tilted back tilt_degrees (positive tips the screen face up), scaled by
   `scale` (1 = the authored desk CRT ~1.1 m tall; the pond prop wants ~3). */
void monitor_draw(Frame *fr, Cam *cam, const Monitor *m, V3 pos, float yaw_degrees, float tilt_degrees,
                  int state, float scale);

#endif /* FILM_MONITOR_H */
