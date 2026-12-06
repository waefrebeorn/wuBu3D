/* wu_loudness.h -- ITU-R BS.1770 integrated loudness. */
#ifndef WU_LOUDNESS_H
#define WU_LOUDNESS_H
#define WU_LOUD_MAX_SEG 20000   /* 100 ms segments: 2000 s at most, which is far longer than any film here */
typedef struct WU_Loudness WU_Loudness;
WU_Loudness *wu_loudness_new(double sr);
void wu_loudness_free(WU_Loudness *L);
void wu_loudness_feed(WU_Loudness *L, const float *l, const float *r, int n);
double wu_loudness_integrated(const WU_Loudness *L);
double wu_loudness_range(const WU_Loudness *L);
double wu_loudness_peak(const WU_Loudness *L);
#endif
