/* audio_rms.c -- one RMS number per video frame, so a mouth can be compared to a voice.
 *
 * The mouth in these films is driven by the same mix the viewer hears, so if the two disagree the fault is a mapping,
 * not a performance: a lag, a rate, or a window that does not match. Printing both series on the same frame grid is the
 * only way to see which.
 *
 * usage: audio_rms <file.wav> <fps>        -> "<frame> <rms>"
 *        audio_rms <file.wav> <fps> --json -> same, one line per frame, no header
 * WAV must be PCM 16-bit or float32; the mix is rendered by this tree, so that is what it is.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: audio_rms <file.wav> <fps>\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "audio_rms: cannot open %s\n", argv[1]); return 2; }
    double fps = atof(argv[2]);
    if (fps <= 0) { fprintf(stderr, "audio_rms: bad fps\n"); return 2; }

    unsigned char hdr[64];
    if (fread(hdr, 1, 44, f) != 44 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) {
        fprintf(stderr, "audio_rms: not a wav\n"); return 2;
    }
    int ch = hdr[22] | (hdr[23] << 8);
    int rate = hdr[24] | (hdr[25] << 8) | (hdr[26] << 16) | ((unsigned)hdr[27] << 24);
    int bits = hdr[34] | (hdr[35] << 8);
    if (ch < 1) ch = 1;
    if (rate <= 0 || (bits != 16 && bits != 32)) { fprintf(stderr, "audio_rms: %d Hz %d bit\n", rate, bits); return 2; }

    long per = (long)(rate / fps + 0.5);
    if (per < 1) per = 1;
    long frame = 0;
    size_t n = (size_t)per;
    unsigned char *buf = malloc(n * (size_t)bits / 8u * (size_t)ch);
    if (!buf) return 2;

    while (1) {
        size_t got = fread(buf, (size_t)bits / 8u, n * (size_t)ch, f);
        if (got == 0) break;
        double acc = 0;
        long cnt = 0;
        if (bits == 16) {
            short *s = (short *)buf;
            for (size_t i = 0; i < got; ++i) { double v = s[i] / 32768.0; acc += v * v; ++cnt; }
        } else {
            float *s = (float *)buf;
            for (size_t i = 0; i < got; ++i) { double v = s[i]; acc += v * v; ++cnt; }
        }
        double rms = cnt ? sqrt(acc / (double)cnt) : 0.0;
        printf("%ld %.5f\n", frame++, rms);
        if (got < n * (size_t)ch) break;
    }
    free(buf);
    fclose(f);
    return 0;
}
