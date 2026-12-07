/* glow_sheet — the board from the fourth film, lit by itself, through the real post chain.

This is the end-to-end proof for emission: a text tile (step 0061) mapped onto a quad (step 0062), given an emissive
value far above the white point (this step), then put through `post_process` with ACES and bloom. The digits should
survive the tonemap shoulder as a hot core with a halo while the board's field stays dark, which is exactly the
look the reference film's counter has and which no albedo can produce — albedo times zero light is black.

    gcc -O2 -std=c11 -Wall -Wextra -Isrc -o /tmp/glow_sheet tools/glow_sheet.c \
        src/wu_glow.c src/wu_post.c src/wu_tex.c src/wu_text.c src/wu_frame.c src/wu_camera.c src/wu_scene.c \
        src/wu_shade.c src/wu_raster.c src/wu_mesh.c src/wu_cartoon.c src/wu_ik.c src/wu_brdf.c -lm
    /tmp/glow_sheet /tmp/glow.ppm
*/
#include <stdio.h>
#include <stdlib.h>

#include "wu_text.h"
#include "wu_tex.h"
#include "wu_glow.h"
#include "wu_post.h"

int g_pass = 0, g_fail = 0;

#define W 480
#define H 360
/* Board tile dims + channel stride, named once (values unchanged). */
#define GLOW_TILE_W  512   /* counter tile width */
#define GLOW_TILE_H  256   /* counter tile height */
#define GLOW_CH      3     /* RGB channel stride */

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "glow.ppm";

    /* ---- the board: dark field, red digits, the word underneath ---- */
    static uint8_t tile[GLOW_TILE_W * GLOW_TILE_H * GLOW_CH];
    for (int i = 0; i < GLOW_TILE_W * GLOW_TILE_H; ++i) {
        tile[i * GLOW_CH] = 9; tile[i * GLOW_CH + 1] = 3; tile[i * GLOW_CH + 2] = 4;        /* near-black maroon field: it must not glow */
    }
    const uint8_t hot[3] = { 255, 96, 84 }, dim[3] = { 120, 26, 22 };
    text_face_to_buffer(tile, GLOW_TILE_W, GLOW_TILE_H, "-10,000", 0.10f, 120.0f, hot, dim, 3);
    text_face_to_buffer(tile, GLOW_TILE_W, GLOW_TILE_H, "AURA", 0.72f, 40.0f, dim, hot, 2);
    Tex tex = { tile, GLOW_TILE_W, GLOW_TILE_H };

    Frame f;
    if (!frame_alloc(&f, W, H, 1)) { printf("frame_alloc failed\n"); return 1; }
    frame_clear(&f, 40, 44, 52);
    Cam cam = cam_make(v3(0.0f, 0.5f, 5.0f), v3(0.0f, 0.5f, -2.0f), 60.0f, W, H);
    float one[3] = { 1.0f, 1.0f, 1.0f };

    static const uint8_t floor_px[3] = { 58, 52, 60 };
    static const uint8_t wall_px[3] = { 70, 64, 84 };
    Tex floor_tex = { floor_px, 1, 1 }, wall_tex = { wall_px, 1, 1 };
    V3 floor[4] = { v3(-6, 0, 4), v3(6, 0, 4), v3(6, 0, -8), v3(-6, 0, -8) };
    tex_quad(&f, &cam, &floor_tex, floor, v3(0, 1, 0), one, 1);
    V3 wall[4] = { v3(-3.4f, 2.6f, -2.0f), v3(2.6f, 2.6f, -4.6f),
                   v3(2.6f, -0.1f, -4.6f), v3(-3.4f, -0.1f, -2.0f) };
    tex_quad(&f, &cam, &wall_tex, wall, v3(0, 0, 1), one, 1);

    /* the board, tilted like the reference: geometry first (so zb is written), emission second */
    V3 board[4] = { v3(-1.9f, 1.62f, -2.30f), v3(0.9f, 1.44f, -3.75f),
                    v3(0.9f, 0.60f, -3.75f), v3(-1.9f, 0.52f, -2.30f) };
    V3 bn = v3(0.55f, 0.08f, 0.83f);
    tex_quad(&f, &cam, &tex, board, bn, one, 1);
    /* TEXEL-WISE emission, not a uniform glow: the first version of this demo used glow_quad with one value for the
       whole board and produced a white slab with a halo — every number in the suite still passed, because a uniform
       board IS uniform. The digits are what glows; the field between them must stay dark. */
    float glow_gain[3] = { 4.5f, 1.4f, 1.2f };
    int emit = tex_quad_emit(&f, &cam, &tex, board, bn, glow_gain, 1);

    /* ---- the post chain: linear ambient, emission added, ACES, bloom ---- */
    int n = W * H;
    float *lin = malloc((size_t)n * GLOW_CH * sizeof(float));
    if (!lin) { printf("alloc failed\n"); frame_release(&f); return 1; }
    for (int i = 0; i < n * GLOW_CH; ++i) lin[i] = (float)f.alb[i] * (1.0f / 255.0f) * 0.30f;   /* dim ambient */
    int added = glow_add(&f, lin, n * GLOW_CH);

    PostParams p;
    post_defaults(&p);
    p.tonemap = 1;
    p.bloom_threshold = 0.35f;
    p.bloom_strength = 0.75f;
    p.bloom_radius = 12;
    p.vignette = 0.35f;
    post_process(lin, W, H, p);
    post_encode(lin, f.rgb, n);

    FILE *fp = fopen(out, "wb");
    if (!fp) { printf("cannot write %s\n", out); free(lin); frame_release(&f); return 1; }
    fprintf(fp, "P6\n%d %d\n255\n", W, H);
    fwrite(f.rgb, 1, (size_t)W * H * GLOW_CH, fp);
    fclose(fp);
    printf("%dx%d written to %s | emitting %d px, composite touched %d px\n", W, H, out, emit, added);
    free(lin);
    frame_release(&f);
    return 0;
}
