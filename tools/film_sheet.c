/* film_sheet — render a short animation and write a stream, so ffmpeg can be the judge.

Every other probe in this tree ends at a PPM: one frame, looked at once. This one writes 48 frames through
`wu_y4m` and stops there, because the next step is not mine to assert — `ffmpeg -i film.y4m film.mp4` either
accepts the stream or it does not, and that is a verification I cannot fake.

Content: the fourth film's counter, ticking down, on a glowing board, with the camera slowly orbiting so the
perspective changes. That exercises the whole chain built over the last steps — text tile, texture in perspective,
texel-wise emission, ACES, bloom, and the frame pipe.

    gcc -O2 -std=c11 -Wall -Wextra -Isrc -o /tmp/film_sheet tools/film_sheet.c <engine sources> -lm
    /tmp/film_sheet /tmp/film.y4m
    ffmpeg -y -i /tmp/film.y4m -c:v libx264 -pix_fmt yuv420p /tmp/film.mp4
*/
#include <stdio.h>
#include <stdlib.h>

#include "wu_text.h"
#include "wu_tex.h"
#include "wu_glow.h"
#include "wu_post.h"
#include "wu_y4m.h"
#include "wu_audio.h"

int g_pass = 0, g_fail = 0;

#define W 320
#define H 240
#define FRAMES 48
/* Counter-tile and audio lengths, named once (values unchanged). */
#define SHEET_TILE_W    512    /* counter tile width */
#define SHEET_TILE_H    256    /* counter tile height */
#define SHEET_CH        3      /* RGB channel stride */
#define SHEET_PI      3.14159265f /* synth tone phase (hum + tick) */
#define SHEET_NSAMPLES  96000  /* 2.0 s at 48 kHz: 48 frames at 24 fps */
#define SHEET_NTICK     2400   /* tick sound length (50 ms) */

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "film.y4m";

    Frame f;
    if (!frame_alloc(&f, W, H, 1)) { printf("frame_alloc failed\n"); return 1; }
    Y4mWriter yw;
    if (!y4m_open(&yw, out, W, H, 24, 1)) { printf("cannot open %s\n", out); frame_release(&f); return 1; }

    static uint8_t tile[SHEET_TILE_W * SHEET_TILE_H * SHEET_CH];
    static const uint8_t floor_px[3] = { 58, 52, 60 }, wall_px[3] = { 70, 64, 84 };
    Tex floor_tex = { floor_px, 1, 1 }, wall_tex = { wall_px, 1, 1 };
    float one[3] = { 1.0f, 1.0f, 1.0f };
    float glow_gain[3] = { 4.5f, 1.4f, 1.2f };
    float *lin = malloc((size_t)W * H * SHEET_CH * sizeof(float));
    if (!lin) { printf("alloc failed\n"); y4m_close(&yw); frame_release(&f); return 1; }

    for (int i = 0; i < FRAMES; ++i) {
        /* the counter: -10,000 then worse every two frames, which is the film's whole joke */
        int value = 10000 + (i / 2) * 5000;
        char digits[32];
        snprintf(digits, sizeof(digits), "-%d", value);
        for (int p = 0; p < SHEET_TILE_W * SHEET_TILE_H; ++p) { tile[p * SHEET_CH] = 9; tile[p * SHEET_CH + 1] = 3; tile[p * SHEET_CH + 2] = 4; }
        const uint8_t hot[3] = { 255, 96, 84 }, dim[3] = { 120, 26, 22 };
        text_face_to_buffer(tile, SHEET_TILE_W, SHEET_TILE_H, digits, 0.10f, 120.0f, hot, dim, 3);
        text_face_to_buffer(tile, SHEET_TILE_W, SHEET_TILE_H, "AURA", 0.72f, 40.0f, dim, hot, 2);
        Tex tex = { tile, SHEET_TILE_W, SHEET_TILE_H };

        frame_clear(&f, 40, 44, 52);
        glow_clear(&f);
        /* a slow orbit: the camera swings a few degrees over the two seconds, so perspective is visible */
        float a = 0.16f * ((float)i / (float)(FRAMES - 1)) - 0.08f;
        Cam cam = cam_make(v3(3.4f * sinf(a), 0.55f, 5.0f * cosf(a)), v3(0.0f, 0.5f, -2.0f), 60.0f, W, H);

        V3 floor[4] = { v3(-6, 0, 4), v3(6, 0, 4), v3(6, 0, -8), v3(-6, 0, -8) };
        tex_quad(&f, &cam, &floor_tex, floor, v3(0, 1, 0), one, 1);
        V3 wall[4] = { v3(-3.4f, 2.6f, -2.0f), v3(2.6f, 2.6f, -4.6f),
                       v3(2.6f, -0.1f, -4.6f), v3(-3.4f, -0.1f, -2.0f) };
        tex_quad(&f, &cam, &wall_tex, wall, v3(0, 0, 1), one, 1);
        V3 board[4] = { v3(-1.9f, 1.62f, -2.30f), v3(0.9f, 1.44f, -3.75f),
                        v3(0.9f, 0.60f, -3.75f), v3(-1.9f, 0.52f, -2.30f) };
        V3 bn = v3(0.55f, 0.08f, 0.83f);
        tex_quad(&f, &cam, &tex, board, bn, one, 1);
        tex_quad_emit(&f, &cam, &tex, board, bn, glow_gain, 1);

        for (int p = 0; p < W * H * SHEET_CH; ++p) lin[p] = (float)f.alb[p] * (1.0f / 255.0f) * 0.30f;
        glow_add(&f, lin, W * H * SHEET_CH);
        PostParams pp;
        post_defaults(&pp);
        pp.tonemap = 1;
        pp.bloom_threshold = 0.35f;
        pp.bloom_strength = 0.75f;
        pp.bloom_radius = 12;
        pp.grain = 0.02f;
        pp.seed = i;
        post_process(lin, W, H, pp);
        post_encode(lin, f.rgb, W * H);

        if (!y4m_frame(&yw, &f)) { printf("frame %d failed\n", i); break; }
    }
    long n = y4m_close(&yw);
    free(lin);
    frame_release(&f);

    /* ---- sound: a low hum under a tick each time the counter steps ---- */
    const int rate = 48000, total = SHEET_NSAMPLES;                 /* exactly 2.0 s, matching 48 frames at 24 fps */
    static int16_t hum[SHEET_NSAMPLES], tick[SHEET_NTICK];
    for (int i = 0; i < total; ++i) {
        float t = (float)i / (float)rate;
        hum[i] = audio_to_i16(0.10f * sinf(2.0f * SHEET_PI * 110.0f * t));
    }
    for (int i = 0; i < SHEET_NTICK; ++i) {
        float t = (float)i / (float)rate;
        tick[i] = audio_to_i16(0.45f * expf(-(float)i / 420.0f) * sinf(2.0f * SHEET_PI * 1800.0f * t));
    }
    Wav humw = { hum, total, 1, rate }, tickw = { tick, SHEET_NTICK, 1, rate };
    WuMix *mx = mix_new(rate);
    int okm = 0;
    if (mx) {
        mix_add(mx, &humw, 0.0f, 1.0f);
        for (int k = 0; k < 8; ++k) mix_add(mx, &tickw, 0.25f * (float)k, 0.9f);   /* a tick every quarter second */
        static float sout[SHEET_NSAMPLES * 2];
        static int16_t s16[SHEET_NSAMPLES * 2];
        okm = mix_render(mx, sout, total);
        if (okm) mix_encode_i16(sout, s16, total);
        if (okm) okm = wav_save("/tmp/film.wav", s16, total, 2, rate);
        mix_free(mx);
    }
    printf("%s: %ld frames at %dx%d, 24 fps (%.2f s) | audio %s\n",
           out, n, W, H, (double)n / 24.0, okm ? "/tmp/film.wav 2.000 s stereo" : "FAILED");
    return (n == FRAMES && okm) ? 0 : 1;
}
