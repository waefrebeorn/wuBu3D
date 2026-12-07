/* card_sheet — a sign, on a wall, in perspective. The end-to-end proof for text-on-a-surface.

`text_face_to_buffer` makes the tile; `tex_quad` puts it on a receding quad. This renders both and writes the
G-buffer albedo as a PPM, which is the honest thing to look at: it is the texture as mapped, before lighting, so
any error in the mapping is visible rather than excused as "the light is dim there".

    gcc -O2 -std=c11 -Wall -Wextra -Isrc -o /tmp/card_sheet tools/card_sheet.c \
        src/wu_tex.c src/wu_text.c src/wu_frame.c src/wu_camera.c src/wu_scene.c src/wu_shade.c \
        src/wu_raster.c src/wu_mesh.c src/wu_cartoon.c src/wu_ik.c src/wu_brdf.c -lm
    /tmp/card_sheet /tmp/card.ppm
*/
#include <stdio.h>
#include <stdlib.h>

#include "wu_text.h"
#include "wu_tex.h"

int g_pass = 0, g_fail = 0;

#define W 480
#define H 360
/* Pay-table tile dims + channel stride, named once (values unchanged). */
#define CARD_TILE_W  480   /* pay-table tile width */
#define CARD_TILE_H  200   /* pay-table tile height */
#define CARD_CH      3     /* RGB channel stride */

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "card.ppm";

    /* ---- the tile: a pay table, the way the reference films deliver a premise ---- */
    static uint8_t tile[CARD_TILE_W * CARD_TILE_H * CARD_CH];
    for (int i = 0; i < CARD_TILE_W * CARD_TILE_H; ++i) {
        tile[i * CARD_CH] = 26; tile[i * CARD_CH + 1] = 22; tile[i * CARD_CH + 2] = 30;
    }
    const uint8_t yellow[3] = { 236, 250, 89 }, black[3] = { 8, 6, 9 }, white[3] = { 232, 228, 214 };
    text_face_to_buffer(tile, CARD_TILE_W, CARD_TILE_H, "GRADE PAYOUTS", 0.06f, 46.0f, yellow, black, 3);
    text_face_to_buffer(tile, CARD_TILE_W, CARD_TILE_H, "F $1,000", 0.46f, 24.0f, white, black, 2);
    text_face_to_buffer(tile, CARD_TILE_W, CARD_TILE_H, "C $100", 0.62f, 24.0f, white, black, 2);
    text_face_to_buffer(tile, CARD_TILE_W, CARD_TILE_H, "A+ $0", 0.78f, 24.0f, white, black, 2);
    Tex tex = { tile, CARD_TILE_W, CARD_TILE_H };

    /* ---- the frame ---- */
    Frame f;
    if (!frame_alloc(&f, W, H, 1)) { printf("frame_alloc failed\n"); return 1; }
    frame_clear(&f, 40, 44, 52);
    Cam cam = cam_make(v3(0.0f, 0.55f, 5.0f), v3(0.0f, 0.55f, -2.0f), 60.0f, W, H);
    float one[3] = { 1.0f, 1.0f, 1.0f };

    /* Floor and wall get their own 1x1 tiles. The first version of this demo textured every surface with the
       pay-table tile, which looked exactly like a mapping bug — giant letters smeared across the floor — when it
       was only the demo reusing one texture. A test image that has to be explained is a bad test image. */
    static const uint8_t floor_px[3] = { 74, 66, 58 };
    static const uint8_t wall_px[3] = { 92, 84, 108 };
    Tex floor_tex = { floor_px, 1, 1 }, wall_tex = { wall_px, 1, 1 };
    V3 floor[4] = { v3(-6, 0, 4), v3(6, 0, 4), v3(6, 0, -8), v3(-6, 0, -8) };
    tex_quad(&f, &cam, &floor_tex, floor, v3(0, 1, 0), one, 1);

    /* the wall the sign hangs on, receding to the right so the perspective is unmistakable */
    V3 wall[4] = { v3(-3.4f, 2.6f, -2.0f), v3(2.6f, 2.6f, -4.6f),
                   v3(2.6f, -0.1f, -4.6f), v3(-3.4f, -0.1f, -2.0f) };
    tex_quad(&f, &cam, &wall_tex, wall, v3(0, 0, 1), one, 1);

    /* hang the sign: a quad a little in front of the wall, tilted the same way, with the pay-table tile on it */
    V3 sign[4] = { v3(-1.9f, 1.55f, -2.35f), v3(0.5f, 1.42f, -3.62f),
                   v3(0.5f, 0.62f, -3.62f), v3(-1.9f, 0.55f, -2.35f) };
    int painted = tex_quad(&f, &cam, &tex, sign, v3(0.6f, 0.1f, 0.8f), one, 1);

    FILE *fp = fopen(out, "wb");
    if (!fp) { printf("cannot write %s\n", out); frame_release(&f); return 1; }
    fprintf(fp, "P6\n%d %d\n255\n", W, H);
    /* albedo, not rgb: rgb is the shaded image and this pass writes the G-buffer */
    fwrite(f.alb, 1, (size_t)W * H * CARD_CH, fp);
    fclose(fp);
    printf("%dx%d written to %s, sign quad %d px\n", W, H, out, painted);
    frame_release(&f);
    return 0;
}
