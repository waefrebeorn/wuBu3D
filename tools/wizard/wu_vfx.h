/* wu_vfx.h -- particles + VFX bursts (confetti/stars/speed lines data). C11. */
#ifndef WU_VFX_H
#define WU_VFX_H
#include <math.h>
#include <stdlib.h>
typedef struct { float x,y,z,vx,vy,vz,life,age,r,g,b,size; } WuParticle;
typedef struct { WuParticle p[4096]; int n; unsigned rng; } WuParticles;
static inline float wu_rand(WuParticles*s){s->rng=s->rng*1664525u+1013904223u;return (s->rng>>8)/16777216.0f;}
static inline void wu_burst(WuParticles*s,float x,float y,float z,int count,float speed,float life){
 for(int i=0;i<count&&s->n<4096;i++){WuParticle*p=&s->p[s->n++];
  float th=wu_rand(s)*6.2831853f,ph=wu_rand(s)*3.14159265f;
  p->x=x;p->y=y;p->z=z;
  p->vx=sinf(ph)*cosf(th)*speed*(0.4f+wu_rand(s));
  p->vy=fabsf(cosf(ph))*speed*(0.6f+wu_rand(s));
  p->vz=sinf(ph)*sinf(th)*speed*0.5f;
  p->life=life*(0.6f+wu_rand(s)*0.7f);p->age=0;
  p->r=wu_rand(s);p->g=wu_rand(s);p->b=wu_rand(s);p->size=2+wu_rand(s)*4;}
}
static inline int wu_particles_step(WuParticles*s,float dt,float gravity){
 int alive=0;
 for(int i=0;i<s->n;i++){WuParticle*p=&s->p[i];p->age+=dt;
  if(p->age>=p->life)continue;
  p->vy-=gravity*dt;p->x+=p->vx*dt;p->y+=p->vy*dt;p->z+=p->vz*dt;
  if(p->y<0){p->y=0;p->vy*=-0.45f;p->vx*=0.8f;}
  s->p[alive++]=*p;}
 s->n=alive;return alive;
}
#endif
