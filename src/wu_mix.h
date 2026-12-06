/* wu_mix.h -- A TRACK MIXER, because a single mix buffer cannot be balanced.
 *
 * Found by reading waefrebeorn/big-mac's wb_audio_mixer.c: thirty-two tracks, each with volume, pan, mute, solo and a VU
 * level, master volume and master VU. That structure is what this engine's audio lacked -- voice, bed, ambience and world
 * effects were all summed into one array, so "the door is too loud" could only be fixed by editing the door's own gain
 * constant, and nothing could be soloed to hear what was wrong.
 *
 * Adopted: the TRACK MODEL. Not adopted: big-mac's arcade renderers (laser, explosion, pickup, powerup) -- wrong genre,
 * and the same synthesis approach this engine is moving away from for foley.
 *
 * C11. Caller owns the sample buffers; this owns only the routing.
 */
#ifndef WU_MIX_H
#define WU_MIX_H

#define WU_MIX_TRACKS 8
#define WU_MIX_NAME   24

typedef struct WuMix WuMix;

typedef enum {
    WU_TRACK_VOICE = 0,   /* filmsay's lines                                                    */
    WU_TRACK_MUSIC,       /* bed_synth                                                          */
    WU_TRACK_WORLD,       /* footsteps, cloth, doors, vehicles -- the film's own events        */
    WU_TRACK_AMBIENCE,    /* the street floor                                                    */
    WU_TRACK_COUNT
} WuTrackId;

WuMix *wu_mix_new(int n);                 /* n samples of timeline; NULL on bad args */
void   wu_mix_free(WuMix *m);
int    wu_mix_frames(const WuMix *m);

/* Per-track controls. Names come from WuTrackId so nothing in the code is a bare 0,1,2. */
void wu_mix_set_gain(WuMix *m, int track, float gain);   /* linear, 1.0 = unity */
void wu_mix_set_pan(WuMix *m, int track, float pan);     /* -1 left .. +1 right */
void wu_mix_set_mute(WuMix *m, int track, int muted);
void wu_mix_set_solo(WuMix *m, int track, int soloed);
float wu_mix_track_peak(const WuMix *m, int track);

/* Add `n` mono samples into a track at sample offset `at`. Clipped by samples outside the timeline. */
int wu_mix_put(WuMix *m, int track, const float *src, int n, int at);

/* Sum every audible track to stereo. Solo wins over mute: if ANY track is soloed, only soloed tracks are heard -- the
   behaviour every editor has and the reason a solo is useful for finding a fault. Returns the master peak. */
float wu_mix_render(WuMix *m, float *left, float *right, float master_gain);

#endif
