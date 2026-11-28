/* wu_brdf — surface reflectance terms: refraction, absorption, Fresnel, coat, sheen.

Ingested from legacy/render3.c, where they sat in a 376-line menu beside antialiasing and lens flare. These
five are one subject: what a surface does to light at the point it is hit. They are pure scalar/vector
functions, so each one can be asserted against a physical property instead of against a screenshot.

Nothing here allocates, nothing here knows what a Frame is, and none of it reads a global — the legacy
`_c()` clamp and the hard-coded 1.5 IOR are parameters here.
*/
#ifndef WU_WU_BRDF_H
#define WU_WU_BRDF_H

#include "wu_math.h"

/* Snell refraction. Returns 0 and writes `out`, or -1 on total internal reflection — which is not an error
   case to paper over: at that angle the surface becomes a mirror, and a caller that ignores the return
   value renders a black hole where the water's edge should be. */
int brdf_refract(V3 dir, V3 n, float ior, V3 *out);

/* Beer-Lambert absorption through a thickness of a participating medium. Denser or thicker means darker,
   and the falloff is exponential in both — which is why doubling thickness does not halve the light. */
V3 brdf_beer_lambert(V3 sigma, float thickness);

/* Normal-incidence Fresnel reflectance from an index of refraction: F0 = ((ior-1)/(ior+1))^2. Glass at
   1.5 lands near 0.04, water at 1.33 near 0.02, diamond at 2.42 near 0.17. */
float brdf_ior_to_f0(float ior);

/* A second, much tighter GGX lobe on top of the base. Without it a lacquered surface reads as wet plastic.
   A coat is always smooth, so its roughness is fixed at 0.03 by construction. */
float brdf_clearcoat(float ndoth, float ndotv, float coat);

/* Cloth sheen: a soft rim that grows as the surface turns away, stronger at low roughness. */
float brdf_sheen(float ndotv, float roughness, float amount);

#endif /* WU_WU_BRDF_H */
