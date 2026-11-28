/* wu_sim — motion primitives: integration, plane contact, springs, flocking.

Ingested from legacy/sim3.c, which was a list of one-function-per-gap (impostors, atlas packing, glTF
material flags, RGBE…). Only the motion half belongs to an engine core; the interchange half waits until
there is an importer to use it. What is here is what a simulation step needs and nothing else.

Every function is pure: state in, state out, no globals and no frame. That is what makes a stepper testable
against numbers instead of against a screenshot.
*/
#ifndef WU_WU_SIM_H
#define WU_WU_SIM_H

#include "wu_math.h"

/* Semi-implicit Euler with linear drag. Semi-implicit (update v, then p with the NEW v) is not a detail:
   explicit Euler adds energy to an orbit instead of losing it, and the error is invisible until the orbit
   spirals out. drag is per-second, 0 = none. */
void sim_integrate(V3 *p, V3 *v, V3 accel, float dt, float drag);

/* Contact with the horizontal plane y = plane_y. Reflects the normal velocity scaled by restitution and
   pushes the body back onto the plane. Returns 1 when a contact happened. A body already above the plane
   is untouched — that is the negative control, and the reason this is not "always clamp y". */
int sim_collide_plane(V3 *p, V3 *v, float plane_y, float restitution);

/* Hookean spring to `anchor`, integrated one step. Returns the spring's elastic energy after the step, so a
   caller can assert conservation rather than eyeball a wobble. `rest` is the natural length. */
float sim_spring(V3 *p, V3 *v, V3 anchor, float rest, float k, float damp, float dt);

/* One boid's steering: separation from close neighbours, alignment with their velocity, cohesion toward
   their centre. Returns a steering velocity to be added to the boid's own, already weighted. */
V3 sim_boids(V3 self, V3 self_v, const V3 *flock, const V3 *vel, int n,
             float sep_radius, float w_sep, float w_ali, float w_coh);

#endif /* WU_WU_SIM_H */
