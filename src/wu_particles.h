/* wu_particles — emitters, colour ramps over life, and a depth-tested splat.

Ingested from legacy/emit.c and legacy/particles.c, which split one idea in two: a system that only moves
points is a physics demo, and what makes fire read as fire is that the COLOUR changes across each particle's
life — white-hot at birth, yellow, orange, a dark red edge, gone. Smoke is the same machinery with the
opposite ramp. Neither is a texture; both are a ramp sampled by age.

One module, because the ramp and the pool are never useful apart: `ps_init` takes the emitter and the ramp
together, and `ps_color` is what the splat draws with.

Particles are plain values (9 floats of state in a struct), stepped at a fixed dt, seeded so a re-render
reproduces the frame — the same rule the rest of the engine follows.
*/
#ifndef WU_WU_PARTICLES_H
#define WU_WU_PARTICLES_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "wu_math.h"
#include "wu_camera.h"
#include "wu_frame.h"

typedef struct { float r, g, b, a; } FxStop;

typedef struct {
    float rate;         /* particles per second */
    float life_min, life_max;
    float speed_min, speed_max;
    float spread;       /* radians of cone around the emit direction */
    float size_min, size_max;
    float gravity, drag;
    V3 wind, origin;
    /* Half-extents of a box around `origin` that a particle may spawn anywhere inside. Without it every particle starts
       at the exact same point, which is right for a jet and wrong for anything filling a room — the first dust pass in
       the film rendered as one white ball, because 800 motes were all born in the same cubic millimetre.
       Zero keeps the old behaviour, which is what the existing fire and smoke gates check. */
    V3 spawn_half;
    V3 dir;             /* emit direction; normalised by ps_init */
    float up_bias;
} Emitter;

typedef struct {
    V3 pos, vel;
    float age, life, size;
} Particle;

typedef struct {
    Particle *p;
    int n, alive, cap;
    Emitter e;
    const FxStop *ramp;
    int nstops;
    float spawn_acc;
    uint32_t seed;
    float light_scale;   /* see ps_lit(): 0 keeps the legacy unlit sprite, >0 lights it from the frame */
#define PS_LIGHT_REF 2.5f   /* metres at which a mote counts as fully lit; falloff is 1/(1+(d/ref)^2) */
    /* Scattering ADDS light to the pixel; it does not replace it. Alpha-over is right for fire and smoke, which really do
       occlude, but for dust it is what turned a lowered ramp into black specks on a lit floor — the sprite subtracted
       the floor. 0 = alpha-over (legacy), 1 = additive. */
    int additive;
    /* Radial soft-edge amount 0..1 (0 = hard disc, default byte-identical): per-pixel alpha follows
       a smoothstep profile from centre to rim (zero gradient at the rim, no visible edge ring). */
    float soft;
    /* Depth-soft fade distance in world units (0 = off): stamps fade out where they meet opaque
       geometry (scene depth within soft_depth of the stamp depth), the standard soft-particle
       intersection fade. The disc depth is constant (billboard), the scene depth varies per pixel. */
    float soft_depth;
    /* Ground-plane collision (off by default): particles clamp to floor_y on contact.
       floor_rest is restitution 0..1 (0 = settle dead); impacts slower than floor_sleep
       (m/s) do not bounce, they settle (the standard bounce-threshold rule); floor_friction
       is tangential velocity retention on contact (0 = grips dead, 1 = frictionless). */
    int floor_on;
    float floor_y, floor_rest, floor_sleep, floor_friction;
    float stretch;                           /* velocity stretch, seconds of travel (0 = round discs; sparks/rain) */
    float env_t0, env_t1, env_a, env_b;         /* spawn-rate envelope: multiplier ramps env_a->env_b over emitter time [t0,t1]; t1<=t0 = off (legacy constant rate) */
    float sim_t;                                /* emitter clock, advanced by ps_step (envelope phase; chunk starts restart it) */
    float curl, curl_freq;                     /* curl-noise turbulence: accel amplitude (0 = off) + spatial freq (<=0 = 1); coherent field of (pos, sim_t) */
    float wander, wander_freq;               /* turbulence wander: accel amplitude (0 = off) + base freq Hz (<=0 = 1); per-particle sine phases */
    float size_birth, size_death;            /* size-over-life multipliers at birth/death (<=0 = 1.0; linear in normalized age) */
    /* Trail history (ps_trail_enable): ring of past positions per particle, stamped as fading
       discs behind the live one. trail==0 (default) keeps the plain splat byte-identical. */
    int trail;
    float *hist;      /* cap x trail x 3 */
    int *hist_head;   /* newest ring index per particle */
    int *hist_n;      /* recorded points per particle (<= trail) */
} ParticleSystem;

int  ps_init(ParticleSystem *ps, int cap, Emitter e, const FxStop *ramp, int nstops, uint32_t seed);
void ps_free(ParticleSystem *ps);
/* Spawns by rate, integrates, kills the expired. Returns the alive count. */
int  ps_step(ParticleSystem *ps, float dt);
int  ps_burst(ParticleSystem *ps, int n, float speed_scale); /* immediate spawn of up to n (explosions, puffs); speed_scale<=0 means 1 */
/* Allocates the trail ring (n points per particle) and enables recording in ps_step. */
void ps_trail_enable(ParticleSystem *ps, int n);
int  ps_alive(const ParticleSystem *ps);
/* The ramp sampled at this particle's age: the whole point of the module. */
void ps_color(const ParticleSystem *ps, int i, float out[4]);
/* Draw every particle as a depth-tested disc with its ramp colour. Returns pixels painted. */
int ps_splat(Frame *, Cam *, const ParticleSystem *);
/* 0..1 illumination at a world point from the frame's own lights — the same positions and pre-multiplied strengths the
   geometry shader uses, so a mote lit by the key is lit by exactly the light that lights the floor under it. */
float ps_lit(const Frame *, V3);

#endif /* WU_WU_PARTICLES_H */
