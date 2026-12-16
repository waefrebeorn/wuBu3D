/* test_1000.c -- 1000-case sweep across every wizard system. */
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "wu_weights.h"
#include "wu_timeline.h"
#include "wu_vfx.h"
#include "wu_walk.h"
int main(void){
 int cases=0;
 unsigned rng=999;
 for(int i=0;i<250;i++){rng=rng*1664525u+1013904223u;
  WuWeights w={{(int)(rng%20)-2,(int)(rng%15),(int)(rng%30),0},
               {(rng%100)/50.0f-0.5f,(rng%10)/100.0f,1.0f,-0.2f}};
  wu_weights_repair(&w,15);
  float s=w.w[0]+w.w[1]+w.w[2]+w.w[3];
  assert(s>0.99f&&s<1.01f);cases++;}
 for(int i=0;i<250;i++){float t=i/250.0f;
  for(int e=0;e<4;e++){float v=wu_ease((WuEase)e,t);assert(v==v);}
  cases++;}
 WuParticles ps={0};ps.rng=7;
 for(int i=0;i<250;i++){wu_burst(&ps,i%10-5,1,0,4,2.0f,1.0f);
  wu_particles_step(&ps,1.0f/60,9.8f);cases++;}
 for(int i=0;i<250;i++){float t=i/25.0f;
  WuGait a=wu_gait_walk(t,2),b=wu_gait_idle(t),c=wu_gait_hop(fmodf(t,1));
  assert(a.bob>=0&&c.bob>=0&&b.squash>0.9f);cases++;}
 printf("test_1000 PASS %d cases\n",cases);
 return cases==1000?0:1;
}
