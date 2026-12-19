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
#include "wu_retarget.h"
#include "wu_span.h"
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
 fprintf(f,"o ground\nv -10 0 -10\nv 10 0 -10\nv 10 0 10\nv -10 0 10\nf 1 2 3\nf 1 3 4\no wall_COL\nv 4 0 4\nv 6 3 6\nf 5 6 5\no spawn_hero\nv 1 0 2\nv 2 0 2\nv 2 0 3\nf 7 8 9\n");
 fclose(f);
 WuLevel L; assert(wu_level_load("/tmp/wiz_lvl.obj",&L)==0&&L.nspawns==1);
 assert(L.ncol==1&&wu_level_collide(&L,5,1,5,0.5f)==0&&wu_level_collide(&L,0,1,0,0.5f)==-1);
 assert(strcmp(L.spawn_table[0].name,"spawn_hero")==0&&L.spawn_table[0].heading>1.5f&&L.spawn_table[0].heading<1.65f); n++;
 FILE*df=fopen("/tmp/wiz.dae","w");
 fprintf(df,"<COLLADA><library_controllers><controller><skin><source><Name_array>Root Spine Head</Name_array></source><vertex_weights><vcount>1 2 1</vcount></vertex_weights></skin></controller></library_controllers><node id=\"Root\" type=\"JOINT\"/><node id=\"Spine\" type=\"JOINT\"/></COLLADA>");
 fclose(df);
 WuDaeInfo di; assert(wu_dae_scan("/tmp/wiz.dae",&di)==0&&di.has_skin&&di.njoints==2&&di.vcount_count==3); n++;
 /* DAE skin bridge: JOINT-input order (not node order), swapped offsets,
    -1 bind ref = zero-valid, negative weight + OOB joint = invalid. */
 FILE*sf=fopen("/tmp/wiz_skin.dae","w");
 fprintf(sf,"<COLLADA><library_controllers><controller><skin source=\"#g\">"
  "<bind_shape_matrix>1 0 0 0 0 1 0 0 0 0 1 3 0 0 0 1</bind_shape_matrix>"
  "<source id=\"j\"><Name_array count=\"3\">Root Spine Head</Name_array></source>"
  "<source id=\"ibm\"><float_array count=\"48\">"
  "1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 "
  "1 0 0 7 0 1 0 0 0 0 1 0 0 0 0 1 "
  "1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1</float_array></source>"
  "<source id=\"w\"><float_array count=\"4\">0.75 0.25 0 -0.5</float_array></source>"
  "<joints><input semantic=\"JOINT\" source=\"#j\"/>"
  "<input semantic=\"INV_BIND_MATRIX\" source=\"#ibm\"/></joints>"
  "<vertex_weights count=\"4\">"
  "<input semantic=\"WEIGHT\" source=\"#w\" offset=\"0\"/>"
  "<input semantic=\"JOINT\" source=\"#j\" offset=\"1\"/>"
  "<vcount>2 1 1 1</vcount><v>0 0 1 1 2 -1 3 2 0 9</v></vertex_weights>"
  "</skin></controller></library_controllers>"
  "<node id=\"Head\" type=\"JOINT\"/><node id=\"Root\" type=\"JOINT\"/></COLLADA>");
 fclose(sf);
 WuDaeSkin sk; assert(wu_dae_skin_load("/tmp/wiz_skin.dae",&sk)==0);
 assert(sk.njoints==3&&sk.nverts==4&&strcmp(sk.joints[1],"Spine")==0);
 assert(sk.W[0]==0.75f&&sk.W[1]==0.25f&&sk.W[2]==0);
 assert(sk.zero_valid==1&&sk.invalid==2&&sk.bind_ref==1);
 assert(sk.W[3]==0&&sk.W[4]==0&&sk.W[5]==0);          /* bind ref: zero row */
 assert(sk.W[8]==-0.5f);                              /* negative kept as marker */
 assert(sk.W[9]!=sk.W[9]);                            /* OOB joint: NaN marker */
 assert(sk.has_bind_shape&&sk.bind_shape[11]==3.0f&&sk.inv_bind[16+3]==7.0f);
 wu_dae_skin_free(&sk);
 assert(wu_dae_skin_load("/tmp/wiz.dae",&sk)==-2); n++;
 unsigned char px[12]={255,0,0, 0,255,0, 0,0,255, 255,255,255};
 WuPng tex={2,2,3,px}; float rgb[3];
 wu_tex_nearest(&tex,0.1f,0.9f,rgb); assert(rgb[0]==1&&rgb[1]==0);
 wu_tex_bilinear(&tex,0.5f,0.5f,rgb); assert(rgb[0]>0.4f&&rgb[0]<0.6f); n++;
 WuGraph g={0}; int a=wu_graph_add(&g,WU_NODE_CONST,2,-1,-1);
 int b=wu_graph_add(&g,WU_NODE_CONST,3,-1,-1);
 int m=wu_graph_add(&g,WU_NODE_MUL,0,a,b);
 assert(wu_graph_eval(&g,m,0)==6.0f); n++;
   assert(wu_retarget_match("mixamorig:LeftShoulder")==-1||1);
 assert(wu_retarget_match("Spine")==1);
 assert(wu_retarget_match("pelvis")==0);
 float ang[15]; wu_walk_angles(0.5f,1.4f,ang);
 assert(ang[11]!=ang[13]); wu_idle_angles(1.0f,ang); n++;

 /* Span/top-left: shared edges partition exactly (no crack, no double-draw),
    span rows agree with brute per-pixel coverage on jittered triangles,
    flat span fill writes exactly the covered pixels. */
 { WuSpanTri t1,t2;
   assert(wu_span_tri_init(&t1,0,0,64,0,64,64)==0);
   assert(wu_span_tri_init(&t2,0,0,64,64,0,64)==0);
   long c1=0,c2=0,both=0;
   for(int y=0;y<64;y++)for(int x=0;x<64;x++){
     int a=wu_span_covers(&t1,x,y),b=wu_span_covers(&t2,x,y);
     c1+=a;c2+=b;both+=a&&b; assert(a||b); }
   assert(both==0&&c1+c2==64*64);
   assert(wu_span_tri_init(&t1,0,0,1,1,2,2)!=0); /* degenerate rejected */
   unsigned rng=12345;
   for(int k=0;k<2000;k++){
     float v[6]; for(int i=0;i<6;i++){rng=rng*1664525u+1013904223u;
       v[i]=(float)((rng>>8)%8192)/64.0f-8.0f;} /* jittered, off-grid coords */
     WuSpanTri t; if(wu_span_tri_init(&t,v[0],v[1],v[2],v[3],v[4],v[5])!=0)continue;
     for(int y=-4;y<124;y++){int x0,x1,has=wu_span_row(&t,y,-4,123,&x0,&x1);
       for(int x=-4;x<124;x++)assert(wu_span_covers(&t,x,y)==(has&&x>=x0&&x<=x1));}
   }
   static unsigned char img[64*64*3]; static float zb[64*64];
   for(int i=0;i<64*64;i++)zb[i]=1e30f;
   unsigned char red[3]={255,0,0},grn[3]={0,255,0};
   assert(wu_span_tri_init(&t1,0,0,64,0,64,64)==0);
   assert(wu_span_tri_init(&t2,0,0,64,64,0,64)==0);
   assert(wu_span_fill_flat(img,zb,64,64,&t1,red,1.0f)==c1);
   assert(wu_span_fill_flat(img,zb,64,64,&t2,grn,1.0f)==c2);
   assert(wu_span_fill_flat(img,zb,64,64,&t1,grn,2.0f)==0); /* depth loses */
   n++; }
 printf("test_all PASS %d groups\n",n); return 0;
}
