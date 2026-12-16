/* cast_audio.c -- a C11 procedural score for the anthology, no libraries beyond libc/libm.
   80 s, 48 kHz, stereo 16-bit WAV. Chord loop Am-F-C-G, a soft pad, a walking bass, a simple
   pentatonic lead, and a small kit. Deterministic: same input, same samples, no rand().

   Usage: cast_audio [out.wav] [seconds]
*/
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

#define SR 48000
#define TAU 6.283185307179586f

static float sq_phase(float phase) { return sinf(phase) >= 0.0f ? 1.0f : -1.0f; }
static float tri_phase(float phase)
{
    float x = phase / TAU - floorf(phase / TAU + 0.5f);
    return 2.0f * fabsf(2.0f * x) - 1.0f;
}

typedef struct { double start, dur; float freq, amp, pan; int type; } Note;

static void add_note(float *L, float *R, int n, const Note *nt)
{
    int start = (int)(nt->start * SR);
    int len = (int)(nt->dur * SR);
    if (start >= n) return;
    if (start < 0) { len += start; start = 0; }
    if (start + len > n) len = n - start;
    if (len <= 0) return;
    float inc = TAU / (double)nt->freq * (float)SR;
    float ph = 0.0f;
    float atk = nt->dur < 0.4f ? nt->dur * 0.25f : 0.12f;
    float rel = nt->dur < 0.4f ? nt->dur * 0.4f : 0.25f;
    for (int i = 0; i < len; ++i) {
        int k = start + i;
        float t = (float)i / (float)SR;
        float env = 1.0f;
        if (t < atk) env = t / atk;
        else if (t > nt->dur - rel) env = (nt->dur - t) / rel;
        if (env < 0.0f) env = 0.0f;
        float v = (nt->type == 0 ? sinf(ph) : nt->type == 1 ? sq_phase(ph) : tri_phase(ph)) * env * nt->amp;
        L[k] += v * (0.5f + 0.5f * nt->pan);
        R[k] += v * (0.5f + 0.5f * -nt->pan);
        ph += inc;
        if (ph > TAU) ph -= TAU;
    }
}

static void add_kick(float *L, float *R, int n, double t0, float amp)
{
    int start = (int)(t0 * SR);
    int len = (int)(0.35 * SR);
    if (start >= n) return;
    if (start + len > n) len = n - start;
    for (int i = 0; i < len; ++i) {
        int k = start + i;
        float t = (float)i / SR;
        float f = 110.0f * expf(-t * 18.0f) + 42.0f;
        float env = expf(-t * 9.0f);
        float v = sinf(TAU * f * t) * env * amp;
        L[k] += v; R[k] += v * 0.92f;
    }
}

static void add_hat(float *L, float *R, int n, double t0, float amp)
{
    int start = (int)(t0 * SR);
    int len = (int)(0.08 * SR);
    if (start >= n) return;
    if (start + len > n) len = n - start;
    unsigned long long s = 0x12345678u;
    for (int i = 0; i < len; ++i) {
        int k = start + i;
        s = s * 1664525u + 1013904223u;
        float noise = (float)((s >> 8) & 0xFFFF) / 32768.0f - 1.0f;
        float env = 1.0f - (float)i / (float)len;
        L[k] += noise * env * amp * 0.5f;
        R[k] += noise * env * amp * 0.5f;
    }
}

static void add_snare(float *L, float *R, int n, double t0, float amp)
{
    int start = (int)(t0 * SR);
    int len = (int)(0.22 * SR);
    if (start >= n) return;
    if (start + len > n) len = n - start;
    unsigned long long s = 0x9e3779b9u;
    for (int i = 0; i < len; ++i) {
        int k = start + i;
        s = s * 1664525u + 1013904223u;
        float noise = (float)((s >> 8) & 0xFFFF) / 32768.0f - 1.0f;
        float env = expf(-(float)i / SR * 18.0f);
        L[k] += noise * env * amp * 0.55f;
        R[k] += noise * env * amp * 0.55f;
    }
}

static int midi_to_freq(int m) { return (int)(440.0f * powf(2.0f, (m - 69) / 12.0f)); }

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/tmp/anth_bed.wav";
    double seconds = argc > 2 ? atof(argv[2]) : 80.0;
    int n = (int)(seconds * SR);
    float *L = calloc((size_t)n, sizeof(float));
    float *R = calloc((size_t)n, sizeof(float));
    if (!L || !R) return 1;

    /* chord loop: Am, F, C, G, two bars each (8 s per cycle) */
    static const int chords[4][3] = { {57, 60, 64}, {53, 57, 60}, {60, 64, 67}, {55, 59, 62} };
    const double bar = 2.0;
    for (int cyc = 0; cyc * 16.0 < seconds; ++cyc) {
        for (int c = 0; c < 4; ++c) {
            double t0 = cyc * 16.0 + c * 4.0; /* two bars per chord: 4 s */
            for (int v = 0; v < 3; ++v) {
                Note nt = { t0 + 0.02, 3.8, (float)midi_to_freq(chords[c][v]), 0.045f, (v == 1 ? 0.25f : (v == 2 ? -0.25f : 0.0f)), 2 };
                add_note(L, R, n, &nt);
            }
            /* bass: root on each beat, a walking fourth on the last beat */
            int roots[4] = { chords[c][0] - 12, chords[c][0] - 12, chords[c][0] - 12, chords[c][0] - 7 };
            for (int b = 0; b < 4; ++b) {
                Note nt = { t0 + b * 1.0, 0.85, (float)midi_to_freq(roots[b]), 0.16f, 0.0f, 1 };
                add_note(L, R, n, &nt);
            }
        }
    }

    /* pentatonic lead: A C D E G, a simple call-and-response phrase per 4-bar cycle */
    static const int scale[7] = { 57, 60, 62, 64, 67, 69, 72 };
    static const int melody[32] = { 0, 2, 4, 2, 1, 3, 5, 4, 0, 2, 4, 6, 5, 3, 2, 1,
                                    0, 2, 4, 2, 1, 3, 5, 6, 5, 4, 2, 0, -1, -1, -1, -1 };
    for (int cyc = 0; cyc * 16.0 < seconds; ++cyc) {
        for (int i = 0; i < 32; ++i) {
            int idx = melody[i];
            if (idx < 0) continue;
            double t0 = cyc * 16.0 + i * 0.5;
            float amp = (i % 8 == 0) ? 0.10f : 0.065f;
            Note nt = { t0, 0.42, (float)midi_to_freq(scale[idx] + 12), amp, (i % 2 ? 0.18f : -0.18f), 1 };
            add_note(L, R, n, &nt);
        }
    }

    /* kit */
    for (double t = 0.0; t < seconds; t += 0.5) {
        int beat = ((int)(t * 2.0)) % 4;
        add_kick(L, R, n, t, (beat == 0 || beat == 2) ? 0.22f : 0.14f);
        add_hat(L, R, n, t + 0.25, 0.045f);
        if (beat == 1 || beat == 3) add_snare(L, R, n, t, 0.085f);
    }

    /* gentle one-pole lowpass on the mix, then normalize */
    float lpL = 0.0f, lpR = 0.0f;
    for (int i = 0; i < n; ++i) {
        lpL += (L[i] - lpL) * 0.18f;
        lpR += (R[i] - lpR) * 0.18f;
        L[i] = lpL; R[i] = lpR;
    }
    float peak = 0.0f;
    for (int i = 0; i < n; ++i) {
        float a = fabsf(L[i]), b = fabsf(R[i]);
        if (a > peak) peak = a;
        if (b > peak) peak = b;
    }
    if (peak > 1e-6f) {
        float g = 0.89f / peak;
        for (int i = 0; i < n; ++i) { L[i] *= g; R[i] *= g; }
    }
    /* fade in/out */
    int fade = (int)(1.0 * SR);
    for (int i = 0; i < fade && i < n; ++i) {
        float g = (float)i / (float)fade;
        L[i] *= g; R[i] *= g;
        int j = n - 1 - i;
        if (j >= 0) { L[j] *= g; R[j] *= g; }
    }

    FILE *f = fopen(path, "wb");
    if (!f) return 1;
    uint32_t frames = (uint32_t)n;
    uint32_t data = frames * 2 * 2;
    fwrite("RIFF", 1, 4, f);
    uint32_t riff = 36 + data;
    fwrite(&riff, 4, 1, f);
    fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f);
    uint32_t fmt = 16;
    fwrite(&fmt, 4, 1, f);
    short audio_fmt = 1;
    fwrite(&audio_fmt, 2, 1, f);
    short chans = 2;
    fwrite(&chans, 2, 1, f);
    uint32_t rate = SR;
    fwrite(&rate, 4, 1, f);
    uint32_t bytes = rate * chans * 2;
    fwrite(&bytes, 4, 1, f);
    short bps = 16;
    short block_align = chans * (bps / 8);
    fwrite(&block_align, 2, 1, f);
    fwrite(&bps, 2, 1, f);
    fwrite("data", 1, 4, f);
    fwrite(&data, 4, 1, f);
    for (int i = 0; i < n; ++i) {
        short a = (short)(L[i] * 32767.0f);
        short b = (short)(R[i] * 32767.0f);
        fwrite(&a, 2, 1, f);
        fwrite(&b, 2, 1, f);
    }
    fclose(f);
    free(L); free(R);
    printf("cast_audio: %s %.1f s, %d frames, peak-normalized\n", path, seconds, frames);
    return 0;
}