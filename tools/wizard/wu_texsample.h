/* wu_texsample.h -- texture sampling: nearest/bilinear, wrap/clamp. C11.
 * Plus the MTL bridge: load an OBJ's map_Kd PNGs and shade a tri by
 * barycentric uv x Kd, falling back to flat Kd with no texture. */
#ifndef WU_TEXSAMPLE_H
#define WU_TEXSAMPLE_H
#include "wu_png.h"
#include "wu_obj.h"
#include <math.h>
#include <string.h>
static inline void wu_tex_nearest(const WuPng*t,float u,float v,float rgb[3]){
 u=u-floorf(u); v=v-floorf(v);
 int x=(int)(u*t->w)%t->w, y=(int)((1-v)*t->h)%t->h;
 const unsigned char*p=t->px+(y*t->w+x)*t->channels;
 rgb[0]=p[0]/255.0f; rgb[1]=t->channels>1?p[1]/255.0f:rgb[0]; rgb[2]=t->channels>2?p[2]/255.0f:rgb[0];
}
static inline void wu_tex_bilinear(const WuPng*t,float u,float v,float rgb[3]){
 float fx=(u-floorf(u))*t->w-0.5f, fy=(1-(v-floorf(v)))*t->h-0.5f;
 int x0=(int)floorf(fx), y0=(int)floorf(fy);
 float ax=fx-x0, ay=fy-y0; rgb[0]=rgb[1]=rgb[2]=0;
 for(int j=0;j<2;j++)for(int i=0;i<2;i++){
  int x=((x0+i)%t->w+t->w)%t->w, y=((y0+j)%t->h+t->h)%t->h;
  float w=(i?ax:1-ax)*(j?ay:1-ay);
  const unsigned char*p=t->px+(y*t->w+x)*t->channels;
  rgb[0]+=w*p[0]/255.0f;
  rgb[1]+=w*(t->channels>1?p[1]:p[0])/255.0f;
  rgb[2]+=w*(t->channels>2?p[2]:p[0])/255.0f;}
}
/* Load every map_Kd PNG an OBJ named into out[o->ntexs] (caller frees px).
 * A missing/undecodable file leaves a zeroed slot; returns how many loaded. */
static inline int wu_obj_load_textures(const WuObj*o,WuPng*out){
 int ok=0;
 for(int i=0;i<o->ntexs;i++){memset(&out[i],0,sizeof out[i]);
  if(wu_png_load(o->texs[i],&out[i])==0)ok++;}
 return ok;
}
/* Tri colour at barycentric weights: bilinear map_Kd sample x Kd tint,
 * or flat Kd when the tri has no (loaded) texture. */
static inline void wu_tri_rgb(const WuPng*texs,const WuTri*t,
                              const float bary[3],float rgb[3]){
 if(texs&&t->tex>=0&&texs[t->tex].w>0){
  float u=0,v=0;
  for(int k=0;k<3;k++){u+=bary[k]*t->uv[k][0];v+=bary[k]*t->uv[k][1];}
  wu_tex_bilinear(&texs[t->tex],u,v,rgb);
  for(int k=0;k<3;k++)rgb[k]*=t->kd[k];
 }else{rgb[0]=t->kd[0];rgb[1]=t->kd[1];rgb[2]=t->kd[2];}
}
#endif
