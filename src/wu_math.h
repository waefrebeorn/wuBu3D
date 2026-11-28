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

#endif /* WU_WU_MATH_H */
