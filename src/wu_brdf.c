/* wu_brdf implementation. */
#include "wu_brdf.h"

int brdf_refract(V3 d, V3 n, float ior, V3 *out)
{
    if (!out) return -1;
    float dn = vdot(d, n);
    float eta = 1.0f / (ior > 1e-3f ? ior : 1.0f);
    float k = 1.0f - eta * eta * (1.0f - dn * dn);
    if (k < 0.0f) { *out = v3(0, 0, 0); return -1; }        /* total internal reflection */
    float s = eta * dn + sqrtf(k);
    *out = vsub(vmul(d, eta), vmul(n, s));
    return 0;
}

V3 brdf_beer_lambert(V3 sigma, float thickness)
{
    if (thickness < 0.0f) thickness = 0.0f;
    return v3(expf(-sigma.x * thickness), expf(-sigma.y * thickness), expf(-sigma.z * thickness));
}

float brdf_ior_to_f0(float ior)
{
    float a = (ior - 1.0f) / (ior + 1.0f + 1e-6f);
    return a * a;
}

float brdf_clearcoat(float ndoth, float ndotv, float coat)
{
    const float a = 0.03f;                                   /* a coat is always smooth */
    float d = ndoth * ndoth * (a * a - 1.0f) + 1.0f;
    float spec = (a * a) / (PI * d * d);
    float f0 = brdf_ior_to_f0(1.5f);
    float f = f0 + (1.0f - f0) * powf(1.0f - clampf(ndotv, 0.0f, 1.0f), 5.0f);
    return spec * f * clampf(coat, 0.0f, 1.0f);
}

float brdf_sheen(float ndotv, float roughness, float amount)
{
    float r = clampf(roughness, 0.05f, 1.0f);
    float x = 1.0f - clampf(ndotv, 0.0f, 1.0f);
    return amount * powf(x, 3.0f / r);
}
