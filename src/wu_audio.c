/* wu_audio — see wu_audio.h for why the mix is float and the clamp is at the write. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_audio.h"

/* int16 full-scales (values unchanged): encode clamps to [MIN, MAX] after scaling by
   MAX; decode divides by 2^15. */
#define AUDIO_I16_MAX   32767.0f
#define AUDIO_I16_MIN   (-32768.0f)
#define AUDIO_I16_SCALE (1.0f / 32768.0f)
#define WA_HDR_BYTES 44 /* canonical PCM WAV header: buffer, write size, check */

int16_t audio_to_i16(float v)
{
    float s = v * AUDIO_I16_MAX;
    if (s > AUDIO_I16_MAX) s = AUDIO_I16_MAX;
    if (s < AUDIO_I16_MIN) s = AUDIO_I16_MIN;
    return (int16_t)(s < 0.0f ? s - 0.5f : s + 0.5f);
}

static uint32_t rd32(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t rd16(const unsigned char *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

int wav_load(Wav *w, const char *path)
{
    if (!w || !path) return 0;
    memset(w, 0, sizeof(*w));
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    unsigned char hdr[12];
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0) {
        fclose(f);
        fprintf(stderr, "wav_load: %s is not a RIFF/WAVE file\n", path);
        return 0;
    }
    int channels = 0, rate = 0, bits = 0, ok = 0;
    long data_off = 0;
    long data_len = 0;
    /* Walk the chunks. Assuming a 44-byte header breaks on any file that carries a LIST/INFO block before `data`,
       which is most files written by DAWs — the reader would then decode metadata as audio. */
    for (;;) {
        unsigned char ch[8];
        if (fread(ch, 1, 8, f) != 8) break;
        uint32_t len = rd32(ch + 4);
        long body = ftell(f);
        if (memcmp(ch, "fmt ", 4) == 0 && len >= 16) {
            unsigned char fmt[16];
            if (fread(fmt, 1, 16, f) != 16) break;
            int fmt_tag = rd16(fmt);
            channels = rd16(fmt + 2);
            rate = (int)rd32(fmt + 4);
            bits = rd16(fmt + 14);
            if (fmt_tag != 1) {                     /* 1 = PCM; anything else (float, ADPCM) is refused */
                fclose(f);
                fprintf(stderr, "wav_load: %s is not PCM (format tag %d)\n", path, fmt_tag);
                return 0;
            }
            fseek(f, body + (long)len + (long)(len & 1u), SEEK_SET);
        } else if (memcmp(ch, "data", 4) == 0) {
            data_off = body;
            data_len = (long)len;
            ok = 1;
            break;
        } else {
            fseek(f, body + (long)len + (long)(len & 1u), SEEK_SET);   /* chunks are padded to even */
        }
    }
    if (!ok || channels < 1 || channels > 2 || rate < 1 || bits != 16) {
        fclose(f);
        fprintf(stderr, "wav_load: %s: channels %d rate %d bits %d unsupported\n", path, channels, rate, bits);
        return 0;
    }
    int frames = (int)(data_len / (2 * channels));
    if (frames < 1) { fclose(f); return 0; }
    w->pcm = (int16_t *)malloc((size_t)frames * (size_t)channels * sizeof(int16_t));
    if (!w->pcm) { fclose(f); return 0; }
    fseek(f, data_off, SEEK_SET);
    size_t got = fread(w->pcm, sizeof(int16_t), (size_t)frames * (size_t)channels, f);
    fclose(f);
    if ((int)got != frames * channels) { free(w->pcm); w->pcm = NULL; return 0; }
    w->frames = frames;
    w->channels = channels;
    w->rate = rate;
    return 1;
}

void wav_free(Wav *w)
{
    if (!w) return;
    free(w->pcm);
    memset(w, 0, sizeof(*w));
}

int wav_save(const char *path, const int16_t *pcm, int frames, int channels, int rate)
{
    if (!path || !pcm || frames < 1 || channels < 1 || channels > 2 || rate < 1) return 0;
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    uint32_t data_bytes = (uint32_t)frames * (uint32_t)channels * 2u;
    unsigned char h[WA_HDR_BYTES];
    memcpy(h, "RIFF", 4);
    uint32_t riff = 36u + data_bytes;
    for (int i = 0; i < 4; ++i) h[4 + i] = (unsigned char)((riff >> (8 * i)) & 0xffu);
    memcpy(h + 8, "WAVEfmt ", 8);
    for (int i = 0; i < 4; ++i) h[16 + i] = (unsigned char)((16u >> (8 * i)) & 0xffu);
    h[20] = 1; h[21] = 0;                                   /* PCM */
    h[22] = (unsigned char)(channels & 0xff);
    h[23] = 0;
    for (int i = 0; i < 4; ++i) h[24 + i] = (unsigned char)(((uint32_t)rate >> (8 * i)) & 0xffu);
    uint32_t byte_rate = (uint32_t)rate * (uint32_t)channels * 2u;
    for (int i = 0; i < 4; ++i) h[28 + i] = (unsigned char)((byte_rate >> (8 * i)) & 0xffu);
    h[32] = (unsigned char)(channels * 2); h[33] = 0;       /* block align */
    h[34] = 16; h[35] = 0;                                  /* bits per sample */
    memcpy(h + 36, "data", 4);
    for (int i = 0; i < 4; ++i) h[40 + i] = (unsigned char)((data_bytes >> (8 * i)) & 0xffu);
    int okw = (fwrite(h, 1, WA_HDR_BYTES, f) == WA_HDR_BYTES) &&
              (fwrite(pcm, 2, (size_t)frames * (size_t)channels, f) == (size_t)frames * (size_t)channels);
    if (fclose(f) != 0) okw = 0;
    return okw;
}

typedef struct { const Wav *src; long at; float gain; } Track;

struct WuMix {
    Track *t;
    int n, cap;
    int rate;
};

WuMix *mix_new(int rate)
{
    if (rate < 1) return NULL;
    WuMix *m = (WuMix *)calloc(1, sizeof(*m));
    if (!m) return NULL;
    m->cap = 8;
    m->rate = rate;
    m->t = (Track *)calloc((size_t)m->cap, sizeof(Track));
    if (!m->t) { free(m); return NULL; }
    return m;
}

void mix_free(WuMix *m)
{
    if (!m) return;
    free(m->t);
    free(m);
}

static int g_rate_mismatches;

int mix_rate_mismatches(void) { return g_rate_mismatches; }

int mix_add(WuMix *m, const Wav *src, float at_s, float gain)
{
    if (!m || !src || !src->pcm || at_s < 0.0f) return 0;
    /* The clip's samples are placed one-for-one, so its rate IS the timeline's rate. Differing rates would play the
       clip fast and sharp by the ratio — 44100/48000 is 8% and about 1.5 semitones — and no listener would call it a
       bug, they would call it "the sound is wrong". Refuse, count, and let the caller decide what to do about it. */
    if (src->rate != m->rate) { g_rate_mismatches++; return 0; }
    if (m->n == m->cap) {
        int cap = m->cap * 2;
        Track *t = (Track *)realloc(m->t, (size_t)cap * sizeof(Track));
        if (!t) return 0;
        m->t = t;
        m->cap = cap;
    }
    /* sample-exact placement: one conversion, no resampling, so a clip at 0.5 s at 48 kHz starts on sample 24000 */
    m->t[m->n].src = src;
    m->t[m->n].at = (long)(at_s * (float)m->rate + 0.5f);
    m->t[m->n].gain = gain;
    m->n++;
    return 1;
}

int mix_samples(const WuMix *m, float seconds)
{
    if (!m || !(seconds > 0.0f)) return 0;
    return (int)(seconds * (float)m->rate + 0.5f);
}

int mix_render(WuMix *m, float *out, int n)
{
    if (!m || !out || n < 1) return 0;
    for (int i = 0; i < n * 2; ++i) out[i] = 0.0f;          /* silence, not stale memory */
    for (int k = 0; k < m->n; ++k) {
        const Wav *s = m->t[k].src;
        long at = m->t[k].at;
        float g = m->t[k].gain;
        for (int i = 0; i < n; ++i) {
            long src_i = (long)i - at;
            if (src_i < 0 || src_i >= s->frames) continue;
            if (s->channels == 2) {
                out[i * 2] += (float)s->pcm[src_i * 2] * AUDIO_I16_SCALE * g;
                out[i * 2 + 1] += (float)s->pcm[src_i * 2 + 1] * AUDIO_I16_SCALE * g;
            } else {
                float v = (float)s->pcm[src_i] * AUDIO_I16_SCALE * g;
                out[i * 2] += v;
                out[i * 2 + 1] += v;
            }
        }
    }
    for (int i = 0; i < n * 2; ++i) {                        /* clamp once, at the end, in float */
        if (out[i] > 1.0f) out[i] = 1.0f;
        else if (out[i] < -1.0f) out[i] = -1.0f;
    }
    return n;
}

int mix_encode_i16(const float *in, int16_t *out, int n)
{
    if (!in || !out || n < 1) return 0;
    for (int i = 0; i < n * 2; ++i) out[i] = audio_to_i16(in[i]);
    return n;
}
