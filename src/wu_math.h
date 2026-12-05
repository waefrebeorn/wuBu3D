/* wu_math — module of the wu3d engine (ranges [(26, 28), (40, 105), (884, 885)] of the former single TU). */
#ifndef WU_WU_MATH_H
#define WU_WU_MATH_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>


#define PI 3.14159265358979f
#define TAU 6.28318530717959f
/* ---------------------------------------------------------------- math */

typedef struct { float x, y, z; } V3;
typedef struct { float x, y; } V2f;
static inline V3 v3(float x, float y, float z) { V3 r = {x, y, z}; return r; }
static inline V3 vadd(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 vmul(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 vcross(V3 a, V3 b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline float vlen(V3 a) { return sqrtf(vdot(a, a)); }
static inline V3 vnorm(V3 a)
{
    float l = vlen(a);
    return l > 1e-9f ? vmul(a, 1.0f / l) : v3(0, 1, 0);
}
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* 4x4 row-major. m[row*4+col]. */
typedef struct { float m[16]; } M4;

static inline M4 m4_identity(void)
{
    M4 r = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    return r;
}

static inline M4 m4_mul(M4 a, M4 b)
{
    M4 r;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.m[i * 4 + k] * b.m[k * 4 + j];
            r.m[i * 4 + j] = s;
        }
    return r;
}

static inline M4 m4_trs(V3 pos, float rot_y, float scale)
{
    float c = cosf(rot_y), s = sinf(rot_y);
    M4 r = m4_identity();
    r.m[0] = c * scale;  r.m[2] = s * scale;
    r.m[8] = -s * scale; r.m[10] = c * scale;
    r.m[5] = scale;
    r.m[3] = pos.x; r.m[7] = pos.y; r.m[11] = pos.z;
    return r;
}

/* ROTATION ABOUT X, THE MISSING HINGE. m4_trs turns an actor about Y and nothing else, which is why every limb in this
   engine hangs straight: a shoulder that cannot pitch forward cannot gesture, and no amount of mesh splitting changes
   that. Row-major with column vectors, as m4_trs is: m[5]=c m[6]=-s m[9]=s m[10]=c turns +z toward +y, i.e. an arm
   reaching forward. Compose it on the right of a limb's base transform: m4_mul(m4_trs(shoulder, yaw, s), m4_rotx(a))
   hinges the limb about the shoulder in the actor's own frame. */
static inline M4 m4_rotx(float a)
{
    float c = cosf(a), s = sinf(a);
    M4 r = m4_identity();
    r.m[5] = c;  r.m[6] = -s;
    r.m[9] = s;  r.m[10] = c;
    return r;
}

/* ROTATION ABOUT Z, THE ONE THAT READS FROM THE FRONT. m4_rotx swings a hanging arm forward, i.e. along the lens axis,
   where it foreshortens into nothing; an arm that lifts AWAY from the body - the gesture a two-hander actually plays -
   turns about Z, which moves it sideways in frame. Same layout and same composition rule as m4_rotx. */
static inline M4 m4_rotz(float a)
{
    float c = cosf(a), s = sinf(a);
    M4 r = m4_identity();
    r.m[0] = c;  r.m[1] = -s;
    r.m[4] = s;  r.m[5] = c;
    return r;
}

static inline V3 m4_point(M4 m, V3 p)
{
    return v3(m.m[0] * p.x + m.m[1] * p.y + m.m[2] * p.z + m.m[3],
              m.m[4] * p.x + m.m[5] * p.y + m.m[6] * p.z + m.m[7],
              m.m[8] * p.x + m.m[9] * p.y + m.m[10] * p.z + m.m[11]);
}

static inline V3 m4_dir(M4 m, V3 p)
{
    return v3(m.m[0] * p.x + m.m[1] * p.y + m.m[2] * p.z,
              m.m[4] * p.x + m.m[5] * p.y + m.m[6] * p.z,
              m.m[8] * p.x + m.m[9] * p.y + m.m[10] * p.z);
}

static inline uint8_t to8(float v) { return (uint8_t)(v < 0.0f ? 0.0f : (v > 255.0f ? 255.0f : v)); }

/* Catmull-Rom and cubic Bezier, the last two things `src/` did not have that `legacy/render2.c` did. Read there,
   rewritten here as inline functions in the module that already owns vectors — a camera path is three of these at once,
   which is why the V3 forms exist rather than making every caller splat component-wise.
 *
 * `t` is clamped to [0,1] here, matching `clampf` and `hold_time`: a caller that extrapolates a path past its segment is
 * asking for a different segment, not for a longer one.
 *
 * Catmull-Rom is chosen over Bezier for paths because it **passes through** its control points (p1 at t=0, p2 at t=1),
 * so a keyframe IS a position and nobody has to invent handles. The price is that it is C1, not C0 — continuous
 * velocity across segments, which is what stops a camera move from jerking at a keyframe.
 */
static inline float catmull_rom(float p0, float p1, float p2, float p3, float t)
{
    t = clampf(t, 0.0f, 1.0f);
    float t2 = t * t, t3 = t2 * t;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

static inline V3 catmull_rom3(V3 p0, V3 p1, V3 p2, V3 p3, float t)
{
    return v3(catmull_rom(p0.x, p1.x, p2.x, p3.x, t),
              catmull_rom(p0.y, p1.y, p2.y, p3.y, t),
              catmull_rom(p0.z, p1.z, p2.z, p3.z, t));
}

static inline float bezier3(float p0, float p1, float p2, float p3, float t)
{
    t = clampf(t, 0.0f, 1.0f);
    float u = 1.0f - t;
    return u * u * u * p0 + 3.0f * u * u * t * p1 + 3.0f * u * t * t * p2 + t * t * t * p3;
}

static inline V3 bezier3v(V3 a, V3 b, V3 c, V3 d, float t)
{
    return v3(bezier3(a.x, b.x, c.x, d.x, t),
              bezier3(a.y, b.y, c.y, d.y, t),
              bezier3(a.z, b.z, c.z, d.z, t));
}

#endif /* WU_WU_MATH_H */
