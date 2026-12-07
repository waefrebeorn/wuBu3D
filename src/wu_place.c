#include "wu_place.h"
#include <math.h>

#define WU_SOUND_SPEED_MPS 343.0f        /* dry air at 20 C */
#define WU_MAX_DELAY_MS 500.0f           /* beyond half a second it is a different cut, not a delay */
#define WU_ATTEN_FLOOR 0.02f             /* about -34 dB, so a bus at 40 m stays under the dialogue */
#define WU_DEG_PER_RAD  (180.0f / WU_PI)  /* radians to degrees, in one place */
#define WU_MS_PER_SEC   1000.0f
#define WU_MEDIAN_EPS   1.0e-6f           /* below this both lateral and forward are zero: the degenerate vertical */
#define WU_ATT_REF_M    1.0f              /* the distance at which attenuation is unity */
#define WU_PI 3.14159265f
#define WU_RAD_PER_DEG (WU_PI / 180.0f) /* azimuth/yaw conversion, both sites */

WuPlace wu_place_from(float x, float y, float z)
{
    WuPlace p;
    float d2 = x * x + y * y + z * z;
    p.dist_m = sqrtf(d2);

    /* azimuth measured from the listener's forward axis (-Z), positive toward +X (right). atan2 of the lateral
       component against the forward component gives the whole circle; the -Z is what makes "ahead" zero. */
    /* A source DIRECTLY ABOVE OR BELOW has no azimuth, and atan2(0, -0.0) answers 180 degrees because of the sign of
       zero, not because it is behind you. Both directions are centred, so the degenerate case is named rather than left
       to the C library's treatment of negative zero. */
    float fwd = -z;
    float az = (fabsf(x) < WU_MEDIAN_EPS && fabsf(fwd) < WU_MEDIAN_EPS) ? 0.0f : atan2f(x, fwd) * WU_DEG_PER_RAD;
    p.az_deg = az;

    /* 2.9 ms per metre. Capped at half a second: an event later than that belongs in a different cut, not a delay line. */
    p.delay_ms = (p.dist_m / WU_SOUND_SPEED_MPS) * WU_MS_PER_SEC;
    if (p.delay_ms > WU_MAX_DELAY_MS) p.delay_ms = WU_MAX_DELAY_MS;

    /* Equal power across the pair: p = sin(azimuth) is the lateral coordinate the binaural stage already uses, so a
       source behind the listener lands centred here too, exactly as it does in wb_atmos. */
    float pan = sinf(az * WU_RAD_PER_DEG);
    float th = (pan + 1.0f) * (WU_PI / 4.0f);
    p.gl = cosf(th);
    p.gr = sinf(th);

    /* Inverse square with a 1 m reference, floored at -34 dB so a bus at 40 m is still audible under the dialogue. */
    float att = WU_ATT_REF_M * WU_ATT_REF_M / (WU_ATT_REF_M * WU_ATT_REF_M + d2);
    if (att < WU_ATTEN_FLOOR) att = WU_ATTEN_FLOOR;
    p.att = att;
    return p;
}

/* Compose a child position into the listener's frame through ONE parent space. Two rotations and two adds; nest by
   calling again with the result's parent. A footstep in a bus on a street is the same arithmetic twice. */
WuPlace wu_place_in(const WuSpace *space, float x, float y, float z)
{
    if (!space) return wu_place_from(x, y, z);
    float r = space->yaw_deg * WU_RAD_PER_DEG;
    float c = cosf(r), s = sinf(r);
    /* clockwise-positive yaw: a child straight ahead (-Z) lands on +X when the parent faces +90 */
    float wx = space->x + (x * c - z * s);
    float wz = space->z + (x * s + z * c);
    float wy = space->y + y;
    return wu_place_from(wx, wy, wz);
}
