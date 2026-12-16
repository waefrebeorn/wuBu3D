/* wu_walk.h -- procedural walk/idle for stand-ins: bob, lean, squash. C11.
 * Apply as offset+scale on placed verts; phase in seconds. */
#ifndef WU_WALK_H
#define WU_WALK_H
#include <math.h>
typedef struct { float bob, lean, squash; } WuGait;
static inline WuGait wu_gait_walk(float t,float speed){
 WuGait g; float ph=t*speed*3.14159265f;
 g.bob=fabsf(sinf(ph))*0.07f; g.lean=sinf(ph)*0.06f; g.squash=1.0f+sinf(ph*2)*0.03f; return g;
}
static inline WuGait wu_gait_idle(float t){
 WuGait g; g.bob=sinf(t*2.0f)*0.015f; g.lean=sinf(t*0.7f)*0.02f; g.squash=1.0f+sinf(t*2.0f)*0.01f; return g;
}
static inline WuGait wu_gait_hop(float t){ /* t 0..1 */
 WuGait g; g.bob=sinf(t*3.14159265f)*0.35f; g.lean=0; g.squash=1.0f+sinf(t*6.2831853f)*0.12f; return g;
}
#endif
