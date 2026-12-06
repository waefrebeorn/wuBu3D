#include "wu_place.h"
#include <math.h>

#define WU_SOUND_SPEED 343.0f
#define WU_PI 3.14159265f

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
    float az = (fabsf(x) < 1.0e-6f && fabsf(fwd) < 1.0e-6f) ? 0.0f : atan2f(x, fwd) * (180.0f / WU_PI);
    p.az_deg = az;

    /* 2.9 ms per metre. Capped at half a second: an event later than that belongs in a different cut, not a delay line. */
    p.delay_ms = (p.dist_m / WU_SOUND_SPEED) * 1000.0f;
    if (p.delay_ms > 500.0f) p.delay_ms = 500.0f;

    /* Equal power across the pair: p = sin(azimuth) is the lateral coordinate the binaural stage already uses, so a
       source behind the listener lands centred here too, exactly as it does in wb_atmos. */
    float pan = sinf(az * (WU_PI / 180.0f));
    float th = (pan + 1.0f) * (WU_PI / 4.0f);
    p.gl = cosf(th);
    p.gr = sinf(th);

    /* Inverse square with a 1 m reference, floored at -34 dB so a bus at 40 m is still audible under the dialogue. */
    float att = 1.0f / (1.0f + d2);
    if (att < 0.02f) att = 0.02f;
    p.att = att;
    return p;
}

/* Compose a child position into the listener's frame through ONE parent space. Two rotations and two adds; nest by
   calling again with the result's parent. A footstep in a bus on a street is the same arithmetic twice. */
WuPlace wu_place_in(const WuSpace *space, float x, float y, float z)
{
    if (!space) return wu_place_from(x, y, z);
    float r = space->yaw_deg * (WU_PI / 180.0f);
    float c = cosf(r), s = sinf(r);
    /* clockwise-positive yaw: a child straight ahead (-Z) lands on +X when the parent faces +90 */
    float wx = space->x + (x * c - z * s);
    float wz = space->z + (x * s + z * c);
    float wy = space->y + y;
    return wu_place_from(wx, wy, wz);
}
