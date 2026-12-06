/* wu_mixspec.h -- the delivery targets, from the standards rather than from taste.
 *
 * These are not style choices and they are not ours to invent. Loudness and true peak are specified because programmes
 * and advertisements share a living room and the listener should not reach for the remote between them.
 *
 *   Netflix / Prime / Disney / HBO   -27 LKFS, dialogue-gated, true peak -2 dBTP
 *   ATSC A/85 (US broadcast)         -24 LKFS, dialogue-gated, true peak -2 dBTP
 *   EBU R 128 (European broadcast)   -23 LUFS, relative gate,  true peak -1 dBTP
 *
 * BS.1770 is the measurement algorithm behind all three; the LUFS/LKFS naming difference is only convention. A mix that
 * peaks at -0.72 dBFS, which is where this engine's limiter sat, PASSES NOBODY'S QC: it is above every true-peak ceiling
 * in the table, and inter-sample peaks on playback would clip on top of that.
 */
#ifndef WU_MIXSPEC_H
#define WU_MIXSPEC_H

#define WU_LKFS_NETFLIX      (-27.0f)   /* dialogue-gated, streaming originals */
#define WU_LKFS_ATSC_A85     (-24.0f)   /* US broadcast, dialogue anchor */
#define WU_LKFS_EBU_R128     (-23.0f)   /* European broadcast */
#define WU_TRUE_PEAK_DBTP    (-2.0f)    /* broadcast and streaming ceiling */
#define WU_TRUE_PEAK_DBTP_R128 (-1.0f)  /* EBU R 128 ceiling, 1 dB more room */
#define WU_LUFS_TOLERANCE_LU    2.0f    /* ATSC and Netflix both allow about +-2 LU */

/* Linear gain for a dB figure. Used where a filter or limiter needs a coefficient rather than a label. */
static inline float wu_db_to_linear(float db) { extern float powf(float, float); return powf(10.0f, db / 20.0f); }


/* THE FULL TABLE, because one film is many deliverables. Integrated target and true-peak ceiling per destination; the
   engine picks one at render time instead of hardcoding the one that happened to be researched first.
     Netflix/Prime/Disney/HBO   -27 LKFS  -2 dBTP   dialogue-gated
     Cinema theatrical          -27 LKFS  -2 dBTP
     ATSC A/85 (US broadcast)   -24 LKFS  -2 dBTP
     EBU R 128 (EU broadcast)   -23 LUFS  -1 dBTP
     PlayStation 5              -23 LUFS  -2 dBTP
     Xbox Series X/S            -24 LUFS  -2 dBTP
     Apple Music / podcast      -16 LUFS  -1 dBTP
     Spotify / YouTube / Tidal  -14 LUFS  -1 dBTP
     LOUD WEB / COMMERCIAL      -12 LUFS  -1 dBTP   <-- the loud end, and the edge of usefulness
   The -12 row is the one worth understanding: it is the loud commercial master, and the guidance is explicit that pushing
   PAST it is self-defeating - every normalising platform turns the excess straight back down, so the only thing a louder
   master buys is squashed dynamics. A film does not live at -12 by accident; it is chosen for ads and loud web video. */
typedef struct {
    const char *name;
    float lkfs;
    float true_peak_dbtp;
} WuLoudnessTarget;

static const WuLoudnessTarget WU_TARGETS[] = {
    { "film-streaming", -27.0f, -2.0f },
    { "cinema",         -27.0f, -2.0f },
    { "atsc-a85",       -24.0f, -2.0f },
    { "ebu-r128",       -23.0f, -1.0f },
    { "ps5",            -23.0f, -2.0f },
    { "xbox",           -24.0f, -2.0f },
    { "apple",          -16.0f, -1.0f },
    { "spotify",        -14.0f, -1.0f },
    { "loud-web",       -12.0f, -1.0f },
    { "commercial",     -12.0f, -1.0f },
};

#endif
