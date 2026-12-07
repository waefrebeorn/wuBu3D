/* www_audio_probe -- the cross-import, verified by printed peaks.
 * WWW's positional mixer: one-shot events placed by AZIMUTH, mixed to stereo, with a room on top. */
#include <stdio.h>
#include <math.h>
#include "www/wb_audio.h"

#define R 48000
static wb_audio a;
static float L[R], Rr[R];

static void run(const char *label, float az)
{
    for (int i = 0; i < R; ++i) { L[i] = 0.0f; Rr[i] = 0.0f; }
    wb_audio_emit_at(&a, WB_SND_FOOTSTEP, az, 0.0f, 3.0f);   /* 3 m away */
    wb_audio_mix(&a, L, Rr, R);
    float pl = 0.0f, pr = 0.0f;
    for (int i = 0; i < R; ++i) { float x = fabsf(L[i]); if (x > pl) pl = x; float y = fabsf(Rr[i]); if (y > pr) pr = y; }
    printf("  %-18s azimuth %+6.1f deg -> L %.4f  R %.4f\n", label, (double)az, (double)pl, (double)pr);
}

int main(void)
{
    wb_audio_init(&a, R);
    printf("www positional audio at %d Hz\n", R);
    float sweep[] = { 0.0f, 45.0f, 90.0f, 135.0f, 180.0f, -135.0f, -90.0f, -45.0f };
    for (unsigned i = 0; i < sizeof sweep / sizeof sweep[0]; ++i) run("sweep", sweep[i]);
    printf("emitted %llu  dropped %llu  active %d\n",
           (unsigned long long)wb_audio_emitted(&a), (unsigned long long)wb_audio_dropped(&a), wb_audio_active(&a));
    /* the voice cap is a real behaviour, not a hope: fire more than WB_AUDIO_MAX_VOICES at once */
    int flood = WB_AUDIO_MAX_VOICES + 4;
    for (int i = 0; i < flood; ++i) wb_audio_emit(&a, WB_SND_FOOTSTEP);
    printf("after flooding %d voices: active %d, dropped %llu\n", flood, wb_audio_active(&a),
           (unsigned long long)wb_audio_dropped(&a));
    wb_audio_free(&a);
    return 0;
}
