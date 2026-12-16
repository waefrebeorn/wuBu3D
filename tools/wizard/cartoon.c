#define _POSIX_C_SOURCE 200809L
/* cartoon.c -- timeline-driven cartoon: cast walk in, hop, confetti burst.
 * Uses wu_obj + wu_place + wu_walk + wu_timeline + wu_vfx. Frames -> PPM dir. */
#include "wu_obj.h"
#include "wu_place.h"
#include "wu_walk.h"
#include "wu_timeline.h"
#include "wu_vfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define W 960
#define H 540
static unsigned char img[H][W][3]; static float zb[H][W];
static void tri(float px[3],float py[3],float pz[3],float kd[3]){
 int x0=fmaxf(0,fminf(px[0],fminf(px[1],px[2]))),x1=fminf(W-1,fmaxf(px[0],fmaxf(px[1],px[2])));
 int y0=fmaxf(0,fminf(py[0],fminf(py[1],py[2]))),y1=fminf(H-1,fmaxf(py[0],fmaxf(py[1],py[2])));
 float den=(py[1]-py[2])*(px[0]-px[2])+(px[2]-px[1])*(py[0]-py[2]); if(fabsf(den)<1e-6)return;
 for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
  float a=((py[1]-py[2])*(x-px[2])+(px[2]-px[1])*(y-py[2]))/den;
  float b=((py[2]-py[0])*(x-px[2])+(px[0]-px[2])*(y-py[2]))/den; float c=1-a-b;
  if(a<0||b<0||c<0)continue;
   float z=a*pz[0]+b*pz[1]+c*pz[2];
  if(z>zb[y][x]){zb[y][x]=z;for(int k=0;k<3;k++)img[y][x][k]=(unsigned char)(kd[k]*255);}}}
int main(int argc,char**argv){
 const char*castdir=argc>1?argv[1]:"assets/cast_models";
 const char*outdir=argc>2?argv[2]:"/tmp/cframes";
 const char*names[3]={"mario","sonic","kirby"};
 WuObj objs[3];
 for(int i=0;i<3;i++){char p[1024];snprintf(p,sizeof p,"%s/%s.obj",castdir,names[i]);
  if(wu_obj_load(p,&objs[i])){printf("load fail %s\n",p);return 1;}}
 WuTimeline tl={0};
 for(int i=0;i<3;i++){WuCue c={0,1.2f,i,-6.0f+i*2, -2.0f+i*2,0,0,WU_EASE_INOUT,"walk_in"};wu_timeline_add(&tl,c);}
 WuParticles ps={0}; ps.rng=12345; int bursted=0;
 int frames=96;
 for(int fr=0;fr<frames;fr++){float t=fr/24.0f;
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){float u=(float)y/H;
   img[y][x][0]=90+70*u;img[y][x][1]=160+40*u;img[y][x][2]=235;zb[y][x]=-1e30f;}
  float gkd[3]={0.25f,0.65f,0.3f};
  float gx[3]={0,W,W},gy[3]={H*0.72f,H*0.72f,H},gz[3]={-10,-10,-10};
  tri(gx,gy,gz,gkd); float gx2[3]={0,W,0},gy2[3]={H*0.72f,H,H}; tri(gx2,gy2,gz,gkd);
  if(t>2.2f&&!bursted){wu_burst(&ps,0,2.2f,0,600,3.5f,1.6f);bursted=1;}
  if(bursted)wu_particles_step(&ps,1.0f/24,9.8f);
  for(int i=0;i<3;i++){float x=0,y=0;wu_timeline_eval(&tl,i,t,&x,&y);
   WuGait g=t<1.2f?wu_gait_walk(t,2.0f):(t<2.2f?wu_gait_hop((t-1.2f)/1.0f):wu_gait_idle(t));
   WuPlacement p=wu_place_ground(&objs[i],1.7f,x,0);
   for(size_t tr=0;tr<objs[i].ntris;tr++){float px[3],py[3],pz[3];
    for(int k=0;k<3;k++){WuV3 v=wu_place_apply(p,objs[i].verts[objs[i].tris[tr].v[k]]);
     v.y=v.y*g.squash+g.bob; v.x+=g.lean*v.y;
     float s=320.0f/(6.0f+v.z);px[k]=W/2+v.x*s;py[k]=H*0.8f-v.y*s;pz[k]=-v.z;}
    tri(px,py,pz,objs[i].tris[tr].kd);}}
  for(int i=0;i<ps.n;i++){WuParticle*q=&ps.p[i];
   float s=320.0f/(6.0f+q->z);int x=W/2+q->x*s,y=H*0.8f-q->y*s;
   for(int dy=0;dy<q->size;dy++)for(int dx=0;dx<q->size;dx++){
    int xx=x+dx,yy=y+dy;if(xx>=0&&xx<W&&yy>=0&&yy<H){
     img[yy][xx][0]=q->r*255;img[yy][xx][1]=q->g*255;img[yy][xx][2]=q->b*255;}}}
  char path[1024];snprintf(path,sizeof path,"%s/f%03d.ppm",outdir,fr);
  FILE*f=fopen(path,"wb");fprintf(f,"P6\n%d %d\n255\n",W,H);fwrite(img,1,sizeof img,f);fclose(f);}
 printf("cartoon: %d frames -> %s\n",frames,outdir);return 0;
}
