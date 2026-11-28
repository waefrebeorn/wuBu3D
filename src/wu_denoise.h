/* wu_denoise — à-trous edge-aware denoiser for rendered frames.

Ingested from legacy/wubudenoise.c, which was a stdin/stdout CLI carrying its own `Frame` type — the exact
kind of second copy this migration exists to remove. Here it filters the engine's `Frame` directly.

Why à-trous: a full OIDN pass costs seconds a frame on this CPU; a 5-tap à-trous wavelet over YCbCr costs
tens of milliseconds and removes render noise without smearing edges, provided the edge-stop is tuned. Each
iteration doubles the radius (1, 2, 4, …), so three scales reach a 4-pixel neighbourhood with 5 taps each
instead of a 9x9 kernel.

The edge-stop is a bilateral weight on LUMA even when filtering CHROMA: a colour-only difference at a sharp
luminance edge is a real edge, and stopping on chroma alone lets noise through wherever the edge is grey.
*/
#ifndef WU_WU_DENOISE_H
#define WU_WU_DENOISE_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "wu_math.h"
#include "wu_frame.h"

typedef struct {
    float sigma;        /* edge-stop strength on luma; 4..20 sensible */
    int   scales;       /* à-trous iterations, radius doubles each time */
    float chroma_sigma; /* multiplier on sigma for chroma planes */
    float keep;         /* blend back toward the source, 0..1 */
} DenoiseParams;

void denoise_defaults(DenoiseParams *p);
int  denoise_frame(Frame *f, DenoiseParams p);

#endif /* WU_WU_DENOISE_H */
