/* wu_audio_regress -- the audio half of the regression gate (GAPS 85), sibling of wu_regress.
 *
 * DESIGN, FROM THE GOLDEN-AUDIO LITERATURE AND AGAINST THE OBVIOUS TOLERANCE: golden-audio testing works in tiers.
 * Tier 1 is byte-identical PCM, for a deterministic renderer on a fixed target, where any difference is a real change.
 * Tier 2 is feature-equivalence within cross-platform tolerances (loudness within a tenth of a LU and the like), which
 * exists because floating-point sums round differently across CPUs and libms. This renderer is deterministic on this
 * box - the image gate next to it proves exactness across renders - so this tool is Tier 1: a 64-bit FNV-1a over the
 * int16 sample bytes is THE gate, exactly as the frame hash is. A platform or compiler change that flips last-bit
 * roundings will break it; that is a deliberate re-bless, and the per-ear table below is what shows whether the break
 * was sample-level noise or an audible-scale move before anyone re-blesses.
 *
 * The descriptor, because the gap this closes asks for per-ear energy by name: RMS level per ear in 400 ms segments
 * (the BS.1770 block length the loudness meter in this tree already uses), printed as L, R and R-L in dBFS. On a
 * failure the segments that moved by more than 0.05 dB are named first, so a channel swap, a level trim or a spatial
 * change reads as what it is instead of as a hash. The energy table never passes a frame the exact hash failed.
 *
 * Format is the canonical WAV the renderer writes, parsed by walking RIFF chunks rather than assuming a 44-byte
 * header: a converter's LIST chunk would otherwise be read as audio, which is the same class of quiet misalignment
 * the image reader had with C444. Mono is accepted (right ear mirrors left, as in loudness_probe); the gate's
 * baseline pins channels, so a mono render against a stereo baseline fails on the header.
 */
#define _POSIX_C_SOURCE 200809L

/* Silence sentinel and 16-bit full scale: dbfs and both peak reports agree. */
#define WAR_SILENCE_DB -999.0
#define WAR_FS 32768.0
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

static uint64_t fnv1a(const uint8_t *p, size_t n)
{
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 1099511628211ull; }
    return h;
}

static unsigned rd16(const uint8_t *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }
static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static double dbfs(double sumsq, long long n)
{
    if (n <= 0 || sumsq <= 0.0) return WAR_SILENCE_DB;
    return 20.0 * log10(sqrt(sumsq / (double)n) / WAR_FS);
}

typedef struct { double l, r; } Seg;

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: wu_audio_regress <file.wav> [baseline.txt]\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "wu_audio_regress: cannot open %s\n", argv[1]); return 2; }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 2; }
    long fsz_l = ftell(f);
    if (fsz_l <= 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 2; }
    size_t fsz = (size_t)fsz_l;
    uint8_t *buf = malloc(fsz);
    if (!buf || fread(buf, 1, fsz, f) != fsz) { fprintf(stderr, "wu_audio_regress: cannot read %s\n", argv[1]); free(buf); fclose(f); return 2; }
    fclose(f);

    if (fsz < 12 || memcmp(buf, "RIFF", 4) != 0 || memcmp(buf + 8, "WAVE", 4) != 0) {
        fprintf(stderr, "wu_audio_regress: not a wav: %s\n", argv[1]);
        free(buf);
        return 2;
    }
    int fmt_ok = 0, ch = 0, bits = 0;
    long rate = 0;
    const uint8_t *data = NULL;
    size_t dlen = 0;
    for (size_t off = 12; off + 8 <= fsz; ) {
        const uint8_t *id = buf + off;
        uint32_t csz = rd32(buf + off + 4);
        size_t body = off + 8;
        if (body > fsz || csz > fsz - body) { fprintf(stderr, "wu_audio_regress: truncated chunk\n"); free(buf); return 2; }
        if (!memcmp(id, "fmt ", 4) && csz >= 16) {
            unsigned format = rd16(buf + body);
            ch = (int)rd16(buf + body + 2);
            rate = (long)rd32(buf + body + 4);
            bits = (int)rd16(buf + body + 14);
            fmt_ok = (format == 1 && ch >= 1 && rate > 0 && bits == 16);
        } else if (!memcmp(id, "data", 4)) {
            data = buf + body;
            dlen = csz;
            break;
        }
        off = body + csz + (csz & 1u);
    }
    if (!fmt_ok || !data) {
        fprintf(stderr, "wu_audio_regress: need 16-bit PCM wav with a data chunk: %s\n", argv[1]);
        free(buf);
        return 2;
    }
    long long samples = (long long)(dlen / (size_t)(ch * 2));
    if (samples <= 0) { fprintf(stderr, "wu_audio_regress: no samples\n"); free(buf); return 2; }
    long seg_len = rate * 2 / 5;   /* 400 ms: the BS.1770 block length */
    if (seg_len <= 0) seg_len = 1;
    long long nseg = (samples + seg_len - 1) / seg_len;
    Seg *segs = malloc((size_t)nseg * sizeof *segs);
    if (!segs) { free(buf); return 2; }

    double tss_l = 0.0, tss_r = 0.0;
    for (long long s = 0; s < nseg; ++s) {
        long long a = s * seg_len, b = a + seg_len < samples ? a + seg_len : samples;
        double ssl = 0.0, ssr = 0.0;
        for (long long i = a; i < b; ++i) {
            const uint8_t *p = data + (size_t)i * (size_t)(ch * 2);
            int32_t l = (int16_t)rd16(p);
            int32_t r = (ch >= 2) ? (int16_t)rd16(p + 2) : l;
            ssl += (double)l * l;
            ssr += (double)r * r;
        }
        segs[s].l = dbfs(ssl, b - a);
        segs[s].r = dbfs(ssr, b - a);
        tss_l += ssl; tss_r += ssr;
    }
    /* overall peaks in one pass, so the segment loop stays readable */
    int pk_l = 0, pk_r = 0;
    for (long long i = 0; i < samples; ++i) {
        const uint8_t *p = data + (size_t)i * (size_t)(ch * 2);
        int32_t l = (int16_t)rd16(p);
        int32_t r = (ch >= 2) ? (int16_t)rd16(p + 2) : l;
        if ((l < 0 ? -l : l) > pk_l) pk_l = l < 0 ? -l : l;
        if ((r < 0 ? -r : r) > pk_r) pk_r = r < 0 ? -r : r;
    }
    double ov_l = dbfs(tss_l, samples), ov_r = dbfs(tss_r, samples);
    double pkd_l = pk_l ? 20.0 * log10((double)pk_l / WAR_FS) : WAR_SILENCE_DB;
    double pkd_r = pk_r ? 20.0 * log10((double)pk_r / WAR_FS) : WAR_SILENCE_DB;
    uint64_t exact = fnv1a(data, dlen);

    int compare = argc > 2;
    if (!compare) {
        printf("# wu_audio_regress %ld %d %d %lld %ld\n", rate, ch, bits, samples, seg_len);
        printf("exact %016llx\n", (unsigned long long)exact);
        printf("overall L=%.2f R=%.2f D=%.2f Lpk=%.2f Rpk=%.2f\n", ov_l, ov_r, ov_r - ov_l, pkd_l, pkd_r);
        for (long long s = 0; s < nseg; ++s)
            printf("seg %04lld L=%.2f R=%.2f D=%.2f\n", s, segs[s].l, segs[s].r, segs[s].r - segs[s].l);
        printf("# segments %lld\n", nseg);
        free(segs); free(buf);
        return 0;
    }

    /* compare mode: the exact hash gates, the energy table only reports */
    FILE *bf = fopen(argv[2], "r");
    if (!bf) { fprintf(stderr, "wu_audio_regress: cannot open baseline %s\n", argv[2]); free(segs); free(buf); return 2; }
    long brate = 0, bseg = 0;
    long long bsamples = -1;
    int bch = 0, bbits = 0;
    unsigned long long bexact = 0;
    Seg *bsegs = NULL;
    long long bcap = 0, bnseg = 0;   /* capacity and recorded count are different numbers; conflating them reads uninitialised entries as baseline */
    char bl[256];
    while (fgets(bl, sizeof bl, bf)) {
        long long si;
        double blv, brv, bdv;
        if (sscanf(bl, "# wu_audio_regress %ld %d %d %lld %ld", &brate, &bch, &bbits, &bsamples, &bseg) == 5) continue;
        if (sscanf(bl, "exact %llx", &bexact) == 1) continue;
        if (sscanf(bl, "seg %lld L=%lf R=%lf D=%lf", &si, &blv, &brv, &bdv) == 4) {
            if (si >= bcap) {
                bcap = bcap ? bcap * 2 : 64;
                while (bcap <= si) bcap *= 2;
                bsegs = realloc(bsegs, (size_t)bcap * sizeof *bsegs);
                if (!bsegs) { fclose(bf); free(segs); free(buf); return 2; }
            }
            bsegs[si].l = blv; bsegs[si].r = brv;
            if (si + 1 > bnseg) bnseg = si + 1;
        }
    }
    fclose(bf);
    int fail = 0;
    if (!brate || !bexact) {
        fprintf(stderr, "wu_audio_regress: baseline %s has no header/exact line\n", argv[2]);
        free(bsegs); free(segs); free(buf);
        return 2;
    }
    if (brate != rate || bch != ch || bbits != bits || bsamples != samples || bseg != seg_len) {
        printf("FAIL header %ldHz %dch %dbit samples=%lld seg=%ld, baseline %ldHz %dch %dbit samples=%lld seg=%ld\n",
               rate, ch, bits, samples, seg_len, brate, bch, bbits, bsamples, bseg);
        fail = 1;
    }
    if (exact != bexact) {
        printf("FAIL exact %016llx baseline %016llx\n", (unsigned long long)exact, bexact);
        fail = 1;
        int shown = 0;
        for (long long s = 0; s < nseg && s < bnseg && shown < 8; ++s) {
            double dl = segs[s].l - bsegs[s].l, dr = segs[s].r - bsegs[s].r;
            if (dl > 0.05 || dl < -0.05 || dr > 0.05 || dr < -0.05) {
                printf("  seg %04lld L %.2f vs %.2f (delta %+.2f dB) R %.2f vs %.2f (delta %+.2f dB)\n",
                       s, segs[s].l, bsegs[s].l, dl, segs[s].r, bsegs[s].r, dr);
                ++shown;
            }
        }
        if (!shown) printf("  per-ear energy identical within 0.05 dB in every compared segment: sample-level difference only\n");
    }
    if (fail) printf("audio_regress: FAIL %lld samples %ldHz against %s\n", samples, rate, argv[2]);
    else printf("audio_regress: PASS %lld samples %ldHz exact-match %s\n", samples, rate, argv[2]);
    free(bsegs); free(segs); free(buf);
    return fail ? 1 : 0;
}
