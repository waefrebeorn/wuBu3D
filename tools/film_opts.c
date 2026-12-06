/* film_opts.c — one pass over argv, one place where a flag exists.

   The old host had eleven loops, all starting at index 3, each matching one prefix. They are one loop here; a flag added
   to `FilmOpts` and to this switch-shaped chain is visible in both places in the same review diff.
*/
#include "film_opts.h"
#include "../src/wu_film.h"   /* the WU_SET_* names the --set flag accepts */

#include <stdlib.h>
#include <string.h>

void film_opts_parse(int argc, char **argv, FilmOpts *o)
{
    o->out = argc > 1 ? argv[1] : "film_cut.y4m";
    o->wav = argc > 2 ? argv[2] : "film_cut.wav";

    o->lua = NULL;
    o->blur = 0;
    o->spline = 0;
    o->skip_hold = 1;
    o->dust_cap = 0;
    o->exr_frame = -1;
    o->captions = 0;
    o->cast = 0;
    o->ref = 0;
    o->set_override = -1;
    o->framing = 0.0f;
    o->from = 0;
    o->to = -1;
    o->expo = 0.85f;
    o->night = 0;
    o->key_gain = 1.0f;
    o->bounce = 26.0f;
    o->bounce_y = -2.5f;
    o->spec = 0.0f;
    o->rough = 0.35f;
    o->grade = 0.0f;
    o->boil = 0.0f;
    o->dof_focus = 0.0f;
    o->dof_band = 0.0f;

    /* FLAGS MAY COME BEFORE THE PATHS. This used to start at argv[3] on the assumption that argv[1] and argv[2] were
       the two output paths, so `./themark --from=228 --to=230 out.y4m out.wav` handed "--from=228" to the video writer,
       created a file with that name, and then rendered all 15 shots because --to was never parsed. Two runs and 757 MB
       of disk went to that, and both times it looked like a hang rather than a usage error. A positional is now whatever
       does not start with "--". */
    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i];
        if (a[0] != '-' || a[1] != '-') continue;      /* a path, not a flag */
        /* --w and --h TAKE A SEPARATE VALUE, so the value must be consumed here or it is read as a path. That is exactly
           the bug the comment above describes, one layer down: `--w 360 --h 640 out.y4m out.wav` created a video file
           called 360 and an audio file called 640, the render "succeeded", and the real output was never written. */
        if (!strcmp(a, "--w") || !strcmp(a, "--h")) { ++i; continue; }
        if      (!strcmp(a, "--blur"))          o->blur = 1;
        else if (!strcmp(a, "--spline"))        o->spline = 1;
        else if (!strcmp(a, "--no-hold"))       o->skip_hold = 0;
        else if (!strcmp(a, "--captions"))      o->captions = 1;
        else if (!strcmp(a, "--cast"))          o->cast = 1;
        else if (!strcmp(a, "--ref"))           o->ref = 1;
        else if (!strncmp(a, "--set=", 6)) {
            const char *v = a + 6;
            if (!strcmp(v, "stage"))      o->set_override = WU_SET_STAGE;
            else if (!strcmp(v, "sign"))  o->set_override = WU_SET_SIGN;
            else if (!strcmp(v, "boxes")) o->set_override = WU_SET_BOXES;
            else if (!strcmp(v, "woods")) o->set_override = WU_SET_WOODS;
        }
        else if (!strncmp(a, "--framing=", 10)) {
            const char *v = a + 10;
            /* These three numbers were 0.60 / 0.15 / 0.32 and every one of them framed the subject smaller than the
               form does. Measured off the reference frames, the figure occupies 60-90% of frame height in a medium; a
               0.32 "medium" put two thirds of the frame on empty road, which is what the vision pass flagged as the
               weakest thing in the wide shot. Wide is still wide (0.42) -- it is a wider lens, not a smaller subject. */
            if (!strcmp(v, "close"))       o->framing = 0.82f;
            else if (!strcmp(v, "wide"))   o->framing = 0.42f;
            else if (!strcmp(v, "medium")) o->framing = 0.62f;
            else o->framing = (float)atof(v);
        }
        else if (!strncmp(a, "--from=", 7))     o->from = atoi(a + 7);
        else if (!strncmp(a, "--to=", 5))       o->to = atoi(a + 5);
        else if (!strncmp(a, "--lua=", 6))      o->lua = a + 6;
        else if (!strncmp(a, "--grade=", 8))    o->grade = (float)atof(a + 8);
        else if (!strncmp(a, "--boil=", 7))     o->boil = (float)atof(a + 7);
        else if (!strncmp(a, "--dof=", 6)) {
            const char *v = a + 6;
            o->dof_focus = (float)atof(v);
            const char *colon = strchr(v, ':');          /* --dof=<focus>[:<band>]: 0 band = derive from the focus */
            o->dof_band = colon ? (float)atof(colon + 1) : 0.0f;
        }
        else if (!strncmp(a, "--dust=", 7))     o->dust_cap = atoi(a + 7);
        else if (!strncmp(a, "--key=", 6))      o->key_gain = (float)atof(a + 6);
        else if (!strncmp(a, "--bounce-y=", 11)) o->bounce_y = (float)atof(a + 11);
        else if (!strncmp(a, "--bounce=", 9))   o->bounce = (float)atof(a + 9);
        else if (!strncmp(a, "--spec=", 7))     o->spec = (float)atof(a + 7);
        else if (!strncmp(a, "--rough=", 8))    o->rough = (float)atof(a + 8);
        else if (!strncmp(a, "--exp=", 6))      o->expo = (float)atof(a + 6);
        else if (!strcmp(a, "--night"))          o->night = 1;
        else if (!strncmp(a, "--exr=", 6))      o->exr_frame = atoi(a + 6);
    }
}
