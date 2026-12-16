#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "wu_obj.h"
#include "wu_png.h"
#include "wu_level.h"
#include "wu_walk.h"
#include "wu_weights.h"
#include "wu_timeline.h"
#include "wu_vfx.h"
#include "wu_dae.h"
#include "wu_texsample.h"
#include "wu_nodes.h"
#include "wu_bones.h"
int main(void){
 int n=0;
 WuWeights w={{0,1,99,2},{0.6f,0.005f,5.0f,-1.0f}};
 assert(wu_weights_repair(&w,15)>=2); n++;
 WuTimeline tl={0}; WuCue c={0,2.0f,1,-4,0,0,0,WU_EASE_INOUT,"walk"};
 assert(wu_timeline_add(&tl,c)==0); float x,y;
 assert(wu_timeline_eval(&tl,1,1.0f,&x,&y)&&x>-2.1f&&x<-1.9f); n++;
 WuParticles ps={0}; ps.rng=42; wu_burst(&ps,0,1,0,500,3.0f,1.5f);
 assert(ps.n==500); for(int i=0;i<60;i++)wu_particles_step(&ps,1.0f/60,9.8f); n++;
 assert(wu_gait_hop(0.5f).bob>0.3f); n++;
 FILE*f=fopen("/tmp/wiz_lvl.obj","w");
 fprintf(f,"o ground\nv -10 0 -10\nv 10 0 -10\nv 10 0 10\nv -10 0 10\nf 1 2 3\nf 1 3 4\no spawn_1\nv 1 0 2\nv 1 0 3\nv 2 0 2\nf 5 6 7\n");
 fclose(f);
 WuLevel L; assert(wu_level_load("/tmp/wiz_lvl.obj",&L)==0&&L.nspawns==1); n++;
 FILE*df=fopen("/tmp/wiz.dae","w");
 fprintf(df,"<COLLADA><library_controllers><controller><skin><source><Name_array>Root Spine Head</Name_array></source><vertex_weights><vcount>1 2 1</vcount></vertex_weights></skin></controller></library_controllers><node id=\"Root\" type=\"JOINT\"/><node id=\"Spine\" type=\"JOINT\"/></COLLADA>");
 fclose(df);
 WuDaeInfo di; assert(wu_dae_scan("/tmp/wiz.dae",&di)==0&&di.has_skin&&di.njoints==2&&di.vcount_count==3); n++;
 unsigned char px[12]={255,0,0, 0,255,0, 0,0,255, 255,255,255};
 WuPng tex={2,2,3,px}; float rgb[3];
 wu_tex_nearest(&tex,0.1f,0.9f,rgb); assert(rgb[0]==1&&rgb[1]==0);
 wu_tex_bilinear(&tex,0.5f,0.5f,rgb); assert(rgb[0]>0.4f&&rgb[0]<0.6f); n++;
 WuGraph g={0}; int a=wu_graph_add(&g,WU_NODE_CONST,2,-1,-1);
 int b=wu_graph_add(&g,WU_NODE_CONST,3,-1,-1);
 int m=wu_graph_add(&g,WU_NODE_MUL,0,a,b);
 assert(wu_graph_eval(&g,m,0)==6.0f); n++;
 WuMat4 bones[2]={wu_mat_identity(),wu_mat_translate(0,2,0)};
 WuWeights bw={{0,1,0,0},{0.5f,0.5f,0,0}};
 WuV3 sv=wu_skin_vertex((WuV3){1,0,0},&bw,bones,2);
 assert(sv.x==1.0f&&sv.y==1.0f); n++;
 WuMat4 rot=wu_mat_rotz(3.14159265f/2);
 WuV3 rv=wu_mat_apply(&rot,(WuV3){1,0,0});
 assert(rv.x>-0.01f&&rv.x<0.01f&&rv.y>0.99f); n++;
 printf("test_all PASS %d groups\n",n); return 0;
}
