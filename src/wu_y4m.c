/* wu_y4m — see wu_y4m.h for why the engine writes YUV4MPEG2 instead of H.264. */
#include "wu_y4m.h"

/* BT.601 limited-range constants (values unchanged). */
#define Y4M_BLACK      16.0f  /* limited-range black point (Y 16..235) */
#define Y4M_CHROMA_MID 128.0f /* chroma centre (16..240) */
#define Y4M_CHMAX      255.0f
#include <stdlib.h>   /* malloc/free for the planar scratch buffer */

static uint8_t clamp8(float v)
{
    return (uint8_t)(v < 0.0f ? 0.0f : (v > Y4M_CHMAX ? Y4M_CHMAX : v + 0.5f));
}

/* BT.601, limited range: Y 16..235, chroma 16..240 centred on 128. These coefficients are the whole colour
   contract between this writer and every player, so they are here, named, and tested round-trip. */
void y4m_rgb_to_yuv(const uint8_t rgb[3], uint8_t yuv[3])
{
    float r = (float)rgb[0], g = (float)rgb[1], b = (float)rgb[2];
    yuv[0] = clamp8(Y4M_BLACK + 0.257f * r + 0.504f * g + 0.098f * b);
    yuv[1] = clamp8(Y4M_CHROMA_MID - 0.148f * r - 0.291f * g + 0.439f * b);
    yuv[2] = clamp8(Y4M_CHROMA_MID + 0.439f * r - 0.368f * g - 0.071f * b);
}

void y4m_yuv_to_rgb(const uint8_t yuv[3], uint8_t rgb[3])
{
    float y = 1.164f * ((float)yuv[0] - Y4M_BLACK);
    float u = (float)yuv[1] - Y4M_CHROMA_MID;
    float v = (float)yuv[2] - Y4M_CHROMA_MID;
    rgb[0] = clamp8(y + 1.596f * v);
    rgb[1] = clamp8(y - 0.391f * u - 0.813f * v);
    rgb[2] = clamp8(y + 2.018f * u);
}

int y4m_open(Y4mWriter *w, const char *path, int width, int height, int fps_num, int fps_den)
{
    if (!w || !path || width < 1 || height < 1 || fps_num < 1 || fps_den < 1) return 0;
    w->f = fopen(path, "wb");
    if (!w->f) return 0;
    w->w = width;
    w->h = height;
    w->fps_num = fps_num;
    w->fps_den = fps_den;
    w->frames = 0;
    /* The header is a single line, space-separated, and every tag matters: W/H are the frame size, F is the exact
       frame rate as a rational, I is the interlace mode (p = progressive), A is the pixel aspect ("1:1" square),
       C is the chroma format. C444 is the default here; C420 would halve the chroma planes. */
    if (fprintf(w->f, "YUV4MPEG2 W%d H%d F%d:%d Ip A1:1 C444\n",
                width, height, fps_num, fps_den) < 0) {
        fclose(w->f);
        w->f = NULL;
        return 0;
    }
    return 1;
}

int y4m_frame_rgb(Y4mWriter *w, const uint8_t *rgb, int n)
{
    if (!w || !w->f || !rgb || n < w->w * w->h) return 0;
    if (fputs("FRAME\n", w->f) < 0) return 0;
    /* planar: all Y, then all U, then all V. Each plane is w*h bytes (4:4:4), which is what makes the writer this
       short and the file this big. */
    int np = w->w * w->h;
    uint8_t *plane = (uint8_t *)malloc((size_t)np * 3);
    if (!plane) return 0;
    for (int i = 0; i < np; ++i) {
        uint8_t yuv[3];
        y4m_rgb_to_yuv(rgb + (size_t)i * 3, yuv);
        plane[i] = yuv[0];
        plane[np + i] = yuv[1];
        plane[np * 2 + i] = yuv[2];
    }
    size_t written = fwrite(plane, 1, (size_t)np * 3, w->f);
    free(plane);
    if (written != (size_t)np * 3) return 0;
    w->frames++;
    return 1;
}

int y4m_frame(Y4mWriter *w, const Frame *f)
{
    if (!w || !f || !f->rgb) return 0;
    if (f->w != w->w || f->h != w->h) return 0;      /* a stream has one size; resizing means a new stream */
    return y4m_frame_rgb(w, f->rgb, f->w * f->h);
}

long y4m_close(Y4mWriter *w)
{
    if (!w || !w->f) return -1;
    if (fclose(w->f) != 0) { w->f = NULL; return -1; }
    w->f = NULL;
    return w->frames;
}
