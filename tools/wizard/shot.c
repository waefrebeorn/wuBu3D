#define _POSIX_C_SOURCE 200809L
/* shot.c -- cartoon shot runner: cast placed on a ground level, rendered PPM.
 * Level = flat ground plane + backdrop (placeholder until downloaded level OBJ).
 * Usage: shot cast_dir out.ppm [n_cast] */
#include "wu_obj.h"
#include "wu_place.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <math.h>
#define W 1280
#define H 720
static unsigned char img[H][W][3]; static float zb[H][W];
static int cmp(const void*a,const void*b){return strcmp(*(char*const*)a,*(char*const*)b);}
static void tri(float px[3],float py[3],float pz[3],float kd[3],float shade){
 int x0=fmaxf(0,fminf(px[0],fminf(px[1],px[2]))),x1=fminf(W-1,fmaxf(px[0],fmaxf(px[1],px[2])));
 int y0=fmaxf(0,fminf(py[0],fminf(py[1],py[2]))),y1=fminf(H-1,fmaxf(py[0],fmaxf(py[1],py[2])));
 float den=(py[1]-py[2])*(px[0]-px[2])+(px[2]-px[1])*(py[0]-py[2]); if(fabsf(den)<1e-6)return;
 for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
  float a=((py[1]-py[2])*(x-px[2])+(px[2]-px[1])*(y-py[2]))/den;
  float b=((py[2]-py[0])*(x-px[2])+(px[0]-px[2])*(y-py[2]))/den; float c=1-a-b;
  if(a<0||b<0||c<0)continue;
    float z=a*pz[0]+b*pz[1]+c*pz[2];
  if(z>zb[y][x]){zb[y][x]=z;for(int k=0;k<3;k++){float v=kd[k]*shade*255;img[y][x][k]=v>255?255:(unsigned char)v;}}}}
int main(int argc,char**argv){
 const char*dir=argc>1?argv[1]:"assets/cast_models";
 const char*out=argc>2?argv[2]:"shot.ppm"; int want=argc>3?atoi(argv[3]):12;
 DIR*d=opendir(dir); if(!d)return 1; char*names[512];int n=0;struct dirent*e;
 while((e=readdir(d))){size_t l=strlen(e->d_name);if(l>4&&!strcmp(e->d_name+l-4,".obj"))names[n++]=strdup(e->d_name);}
 closedir(d);qsort(names,n,sizeof(char*),cmp); if(want>n)want=n;
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){float t=(float)y/H;
  img[y][x][0]=90+60*t;img[y][x][1]=160+40*t;img[y][x][2]=230;zb[y][x]=-1e30f;}
 /* ground */
 float gkd[3]={0.25f,0.65f,0.3f};
 float gx[3]={0,W,W},gy[3]={H*0.72f,H*0.72f,H},gz[3]={-10,-10,-10};
 tri(gx,gy,gz,gkd,1); float gx2[3]={0,W,0},gy2[3]={H*0.72f,H,H}; tri(gx2,gy2,gz,gkd,0.92f);
 for(int i=0;i<want;i++){
  char path[1024];snprintf(path,sizeof path,"%s/%s",dir,names[i*7%n]);
  WuObj o; if(wu_obj_load(path,&o))continue;
  float gxpos=-5.5f+i*(11.0f/want);
  WuPlacement p=wu_place_ground(&o,1.7f,gxpos,0);
  for(size_t t=0;t<o.ntris;t++){float px[3],py[3],pz[3];
   for(int k=0;k<3;k++){WuV3 v=wu_place_apply(p,o.verts[o.tris[t].v[k]]);
    float s=300.0f/(6.0f+v.z); px[k]=W/2+v.x*s; py[k]=H*0.78f-v.y*s; pz[k]=-v.z;}
   tri(px,py,pz,o.tris[t].kd,1.0f);}
  wu_obj_free(&o);}
 FILE*f=fopen(out,"wb");fprintf(f,"P6\n%d %d\n255\n",W,H);fwrite(img,1,sizeof img,f);fclose(f);
 printf("shot: %d cast on level -> %s\n",want,out); return 0;
}
