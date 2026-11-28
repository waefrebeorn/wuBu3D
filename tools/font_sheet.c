/* font_sheet: render one caption so the typeface can be looked at, not just counted. */
#include <stdio.h>
#include "wu_frame.h"
#include "wu_text.h"

/* the test counters live in wu_tests.c, which this probe deliberately does not link */
int g_pass = 0, g_fail = 0;

int main(void)
{
    Frame f;
    if (!frame_alloc(&f, 540, 960, 0)) return 1;   /* frame_alloc returns 1 on success, 0 on failure */
    frame_clear(&f, 26, 30, 40);
    const uint8_t white[3] = {255, 255, 255}, black[3] = {0, 0, 0}, yellow[3] = {250, 205, 40};
    text_face_draw(&f, "the spare key", 0.30f, 64.0f, white, black, 5);
    text_face_draw(&f, "everybody needed", 0.42f, 44.0f, white, black, 4);
    text_face_draw(&f, "it was under the mat", 0.52f, 32.0f, yellow, black, 3);
    text_face_draw(&f, "ABCDEFGHIJKLM", 0.66f, 40.0f, white, black, 3);
    text_face_draw(&f, "nopqrstuvwxyz 0123456789", 0.76f, 30.0f, white, black, 3);
    FILE *o = fopen("/tmp/sk/face.ppm", "wb");
    if (!o) return 2;
    fprintf(o, "P6\n%d %d\n255\n", f.w, f.h);
    fwrite(f.rgb, 1, (size_t)f.w * f.h * 3, o);
    fclose(o);
    frame_release(&f);
    return 0;
}
