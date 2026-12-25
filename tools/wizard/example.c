/* example.c -- workable use: catalog row -> model -> place at spawn,
   gait, timeline, vfx. Usage: example [cast_key] [catalog] [cast_dir] */
#include "wu_wizard.h"
#include <stdio.h>
int main(int argc,char**argv){
 const char*key=argc>1?argv[1]:"mario";
 const char*catalog=argc>2?argv[2]:"../../assets/cast_catalog.txt";
 const char*castdir=argc>3?argv[3]:"../../assets/cast_models";
 WuCatalog cat; if(wu_catalog_load(catalog,&cat)){printf("catalog fail\n");return 1;}
 const WuCastRow*row=wu_catalog_find(&cat,key);
 if(!row){printf("no cast row %s\n",key);return 1;}
 char path[512]; int src=wu_cast_model_path(row,getenv("WUBU_MODELS_LOCAL"),
                                            castdir,path,sizeof path);
 if(src<0){printf("no model for %s\n",row->tag);return 1;}
 WuObj o; if(wu_obj_load(path,&o)){printf("load fail %s\n",path);return 1;}
 /* spawn-style placement: feet on ground 0, heading pi/2 (faces +X) */
 WuPlacement p=wu_place_cast(&o,row,1.7f,0,0,0,1.5707963f);
 WuTimeline tl={0}; WuCue c={0,1.2f,0,-4,0,0,0,WU_EASE_INOUT,"walk_in"};
 wu_timeline_add(&tl,c);
 float x,y; wu_timeline_eval(&tl,0,0.6f,&x,&y);
 WuGait g=wu_gait_walk(0.6f,2.0f);
 WuParticles ps={0}; ps.rng=1; wu_burst(&ps,0,2,0,100,3.0f,1.0f);
 wu_particles_step(&ps,1.0f/60,9.8f);
 printf("example: %s (%s, %s) verts=%zu tris=%zu scale=%.3f x=%.2f bob=%.3f particles=%d\n",
        row->name,row->id,src?"local":"stand-in",o.nverts,o.ntris,p.scale,x,g.bob,ps.n);
 wu_obj_free(&o); wu_catalog_free(&cat); return 0;
}
