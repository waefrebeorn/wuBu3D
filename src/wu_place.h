/* wu_place.h -- where a sound is, in the terms a binaural stage needs.
 *
 * An event that carries only a time can be loud or quiet and can never be somewhere. This turns a world position into the
 * four quantities the audio stage consumes: AZIMUTH, DISTANCE, PROPAGATION DELAY and a stereo pair of gains. The listener
 * is at the origin facing -Z, which is the camera's convention in this engine, and +X is the listener's right.
 *
 * Physics, not taste: the delay is distance / 343 m/s (2.9 ms per metre, so a bus eight metres away arrives 23 ms late),
 * and the delay is what makes a distant sound feel distant before its level does.
 */
#ifndef WU_PLACE_H
#define WU_PLACE_H

typedef struct {
    float az_deg;    /* -180..180, 0 = straight ahead, positive = to the right */
    float dist_m;    /* metres from the listener */
    float delay_ms;  /* propagation delay, distance / 343 m/s */
    float gl, gr;    /* equal-power stereo gains, gl*gl + gr*gr = 1 */
    float att;       /* inverse-square attenuation, 1 m reference, floored */
} WuPlace;

WuPlace wu_place_from(float x, float y, float z);

#endif
