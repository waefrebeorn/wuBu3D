#define _POSIX_C_SOURCE 200809L
/* cast_test.c -- load every cast model, verify, render a contact sheet (PPM).
 * Usage: cast_test assets/cast_models out.ppm */
#include "wu_obj.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <math.h>
#define W 1600
#define H 1200
static unsigned char img[H][W][3];
static float zb[H][W];
static int cmp(const void*a,const void*b){return strcmp(*(char*const*)a,*(char*const*)b);}
int main(int argc,char**argv){
 const char*dir=argc>1?argv[1]:"assets/cast_models";
 const char*out=argc>2?argv[2]:"cast_contact.ppm";
 DIR*d=opendir(dir); if(!d){perror(dir);return 1;}
 char*names[512];int n=0;struct dirent*e;
 while((e=readdir(d))){size_t l=strlen(e->d_name);if(l>4&&!strcmp(e->d_name+l-4,".obj")&&n<512)names[n++]=strdup(e->d_name);}
 closedir(d);qsort(names,n,sizeof(char*),cmp);
 int cols=16,rows=(n+cols-1)/cols,cw=W/cols,ch=H/rows,ok=0,fail=0;
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){img[y][x][0]=24;img[y][x][1]=24;img[y][x][2]=32;zb[y][x]=-1e30f;}
 for(int idx=0;idx<n;idx++){
  char path[1024];snprintf(path,sizeof path,"%s/%s",dir,names[idx]);
  WuObj o; if(wu_obj_load(path,&o)){printf("FAIL %s\n",names[idx]);fail++;continue;}
  ok++; float h=wu_obj_height(&o); if(h<=0)h=1;
  float cx=(o.bmin[0]+o.bmax[0])/2,cz=(o.bmin[2]+o.bmax[2])/2;
  float scale=(ch*0.85f)/h; int ox=(idx%cols)*cw,oy=(idx/cols)*ch;
  for(size_t t=0;t<o.ntris;t++){
   float px[3],py[3],pz[3];
   for(int k=0;k<3;k++){WuV3 v=o.verts[o.tris[t].v[k]];
    float rx=(v.x-cx)*0.8f+(v.z-cz)*0.6f; /* slight turn */
    px[k]=ox+cw/2+rx*scale; py[k]=oy+ch*0.92f-(v.y-o.bmin[1])*scale; pz[k]=v.z;}
   int x0=fmaxf(0,fminf(px[0],fminf(px[1],px[2]))),x1=fminf(W-1,fmaxf(px[0],fmaxf(px[1],px[2])));
   int y0=fmaxf(0,fminf(py[0],fminf(py[1],py[2]))),y1=fminf(H-1,fmaxf(py[0],fmaxf(py[1],py[2])));
   float den=(py[1]-py[2])*(px[0]-px[2])+(px[2]-px[1])*(py[0]-py[2]); if(fabsf(den)<1e-6)continue;
   for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
    float a=((py[1]-py[2])*(x-px[2])+(px[2]-px[1])*(y-py[2]))/den;
    float b=((py[2]-py[0])*(x-px[2])+(px[0]-px[2])*(y-py[2]))/den;
    float c=1-a-b; if(a<0||b<0||c<0)continue;
    float z=a*pz[0]+b*pz[1]+c*pz[2];
    if(z>zb[y][x]){zb[y][x]=z;for(int k=0;k<3;k++)img[y][x][k]=(unsigned char)(o.tris[t].kd[k]*255);}}}
  wu_obj_free(&o);
 }
 FILE*f=fopen(out,"wb");fprintf(f,"P6\n%d %d\n255\n",W,H);fwrite(img,1,sizeof img,f);fclose(f);
 printf("cast_test: %d ok, %d fail, sheet %s (%dx%d, %d cols)\n",ok,fail,out,W,H,cols);
 return fail?1:0;
}
