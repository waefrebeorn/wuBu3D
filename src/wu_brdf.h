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

/* Cloth sheen: a soft rim that grows as the surface turns away, stronger at low roughness.
   NOTE: this is a function of the view angle ALONE, so it cannot respond to where the light is and is not a BSDF —
   it brightens a silhouette identically whether the lamp is in front or behind. Kept for compatibility; new work
   should call `brdf_sheen_charlie`. */
float brdf_sheen(float ndotv, float roughness, float amount);

/* Strand specular, Kajiya & Kay 1989: treat the fibre as a cylinder with tangent T and shade its cross-section.
       spec = Ks * max(0, sin(T,L) sin(T,V) - cos(T,L) cos(T,V))^n   ( == -cos(thetaL + thetaV) )
   The highlight is a band lying across the strands that slides with T, and it survives at grazing angles where a
   normal-based lobe has already collapsed. Hair, fur, brushed fibre, grass. A surface NDF cannot produce it: there
   is no T in the equation, so the highlight is always round. */
float brdf_strand_spec(V3 T, V3 L, V3 V, float n);

/* One hair lobe with its tangent displaced in the normal plane: T' = normalize(T + shift*N). Two calls, +shift and
   -shift, give the white primary + tinted secondary pair of game hair. The displacement is what separates the
   highlights the way Marschner's per-lobe tilt does, at a fraction of the cost. */
float brdf_hair_lobe(V3 T, V3 N, V3 L, V3 V, float shift, float expo);

/* Charlie sheen, Estevez & Kulla 2017: the velvet/denim halo as a real microfacet term, D * Vis.
       D    = (2 + 1/m) * sin(theta_h)^(1/(2m)) / (2*pi),  m = alpha^2
       Vis  = 1 / (4 (N.L + N.V - (N.L)(N.V)))
   Because D blows up as theta_h approaches 90 degrees this is a broad soft lobe that brightens at grazing angles
   AND depends on the light direction, which `brdf_sheen` does not. Roughness selects velvet (high) to satin (low). */
float brdf_sheen_charlie(V3 N, V3 L, V3 V, V3 H, float roughness);

/* GGX/Trowbridge-Reitz normal distribution, and Schlick's Fresnel.
 *
 * Both were missing here and existed only in `legacy/render2.c`, an unbuilt 559-line monolith — the last file in the
 * tree that the module doctrine had not reached. Reimplemented rather than moved, and gated by the property that makes
 * a microfacet distribution a distribution: **the D term integrated over the hemisphere against cosine is 1**. A
 * normalisation error is the classic way to get a plausible-looking highlight that is wrong by a constant factor, and
 * the integral catches it where a screenshot cannot.
 *
 *   D(m, alpha) = alpha^2 / (pi * ((n.h)^2 (alpha^2 - 1) + 1)^2),  alpha = roughness^2
 *   F(cos, f0)  = f0 + (1 - f0) (1 - cos)^5
 */
float brdf_ggx_d(float ndoth, float roughness);
/* GGX alpha^2, the pre-split D term, and Schlick fresnel are header-inline: shade_pixel calls
   them per light per pixel, and as externs each was an out-of-line call around four multiplies.
   Bodies moved verbatim; brdf_ggx_d in the .c still composes alpha2+d_pre. */
static inline float brdf_ggx_alpha2(float roughness)
{
    float a = clampf(roughness, 1e-3f, 1.0f);
    a = a * a;
    return a * a;
}

static inline float brdf_ggx_d_pre(float ndoth, float a2)
{
    float nh = clampf(ndoth, 0.0f, 1.0f);
    float d = nh * nh * (a2 - 1.0f) + 1.0f;
    return a2 / (PI * d * d);
}

static inline float brdf_fresnel(float cos_theta, float f0)
{
    /* Schlick. `1 - cos` clamped at zero matters: at grazing the reflection goes to 1, which is why a window shows the
       sky, and a negative cosine (a light behind the surface) must not wrap back to a bright rim. */
    float c = clampf(cos_theta, 0.0f, 1.0f);
    float m = 1.0f - c;
    float m2 = m * m;
    return f0 + (1.0f - f0) * m2 * m2 * m;
}


#endif /* WU_WU_BRDF_H */
