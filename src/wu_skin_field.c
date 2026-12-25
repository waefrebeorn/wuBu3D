/* wu_skin_field -- weight-field cleanup (smooth, top-k, paint, diffuse), split out of wu_skin.c by the
   size gate: these are the passes that operate on a whole weight field. */
#include "wu_skin.h"
#include <stdlib.h>
#include <string.h>
#define SKIN_EPS_WSUM 1e-8f

/* ---------------------------------------------------------------- weight field cleanup */

int skin_smooth(float *W, int n, int bones, const int *off, const int *adj, int iters, float lambda)
{
    /* Was forty lines of the same Laplacian loop as skin_weights_diffuse, differing only in that one honoured a pinned
       mask and wrote `lam * acc * inv` where the other wrote `acc *= inv; lam * acc` — the same value in a different
       multiplication order, which is why nobody ever noticed the pair. Merged only after a probe showed the unpinned
       path is bit-for-bit identical (memcmp over the whole weight array), so this is a de-duplication with a proof
       rather than a refactor with a hope. */
    return skin_weights_diffuse(W, n, bones, off, adj, NULL, iters, lambda);
}

int skin_topk(float *W, int n, int bones, int k)
{
    if (!W || n < 1 || bones < 1) return -1;
    if (k < 1) k = 1;
    if (k > bones) k = bones;
    for (int v = 0; v < n; ++v) {
        float *w = W + (size_t)v * bones;
        /* Keep the k largest IN PLACE: a weight's column is its bone, so the
           row must never be permuted. (The old selection sort sorted the row
           descending and silently reassigned every weight to a different
           bone unless the row was already sorted -- its only test was.)
           Selected entries are negated as the mark, then restored; ties go
           to the earlier bone. NaN/negative entries are not keepable. */
        for (int b = 0; b < bones; ++b) if (!(w[b] > 0.0f)) w[b] = 0.0f;
        for (int i = 0; i < k; ++i) {
            int best = -1;
            for (int b = 0; b < bones; ++b)
                if (w[b] > 0.0f && (best < 0 || w[b] > w[best])) best = b;
            if (best < 0) break;
            w[best] = -w[best];
        }
        float sum = 0.0f;
        for (int b = 0; b < bones; ++b) {
            w[b] = w[b] < 0.0f ? -w[b] : 0.0f;
            sum += w[b];
        }
        if (sum > SKIN_EPS_WSUM)
            for (int b = 0; b < bones; ++b) w[b] /= sum;
        else
            w[0] = 1.0f;
    }
    return 0;
}

/* The operator's weight-painting recipe (2026-12-16 research: bone heat with
   a distance fallback, normalise, 4 influences, drop < 0.01) as one call, for
   the bind-fallback models that would otherwise ride the root unskinned.
   Distance is the heat stand-in this module already documents; the passes
   after it are the existing topk/repair, composed, not duplicated. */
int skin_weights_paint(const V3 *a, const V3 *b, int bones, const float *pos, int n,
                       float power, float *W)
{
    if (skin_weights_by_distance(a, b, bones, pos, n, power, W) != 0) return -1;
    skin_topk(W, n, bones, 4);
    skin_repair_weights(W, n, bones);   /* drops < 0.01, renormalises */
    return 0;
}

int skin_weights_diffuse(float *W, int n, int bones, const int *off, const int *adj,
                         const unsigned char *pinned, int iters, float lambda)
{
    if (!W || !off || !adj || n < 1 || bones < 1) return -1;
    float lam = clampf(lambda, 0.0f, 1.0f);
    float *tmp = (float *)malloc((size_t)n * bones * sizeof(float));
    if (!tmp) return -2;
    for (int it = 0; it < iters; ++it) {
        memcpy(tmp, W, (size_t)n * bones * sizeof(float));
        for (int v = 0; v < n; ++v) {
            if (pinned && pinned[v]) continue;              /* a seed never moves */
            int s = off[v], e = off[v + 1];
            if (e <= s) continue;
            float inv = 1.0f / (float)(e - s);
            for (int b = 0; b < bones; ++b) {
                float acc = 0.0f;
                for (int i = s; i < e; ++i) acc += tmp[(size_t)adj[i] * bones + b];
                W[(size_t)v * bones + b] =
                        (1.0f - lam) * tmp[(size_t)v * bones + b] + lam * acc * inv;
            }
            float sum = 0.0f;
            for (int b = 0; b < bones; ++b) sum += W[(size_t)v * bones + b];
            if (sum > SKIN_EPS_WSUM)
                for (int b = 0; b < bones; ++b) W[(size_t)v * bones + b] /= sum;
            else
                W[(size_t)v * bones] = 1.0f;
        }
    }
    free(tmp);
    return 0;
}
