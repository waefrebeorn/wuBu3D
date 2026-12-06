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

/* A SPACE IS A PLACE YOU CAN BE INSIDE OF. The world is not one coordinate system with objects in it; it is spaces
   nested in spaces - a foot in a body, a body in a bus, a bus on a street - and each level is one rotation and one
   translation away from its parent. That is why it costs nothing: composing a child position into the listener's frame is
   a rotate and an add, per event, per block. yaw_deg turns clockwise seen from above (+90 faces +X). */
typedef struct {
    float x, y, z;    /* the space's origin, in its parent's frame */
    float yaw_deg;
} WuSpace;

WuPlace wu_place_from(float x, float y, float z);
WuPlace wu_place_in(const WuSpace *space, float x, float y, float z);

#endif
