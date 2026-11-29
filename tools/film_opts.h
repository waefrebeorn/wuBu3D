/* film_opts — the film host's flags, parsed once.

   `film_cut.c` used to scan argv eleven separate times, once per flag, each loop with its own starting index and its own
   default buried in a comment. The loop count was not the problem; the problem was that a flag could be added to the
   parser and forgotten by one of the eleven readers, and nothing would say so (`--spec` was parsed above the code that
   consumed it, which is how it shaded with an unparsed zero for one build).

   This is a plain struct on purpose: it is a value, read by the host, with no invariant to protect. The defaults carry
   the measurements that produced them, because a default with no number behind it is a guess someone will "improve".
*/
#ifndef FILM_OPTS_H
#define FILM_OPTS_H

typedef struct {
    /* positional: output paths */
    const char *out;          /* argv[1] or film_cut.y4m */
    const char *wav;          /* argv[2] or film_cut.wav */
    const char *lua;          /* --lua=<file>: the edit from a script instead of C (only in the WU_HAVE_WUA build) */

    int   blur;               /* --blur: 180 deg shutter, accumulated sub-frames */
    int   spline;             /* --spline: camera travels a Catmull-Rom through the shot cameras */
    int   skip_hold;          /* --no-hold turns the on-twos hold OFF (default 1 = holding is on) */
    int   dust_cap;           /* --dust=<n>: particle budget; 0 = no dust */
    int   exr_frame;          /* --exr=<k>: export that frame as beauty+Z+normals; -1 = none */
    int   set_override;       /* --set=woods|stage|sign|boxes: force one set (single-shot tests) */
    float framing;            /* --framing=wide|medium|close: subject fraction of frame height (0 = use the shot's camera) */
    int   from, to;           /* --from=<k> --to=<k>: render only this frame range (chunked full-res comparison) */
    int   ref;                /* --ref: build the film from the target's measured shot structure */
    int   cast;               /* --cast: put the auto-rigged character in the set */
    int   captions;           /* --captions: burn the film's caption track (the C demo track) into the picture */

    /* Exposure trim before the tonemap. `post_process` has always honoured pp.exposure and nothing ever set it, so the
       floor clipped (6.8% of pixels above 240) with no dial available to stop it. 0.85 -> floor 197.5, 0.0% clipped. */
    float expo;
    int   night;              /* --night: the exterior lit as night rather than day */
    /* Key gain. The floor returns ~1.8x its albedo near the camera and the grade adds ~12% on top, which is why the near
       floor measured a mean of 233/255 in the 768x576 grade pass. Distance is NOT the lever (sweeping the key from 14 m
       to 30 m moved that floor from 205 to 197, because the preset normalises exposure at the subject). Gain is. */
    float key_gain;
    /* One-bounce fill from the floor, which a point key cannot provide: at 0.55 the ceiling measured 27/255 and read as a
       black lid. Swept at 384x288: 0.55 -> 27, 1.6 -> 32, 3.0 -> 39, 5.0 -> 49, 8.0 -> 66, 14.0 -> 99, while the floor
       moved only 177 -> 185 across the whole range. 26 with the 0.85 trim: ceiling 67.4 = 34% of floor, 0.0% clipped.
       Above ~30 the ceiling flattens into the walls and the room loses the contrast that makes it a room. */
    float bounce;
    float bounce_y;           /* below the floor: a bounce starts at the floor, and a large dim far source, not a lamp */
    /* GGX specular, off by default: 0 is the pre-existing lambert+rim shader, so every baseline hash still holds. */
    float spec;
    float rough;
    float grade;              /* --grade=<x>: 0 = no LUT, >0 = run every frame through a look built at startup */
    float boil;               /* --boil=<m>: per-frame hand-drawn camera jitter, in metres */
    /* --dof=<m>[:<band>]: focus the whole render at that distance. The record's own `dof` field is the per-shot route
       (a shot list knows what it is looking at); this is the route a gate or a quick look needs. 0 = off, which is every
       previous command line, so the default is a byte no-op.
       Two numbers, because a focus pull has two: WHERE the plane is and HOW FAST the frame falls off behind it. The band
       defaults to 0.6 x focus, which is roughly what a fast lens does (a 0.6 m band at 1 m, a 3.6 m band at 6 m) — but
       a gate that compares two focal planes has to hold the falloff FIXED while the plane moves, or the two pictures
       differ in two ways at once and the comparison proves nothing. Hence <band>. 8 px is the widest rung of the pass's
       ladder and 3 levels is all it has. */
    float dof_focus, dof_band;
} FilmOpts;

/* Reads argv[3..] for flags and argv[1..2] for paths. Leaves defaults in place for anything absent. */
void film_opts_parse(int argc, char **argv, FilmOpts *o);

#endif /* FILM_OPTS_H */
