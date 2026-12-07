/* sign_sheet — render an in-world sign tile and write it out, so the thing can be LOOKED at.

`text_face_to_buffer` exists because the reference films deliver their plots on surfaces: a pay table, a phone
screen, a school name. A caption drawn onto the finished frame cannot be put on a wall in perspective, so the
glyphs have to land in a texture tile first. This writes that tile as a PPM: a dark board, the reference films'
yellow #ecfa59 with a black outline, the same Anton face and the same 2 px round outline the frame path uses.

It links wu_text.c and the modules that header pulls, no renderer — the tile path never touches a Frame.

    gcc -O2 -std=c11 -Wall -Wextra -Isrc -o /tmp/sign_sheet tools/sign_sheet.c \
        src/wu_text.c src/wu_frame.c src/wu_scene.c src/wu_camera.c src/wu_shade.c src/wu_raster.c \
        src/wu_mesh.c src/wu_math.c src/wu_cartoon.c src/wu_ik.c src/wu_brdf.c -lm
    /tmp/sign_sheet /tmp/sign.ppm
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_text.h"

/* the test counters live in wu_tests.c, which this probe deliberately does not link */
int g_pass = 0, g_fail = 0;

#define W 480
#define H 200
#define SS_CH 3 /* RGB channels per pixel */
#define SS_PAY_PX 26.0f /* pay-table row text size (both rows) */

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "sign.ppm";
    uint8_t *tile = malloc((size_t)W * H * SS_CH);
    if (!tile) { fprintf(stderr, "alloc failed\n"); return 1; }

    /* board colour: near-black, the way the reference board's field reads through its own glow */
    for (int i = 0; i < W * H; ++i) {
        tile[i * SS_CH] = 14; tile[i * SS_CH + 1] = 12; tile[i * SS_CH + 2] = 16;
    }
    /* a 1 px frame so the tile reads as an object with an edge */
    for (int x = 0; x < W; ++x)
        for (int y = 0; y < 2; ++y) {
            int i = (y * W + x) * SS_CH, j = ((H - 1 - y) * W + x) * SS_CH;
            tile[i] = tile[j] = 90; tile[i + 1] = tile[j + 1] = 82; tile[i + 2] = tile[j + 2] = 96;
        }

    const uint8_t yellow[3] = { 236, 250, 89 };   /* #ecfa59, measured off @justblox12's captions */
    const uint8_t ink[3] = { 10, 8, 10 };

    /* The story devices, in the two shapes the films actually use: a headline and a pay table. */
    int a = text_face_to_buffer(tile, W, H, "GRADE PAYOUTS", 0.10f, 52.0f, yellow, ink, 3);
    int b = text_face_to_buffer(tile, W, H, "F $1,000", 0.56f, SS_PAY_PX, yellow, ink, 2);
    int c = text_face_to_buffer(tile, W, H, "A+ $0", 0.74f, SS_PAY_PX, yellow, ink, 2);

    FILE *f = fopen(out, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", out); free(tile); return 1; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(tile, 1, (size_t)W * H * SS_CH, f);
    fclose(f);
    free(tile);

    printf("%dx%d tile written to %s\n", W, H, out);
    printf("ink: headline %d, pay row %d, A+ row %d\n", a, b, c);
    return 0;
}
