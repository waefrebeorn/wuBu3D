/* wu_y4m — get the frames out of the engine as something a muxer will read.

The engine could render an image and could not produce a film. The last piece of that is an encode path, and the
honest one for a C11 engine with no dependencies is YUV4MPEG2: a text header, then per frame a five-byte marker and
planar Y, U, V. `ffmpeg -i out.y4m out.mp4` reads it natively, so H.264 is somebody else's job — which is correct,
because a bit-exact H.264 encoder is a year of work and this is a frame pipe.

Two decisions:

  * **BT.601 limited range, 4:4:4.** Limited range (Y in 16..235) because that is what every muxer and player expects
    for video; feeding full-range data to a limited-range decoder is how clips end up with crushed blacks. 4:4:4
    because chroma subsampling is a size optimisation and this format's job is to be correct — 4:2:0 is a one-line
    change in the writer and a documented option, not the default.
  * **The matrices are in the module and tested round-trip.** RGB -> YUV -> RGB must come back within a couple of
    levels; if it does not, the encode is silently colour-shifting every frame and no viewer would call it a bug.

A writer holds the file open and appends frames; a caller decides how many. No allocation per frame.
*/
#ifndef WU_WU_Y4M_H
#define WU_WU_Y4M_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "wu_frame.h"

typedef struct {
    FILE *f;
    int w, h;
    int fps_num, fps_den;
    long frames;
} Y4mWriter;

/* Opens `path` and writes the stream header. fps is written as an exact rational (24/1, 60/1, 24000/1001).
   Returns 1 on success, 0 on failure. */
int y4m_open(Y4mWriter *w, const char *path, int width, int height, int fps_num, int fps_den);

/* Appends one frame from the frame's 8-bit rgb. Returns 1 on success. */
int y4m_frame(Y4mWriter *w, const Frame *f);

/* Appends one frame from a raw RGB triple buffer (w*h*3) — the path a caller uses when frames are not in a Frame. */
int y4m_frame_rgb(Y4mWriter *w, const uint8_t *rgb, int n);

/* Closes and flushes. Returns the number of frames written, or -1 if the writer was never opened. */
long y4m_close(Y4mWriter *w);

/* The colour maths, exposed so it can be asserted instead of trusted. BT.601 limited range, 8-bit. */
void y4m_rgb_to_yuv(const uint8_t rgb[3], uint8_t yuv[3]);
void y4m_yuv_to_rgb(const uint8_t yuv[3], uint8_t rgb[3]);

#endif /* WU_WU_Y4M_H */
