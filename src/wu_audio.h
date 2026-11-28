/* wu_audio — sound: a WAV the engine can read, a WAV it can write, and a mixer that puts clips on a timeline.

A film with no audio is a slideshow. This is the last piece of assembly the engine was missing, and it is deliberately
the small version: **16-bit PCM WAV only** — no decoder, no codec, no dependency — plus a mixer that sums clips at
sample accuracy into float, and writes int16 at the end.

Three decisions worth the words:

  * **Mix in float, clamp at the write.** A sum that goes past full scale is normal (two loud clips overlap for one
    frame). Summing in int16 wraps: 0.9 + 0.9 = 1.8 becomes a large NEGATIVE sample, which is a full-scale click in
    the middle of the mix and the single most common audio bug in hand-rolled engines. Accumulating in float and
    clamping once means the worst case is a squared-off peak, not a discontinuity.
  * **Placement is sample-exact, in integer samples.** `at_s` is converted once per clip to a sample offset; nothing
    resamples, so a clip at 0.5 s at 48 kHz starts on sample 24000 and every sample before it is exactly zero. A
    film's audio has to line up with `wu_cut`'s frames, and "close enough" is an audible flam.
  * **Mono in, stereo out.** A mono source is duplicated to both channels; the mix buffer is always interleaved
    stereo, because that is what the muxer wants and a per-track channel layout is a feature nobody asked for yet.

WAV parsing walks the RIFF chunks instead of assuming a 44-byte header: files written by other tools carry LIST/INFO
chunks before `data`, and a reader that hard-codes 44 bytes silently reads metadata as audio.
*/
#ifndef WU_WU_AUDIO_H
#define WU_WU_AUDIO_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>

/* A decoded clip. Interleaved int16, `frames` samples per channel. The caller owns it and must outlive any mix. */
typedef struct {
    int16_t *pcm;
    int frames;
    int channels;     /* 1 or 2 */
    int rate;
} Wav;

/* Reads 16-bit PCM WAV. Returns 1 on success, 0 on any other format (and says why on stderr, because a silent
   failure here looks exactly like silence in the mix). */
int  wav_load(Wav *w, const char *path);
void wav_free(Wav *w);

/* Writes 16-bit PCM WAV from interleaved int16. Returns 1 on success. */
int  wav_save(const char *path, const int16_t *pcm, int frames, int channels, int rate);

/* Converts one float sample to int16 with clamping. Exposed because the clamp is the whole point. */
int16_t audio_to_i16(float v);

typedef struct WuMix WuMix;

WuMix *mix_new(int rate);                 /* NULL when rate < 1; stereo output at this rate */
void   mix_free(WuMix *m);

/* Places `src` at `at_s` seconds with a linear gain. The clip is NOT copied: it must outlive the mix.
   Returns 0 when the mix or clip is unusable, or when at_s is negative. */
/* Place a clip at `at_s`, scaled by `gain`. The clip's sample rate must equal the mix's: a 44.1 kHz clip in a
   48 kHz mix would otherwise play 8% fast and about a semitone and a half sharp, with nothing to show for it.
   Mismatched clips are REFUSED (return 0) and counted in mix_rate_mismatches(). Resampling is a separate job and
   is not silently approximated here. */
int    mix_add(WuMix *m, const Wav *src, float at_s, float gain);
/* How many clips have been refused for a sample-rate mismatch — see draw_path_warnings() for the same principle. */
int    mix_rate_mismatches(void);
int    mix_tracks(const WuMix *m);

/* Samples needed for `seconds` of output at the mix rate — how a caller sizes the buffer that matches N film frames. */
int    mix_samples(const WuMix *m, float seconds);

/* Sums every track into `out` (interleaved stereo float, `n` samples per channel) and CLAMPS to [-1, 1].
   The buffer starts at silence, so a mix with no tracks is exactly zero — not noise, not stale memory. */
/* Render n STEREO FRAMES into `out`, which must hold 2*n floats (interleaved L,R). Writing that down because a test
   of mine sized the buffer n and smashed the stack — the count is frames, the buffer is twice that, and the two were
   only a comment apart. */
int    mix_render(WuMix *m, float *out, int n);

/* Encodes an interleaved float mix to int16 in place. `n` is samples per channel. */
int    mix_encode_i16(const float *in, int16_t *out, int n);

#endif /* WU_WU_AUDIO_H */
