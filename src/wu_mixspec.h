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

#endif
