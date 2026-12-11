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
    float xm = 1.0f - clampf(ndotv, 0.0f, 1.0f);
    float xm2 = xm * xm;
    float f = f0 + (1.0f - f0) * xm2 * xm2 * xm;   /* powf(x,5) unrolled: constant exponent, two transcendentals saved */
    return spec * f * clampf(coat, 0.0f, 1.0f);
}

float brdf_sheen(float ndotv, float roughness, float amount)
{
    float r = clampf(roughness, 0.05f, 1.0f);
    float x = 1.0f - clampf(ndotv, 0.0f, 1.0f);
    return amount * powf(x, 3.0f / r);
}

float brdf_strand_spec(V3 T, V3 L, V3 V, float n)
{
    float tl = vdot(T, L);
    float tv = vdot(T, V);
    float sin_tl = sqrtf(clampf(1.0f - tl * tl, 0.0f, 1.0f));
    float sin_tv = sqrtf(clampf(1.0f - tv * tv, 0.0f, 1.0f));
    /* == -cos(thetaL + thetaV): zero when the light and the eye are symmetric about the strand's normal plane at
       45 degrees each, which is why real hair has a dark gap either side of the highlight band. */
    float d = sin_tl * sin_tv - tl * tv;
    if (d <= 0.0f) return 0.0f;
    return powf(d, n > 0.0f ? n : 0.0f);
}

float brdf_hair_lobe(V3 T, V3 N, V3 L, V3 V, float shift, float expo)
{
    V3 t = vnorm(vadd(T, vmul(N, shift)));
    return brdf_strand_spec(t, L, V, expo);
}

float brdf_sheen_charlie(V3 N, V3 L, V3 V, V3 H, float roughness)
{
    float a = clampf(roughness, 0.07f, 1.0f);     /* the exponent is 1/(2a^2); smaller than this overflows */
    float m = a * a;
    float nh = clampf(vdot(N, H), 0.0f, 1.0f);
    float sin2 = clampf(1.0f - nh * nh, 1e-6f, 1.0f);
    float d = (2.0f + 1.0f / m) * powf(sin2, 1.0f / (2.0f * m)) / (2.0f * PI);
    float nl = clampf(vdot(N, L), 0.0f, 1.0f);
    float nv = clampf(vdot(N, V), 0.0f, 1.0f);
    float denom = nl + nv - nl * nv;
    float vis = denom > 1e-5f ? 1.0f / (4.0f * denom) : 0.0f;   /* height-correlated, same as our GGX path */
    return d * vis;
}

float brdf_ggx_alpha2(float roughness)
{
    float a = clampf(roughness, 1e-3f, 1.0f);
    a = a * a;
    return a * a;
}

float brdf_ggx_d_pre(float ndoth, float a2)
{
    float nh = clampf(ndoth, 0.0f, 1.0f);
    float d = nh * nh * (a2 - 1.0f) + 1.0f;
    return a2 / (PI * d * d);
}

float brdf_ggx_d(float ndoth, float roughness)
{
    /* alpha = roughness^2, the Disney convention: roughness is perceptual, alpha is the variance of the slopes. Using
       roughness directly is the usual first mistake and makes a "0.5" surface far too sharp. */
    /* alpha = roughness^2, so alpha^2 = roughness^4. Squaring once instead of twice is the "usual first mistake" this
       comment used to claim to avoid — and the integral gate did NOT catch it, because D*cos integrates to 1 for any
       alpha. Normalisation and convention are two different errors and need two different gates.
       Split into alpha2 + d_pre so a multi-light loop can hoist the per-pixel alpha2 (identical arithmetic). */
    return brdf_ggx_d_pre(ndoth, brdf_ggx_alpha2(roughness));
}

float brdf_fresnel(float cos_theta, float f0)
{
    /* Schlick. `1 - cos` clamped at zero matters: at grazing the reflection goes to 1, which is why a window shows the
       sky, and a negative cosine (a light behind the surface) must not wrap back to a bright rim. */
    float c = clampf(cos_theta, 0.0f, 1.0f);
    float m = 1.0f - c;
    float m2 = m * m;
    return f0 + (1.0f - f0) * m2 * m2 * m;
}
