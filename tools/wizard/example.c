/* example.c -- workable use: load cast + level, place, gait, timeline, vfx. */
#include "wu_wizard.h"
#include <stdio.h>
int main(int argc,char**argv){
 const char*cast=argc>1?argv[1]:"../../assets/cast_models/mario.obj";
 WuObj o; if(wu_obj_load(cast,&o)){printf("load fail\n");return 1;}
 WuPlacement p=wu_place_ground(&o,1.7f,0,0);
 WuTimeline tl={0}; WuCue c={0,1.2f,0,-4,0,0,0,WU_EASE_INOUT,"walk_in"};
 wu_timeline_add(&tl,c);
 float x,y; wu_timeline_eval(&tl,0,0.6f,&x,&y);
 WuGait g=wu_gait_walk(0.6f,2.0f);
 WuParticles ps={0}; ps.rng=1; wu_burst(&ps,0,2,0,100,3.0f,1.0f);
 wu_particles_step(&ps,1.0f/60,9.8f);
 printf("example: verts=%zu tris=%zu scale=%.3f x=%.2f bob=%.3f particles=%d\n",
        o.nverts,o.ntris,p.scale,x,g.bob,ps.n);
 wu_obj_free(&o); return 0;
}
